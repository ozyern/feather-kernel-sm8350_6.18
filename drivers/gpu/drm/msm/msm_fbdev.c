// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2013 Red Hat
 * Author: Rob Clark <robdclark@gmail.com>
 */

#include <linux/io.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/slab.h>
#include <linux/workqueue.h>
#include <linux/fb.h>

#include <drm/drm_drv.h>
#include <drm/drm_crtc_helper.h>
#include <drm/drm_fb_helper.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_framebuffer.h>
#include <drm/drm_modeset_lock.h>
#include <drm/drm_plane.h>
#include <drm/drm_prime.h>

#include "msm_drv.h"
#include "msm_gem.h"
#include "msm_kms.h"

static bool fbdev = true;
MODULE_PARM_DESC(fbdev, "Enable fbdev compat layer");
module_param(fbdev, bool, 0600);

/*
 * fbdev funcs, to implement legacy fbdev interface on top of drm driver
 */

FB_GEN_DEFAULT_DEFERRED_SYSMEM_OPS(msm_fbdev,
				   drm_fb_helper_damage_range,
				   drm_fb_helper_damage_area)

static int msm_fbdev_mmap(struct fb_info *info, struct vm_area_struct *vma)
{
	struct drm_fb_helper *helper = (struct drm_fb_helper *)info->par;
	struct drm_gem_object *bo = msm_framebuffer_bo(helper->fb, 0);

	return drm_gem_prime_mmap(bo, vma);
}

#define MSM_FBDEV_SPLASH_RESENDS	20

static bool msm_fbdev_has_splash;
static struct drm_fb_helper *msm_fbdev_splash_helper;
static int msm_fbdev_splash_sent;

/*
 * A command mode panel keeps showing the last frame it received, but can miss
 * the one that is sent right after it was turned on. Repeat the logo until
 * userspace takes over.
 */
static void msm_fbdev_splash_work_fn(struct work_struct *work)
{
	struct drm_framebuffer *fb = msm_fbdev_splash_helper->fb;
	int ret;

	if (!READ_ONCE(msm_fbdev_has_splash))
		return;

	ret = fb->funcs->dirty(fb, NULL, 0, 0, NULL, 0);
	if (!msm_fbdev_splash_sent || ret)
		drm_info(fb->dev, "bootloader logo sent again: %d\n", ret);
	if (++msm_fbdev_splash_sent < MSM_FBDEV_SPLASH_RESENDS)
		schedule_delayed_work(to_delayed_work(work), msecs_to_jiffies(500));
}
static DECLARE_DELAYED_WORK(msm_fbdev_splash_work, msm_fbdev_splash_work_fn);

static void msm_fbdev_fb_destroy(struct fb_info *info)
{
	struct drm_fb_helper *helper = (struct drm_fb_helper *)info->par;
	struct drm_framebuffer *fb = helper->fb;
	struct drm_gem_object *bo = msm_framebuffer_bo(fb, 0);

	DBG();

	if (msm_fbdev_splash_helper == helper)
		cancel_delayed_work_sync(&msm_fbdev_splash_work);

	drm_fb_helper_fini(helper);

	/* this will free the backing object */
	msm_gem_put_vaddr(bo);
	drm_framebuffer_remove(fb);

	drm_client_release(&helper->client);
	drm_fb_helper_unprepare(helper);
	kfree(helper);
}

static const struct fb_ops msm_fb_ops = {
	.owner = THIS_MODULE,
	__FB_DEFAULT_DEFERRED_OPS_RDWR(msm_fbdev),
	DRM_FB_HELPER_DEFAULT_OPS,
	__FB_DEFAULT_DEFERRED_OPS_DRAW(msm_fbdev),
	.fb_mmap = msm_fbdev_mmap,
	.fb_destroy = msm_fbdev_fb_destroy,
};

static int msm_fbdev_fb_dirty(struct drm_fb_helper *helper,
			      struct drm_clip_rect *clip)
{
	struct drm_device *dev = helper->dev;
	int ret;

	/* Call damage handlers only if necessary */
	if (!(clip->x1 < clip->x2 && clip->y1 < clip->y2))
		return 0;

	if (helper->fb->funcs->dirty) {
		ret = helper->fb->funcs->dirty(helper->fb, NULL, 0, 0, clip, 1);
		if (drm_WARN_ONCE(dev, ret, "Dirty helper failed: ret=%d\n", ret))
			return ret;
	}

	return 0;
}

static const struct drm_fb_helper_funcs msm_fbdev_helper_funcs = {
	.fb_dirty = msm_fbdev_fb_dirty,
};

/*
 * The OPLUS bootloader draws its logo as 1080x2400 XRGB8888 at the start of the
 * splash region and lets the display scale it up. The panel is initialised
 * again here, so copy the logo into the first frame, otherwise the screen is
 * black until userspace draws something.
 */
#define SPLASH_WIDTH	1080
#define SPLASH_HEIGHT	2400

static u32 msm_fbdev_blend(u32 a, u32 b, u32 frac)
{
	u32 rb = ((a & 0xff00ff) * (256 - frac) + (b & 0xff00ff) * frac) >> 8;
	u32 g = ((a & 0x00ff00) * (256 - frac) + (b & 0x00ff00) * frac) >> 8;

	return (rb & 0xff00ff) | (g & 0x00ff00);
}

