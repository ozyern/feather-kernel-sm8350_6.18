/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __OPLUS_PANEL_H__
#define __OPLUS_PANEL_H__

#include <linux/errno.h>
#include <linux/types.h>

struct drm_atomic_state;
struct drm_display_mode;

struct oplus_fod_state {
	u8 alpha;	/* of the black layer, 255 hides everything */
	bool lit;	/* brightness is not zero */
	bool aod;	/* always-on mode */
};

/* Stock display controls of the SM8350 OPLUS panels, -ENODEV if not fitted. */
#if IS_BUILTIN(CONFIG_DRM_PANEL_SAMSUNG_AMS662ZS01)
int ams662zs01_set_hbm(bool on);
int ams662zs01_set_power_status(int status);
#else
static inline int ams662zs01_set_hbm(bool on) { return -ENODEV; }
static inline int ams662zs01_set_power_status(int status) { return -ENODEV; }
#endif

#if IS_BUILTIN(CONFIG_DRM_PANEL_SAMSUNG_AMB670YF01)
int amb670yf01_set_hbm(bool on);
int amb670yf01_get_fod_state(struct oplus_fod_state *fod);
int amb670yf01_set_power_status(int status);
int amb670yf01_set_refresh_120(bool enabled);
long amb670yf01_set_mode(const struct drm_display_mode *mode);
#else
static inline int amb670yf01_set_hbm(bool on) { return -ENODEV; }
static inline int amb670yf01_get_fod_state(struct oplus_fod_state *fod)
{
	return -ENODEV;
}
static inline int amb670yf01_set_power_status(int status) { return -ENODEV; }
static inline int amb670yf01_set_refresh_120(bool enabled) { return -ENODEV; }
static inline long amb670yf01_set_mode(const struct drm_display_mode *mode)
{
	return -ENODEV;
}
#endif

/* Local high brightness for the optical fingerprint sensor. */
static inline int oplus_panel_set_hbm(bool on)
{
	int ret = ams662zs01_set_hbm(on);

	return ret == -ENODEV ? amb670yf01_set_hbm(on) : ret;
}

/* The bright spot below the finger is, or is no longer, part of the picture. */
#if IS_BUILTIN(CONFIG_OPLUS_GOODIX_OPTICAL_FP)
void goodix_fp_spot_shown(bool shown);
void goodix_fp_brightness_changed(void);
bool goodix_fp_dimlayer(void);
bool goodix_fp_pressed(void);
#else
static inline void goodix_fp_spot_shown(bool shown) { }
static inline void goodix_fp_brightness_changed(void) { }
static inline bool goodix_fp_dimlayer(void) { return false; }
static inline bool goodix_fp_pressed(void) { return false; }
#endif

/*
 * Send the current picture again with the new fingerprint state. -EOPNOTSUPP if
 * the display driver does not control the fingerprint light of this panel.
 */
#if IS_BUILTIN(CONFIG_DRM_MSM_DPU)
int dpu_crtc_fod_refresh(void);
void dpu_crtc_fod_update_hbm(struct drm_atomic_state *state);
void dpu_crtc_fod_frame_done(struct drm_atomic_state *state);
#else
static inline int dpu_crtc_fod_refresh(void) { return -EOPNOTSUPP; }
static inline void dpu_crtc_fod_update_hbm(struct drm_atomic_state *state) { }
static inline void dpu_crtc_fod_frame_done(struct drm_atomic_state *state) { }
#endif

/* 0 off, 1 doze, 2 on, 3 doze suspend */
static inline int oplus_panel_set_power_status(int status)
{
	int ret = ams662zs01_set_power_status(status);

	return ret == -ENODEV ? amb670yf01_set_power_status(status) : ret;
}

#endif
