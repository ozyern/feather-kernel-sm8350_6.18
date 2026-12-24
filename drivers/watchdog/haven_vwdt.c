// SPDX-License-Identifier: GPL-2.0-only
/*
 * Virtual watchdog of the Haven hypervisor on Qualcomm SM8350.
 *
 * The kernel feeds it from a timer. When the kernel locks up completely, the
 * hypervisor resets the phone. The memory survives that, so the pstore log of
 * the hang can be read on the next boot.
 */
#include <linux/arm-smccc.h>
#include <linux/jiffies.h>
#include <linux/mod_devicetable.h>
#include <linux/platform_device.h>
#include <linux/pm.h>
#include <linux/reboot.h>
#include <linux/timer.h>

#define VWDT_CALL(n)	ARM_SMCCC_CALL_VAL(ARM_SMCCC_FAST_CALL, ARM_SMCCC_SMC_32, \
					   ARM_SMCCC_OWNER_VENDOR_HYP, n)
#define VWDT_CONTROL	VWDT_CALL(5)
#define VWDT_PET	VWDT_CALL(7)
#define VWDT_SET_TIME	VWDT_CALL(8)

/* Bit 1 is reserved and must be set. */
#define VWDT_DISABLE	2
#define VWDT_ENABLE	3

#define VWDT_PET_SECS	8
#define VWDT_BARK_MS	30000
#define VWDT_BITE_MS	32000

struct haven_vwdt {
	struct timer_list timer;
	struct notifier_block reboot_nb;
};

static unsigned long vwdt_call(u32 fn, u32 arg1, u32 arg2)
{
	struct arm_smccc_res res;

	arm_smccc_1_1_smc(fn, arg1, arg2, &res);
	return res.a0;
}

static void vwdt_tick(struct timer_list *t)
{
	vwdt_call(VWDT_PET, 0, 0);
	mod_timer(t, jiffies + VWDT_PET_SECS * HZ);
}

static int vwdt_start(struct haven_vwdt *wdt)
{
	/* Enabling fails when it already runs, the boot loader may have done it. */
	vwdt_call(VWDT_CONTROL, VWDT_DISABLE, 0);
	if (vwdt_call(VWDT_SET_TIME, VWDT_BARK_MS, VWDT_BITE_MS))
		return -EIO;
	if (vwdt_call(VWDT_CONTROL, VWDT_ENABLE, 0))
		return -EIO;
	vwdt_call(VWDT_PET, 0, 0);
	mod_timer(&wdt->timer, jiffies + VWDT_PET_SECS * HZ);
	return 0;
}

static void vwdt_stop(struct haven_vwdt *wdt)
{
	timer_delete_sync(&wdt->timer);
	vwdt_call(VWDT_CONTROL, VWDT_DISABLE, 0);
}

/* Stop feeding on a restart, so that one which hangs still finishes. */
static int vwdt_reboot(struct notifier_block *nb, unsigned long action, void *data)
{
	struct haven_vwdt *wdt = container_of(nb, struct haven_vwdt, reboot_nb);

	if (action == SYS_RESTART) {
		timer_shutdown_sync(&wdt->timer);
		vwdt_call(VWDT_PET, 0, 0);
	}
	return NOTIFY_DONE;
}

static int vwdt_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct haven_vwdt *wdt;
	int ret;

	wdt = devm_kzalloc(dev, sizeof(*wdt), GFP_KERNEL);
	if (!wdt)
		return -ENOMEM;
	timer_setup(&wdt->timer, vwdt_tick, 0);
	platform_set_drvdata(pdev, wdt);

	ret = vwdt_start(wdt);
	if (ret) {
		vwdt_stop(wdt);
		return dev_err_probe(dev, ret, "the hypervisor refused the watchdog\n");
	}

	wdt->reboot_nb.notifier_call = vwdt_reboot;
	ret = devm_register_reboot_notifier(dev, &wdt->reboot_nb);
	if (ret) {
		vwdt_stop(wdt);
		return ret;
	}
	dev_info(dev, "restarting after %u s without a sign of life\n", VWDT_BITE_MS / 1000);
	return 0;
}

/*
 * Timers do not run in suspend-to-idle. This device is created early, so it is
 * the last one to suspend and the first to resume, and covers the others.
 */
static int vwdt_suspend_noirq(struct device *dev)
{
	vwdt_stop(dev_get_drvdata(dev));
	return 0;
}

static int vwdt_resume_noirq(struct device *dev)
{
	if (vwdt_start(dev_get_drvdata(dev)))
		dev_warn(dev, "could not start again after suspend\n");
	return 0;
}

static const struct dev_pm_ops vwdt_pm_ops = {
	NOIRQ_SYSTEM_SLEEP_PM_OPS(vwdt_suspend_noirq, vwdt_resume_noirq)
};

static const struct of_device_id vwdt_match[] = {
	{ .compatible = "qcom,hh-watchdog" },
	{ }
};

static struct platform_driver vwdt_driver = {
	.probe = vwdt_probe,
	.driver = {
		.name = "haven-vwdt",
		.of_match_table = vwdt_match,
		.pm = pm_sleep_ptr(&vwdt_pm_ops),
		.suppress_bind_attrs = true,
	},
};
builtin_platform_driver(vwdt_driver);