static void msm_fbdev_copy_splash(struct drm_framebuffer *fb, void *vaddr)
{
	const size_t stride = SPLASH_WIDTH * sizeof(u32);
	const size_t size = stride * SPLASH_HEIGHT;
	unsigned int x, y, w = fb->width, h = fb->height;
	struct device_node *np;
	struct resource res;
	u32 *src, *line;
	bool found = false;

	if (!of_machine_is_compatible("oplus,sm8350") ||
	    fb->format->format != DRM_FORMAT_XRGB8888 || w < 2 || h < 2)
		return;

	for_each_node_with_property(np, "label") {
		if (of_property_match_string(np, "label", "cont_splash_region") < 0)
			continue;
		found = !of_address_to_resource(np, 0, &res) && resource_size(&res) >= size;
		of_node_put(np);
		break;
	}
	if (!found)
		return;

	src = memremap(res.start, size, MEMREMAP_WB);
	line = kmalloc_array(w, sizeof(*line), GFP_KERNEL);
	if (!src || !line)
		goto out;

	/* The unused byte is always the same in a picture, but not in stale data. */
	for (x = 0; x < SPLASH_WIDTH * SPLASH_HEIGHT; x += 61)
		if ((src[x] ^ src[0]) >> 24)
			goto out;

	for (y = 0; y < h; y++) {
		u32 pos = (u64)y * ((SPLASH_HEIGHT - 1) << 8) / (h - 1);
		const u32 *a = src + (pos >> 8) * SPLASH_WIDTH;
		const u32 *b = (pos >> 8) < SPLASH_HEIGHT - 1 ? a + SPLASH_WIDTH : a;

		/* Most of the picture is black, and so is the new buffer. */
		if (!memchr_inv(a, 0, stride) && !memchr_inv(b, 0, stride))
			continue;

		for (x = 0; x < w; x++) {
			u32 px = (u64)x * ((SPLASH_WIDTH - 1) << 8) / (w - 1);
			u32 l = px >> 8, n = min(l + 1, SPLASH_WIDTH - 1U);

			line[x] = msm_fbdev_blend(msm_fbdev_blend(a[l], a[n], px & 0xff),
						  msm_fbdev_blend(b[l], b[n], px & 0xff),
						  pos & 0xff);
		}
		memcpy(vaddr + y * fb->pitches[0], line, w * sizeof(*line));
	}
	WRITE_ONCE(msm_fbdev_has_splash, true);
	drm_info(fb->dev, "bootloader logo copied, %ux%u\n", w, h);
out:
	kfree(line);
	if (src)
		memunmap(src);
}

/*
 * This buffer is shown again when the last user of the display goes away, e.g.
 * during shutdown. Clear the logo once userspace has replaced it.
 */
void msm_fbdev_drop_splash(struct drm_device *dev)
{
	struct drm_fb_helper *helper = dev->fb_helper;
	struct drm_plane *plane;
	bool visible = false;

	if (!READ_ONCE(msm_fbdev_has_splash) || !helper || !helper->fb || !helper->info)
		return;

	drm_modeset_lock_all(dev);
	drm_for_each_plane(plane, dev)
		if (plane->state && plane->state->fb == helper->fb)
			visible = true;
	drm_modeset_unlock_all(dev);
	if (visible)
		return;

	WRITE_ONCE(msm_fbdev_has_splash, false);
	memset(helper->info->screen_buffer, 0, helper->info->screen_size);
}

int msm_fbdev_driver_fbdev_probe(struct drm_fb_helper *helper,
				 struct drm_fb_helper_surface_size *sizes)
{
	struct drm_device *dev = helper->dev;
	struct msm_drm_private *priv = dev->dev_private;
	struct fb_info *fbi = helper->info;
	struct drm_framebuffer *fb = NULL;
	struct drm_gem_object *bo;
	uint64_t paddr;
	uint32_t format;
	int ret, pitch;

	format = drm_mode_legacy_fb_format(sizes->surface_bpp, sizes->surface_depth);

	DBG("create fbdev: %dx%d@%d (%dx%d)", sizes->surface_width,
			sizes->surface_height, sizes->surface_bpp,
			sizes->fb_width, sizes->fb_height);

	pitch = align_pitch(sizes->surface_width, sizes->surface_bpp);
	fb = msm_alloc_stolen_fb(dev, sizes->surface_width,
			sizes->surface_height, pitch, format);

	if (IS_ERR(fb)) {
		DRM_DEV_ERROR(dev->dev, "failed to allocate fb\n");
		return PTR_ERR(fb);
	}

	bo = msm_framebuffer_bo(fb, 0);

	/*
	 * NOTE: if we can be guaranteed to be able to map buffer
	 * in panic (ie. lock-safe, etc) we could avoid pinning the
	 * buffer now:
	 */
	ret = msm_gem_get_and_pin_iova(bo, priv->kms->vm, &paddr);
	if (ret) {
		DRM_DEV_ERROR(dev->dev, "failed to get buffer obj iova: %d\n", ret);
		goto fail;
	}

	DBG("fbi=%p, dev=%p", fbi, dev);

	helper->funcs = &msm_fbdev_helper_funcs;
	helper->fb = fb;

	fbi->fbops = &msm_fb_ops;

	drm_fb_helper_fill_info(fbi, helper, sizes);

	fbi->screen_buffer = msm_gem_get_vaddr(bo);
	if (IS_ERR(fbi->screen_buffer)) {
		ret = PTR_ERR(fbi->screen_buffer);
		goto fail;
	}
	fbi->screen_size = bo->size;
	fbi->fix.smem_start = paddr;
	fbi->fix.smem_len = bo->size;

	msm_fbdev_copy_splash(fb, fbi->screen_buffer);
	if (msm_fbdev_has_splash) {
		msm_fbdev_splash_helper = helper;
		schedule_delayed_work(&msm_fbdev_splash_work, msecs_to_jiffies(400));
	}

	DBG("par=%p, %dx%d", fbi->par, fbi->var.xres, fbi->var.yres);
	DBG("allocated %dx%d fb", fb->width, fb->height);

	return 0;

fail:
	drm_framebuffer_remove(fb);
	return ret;
}
