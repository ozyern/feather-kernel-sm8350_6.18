// SPDX-License-Identifier: GPL-2.0-only
/*
 * Battery current limiting (BCL) of PMIC5 generation Qualcomm PMICs.
 *
 * The PMIC compares the battery voltage and current with three alarm levels
 * that the bootloader has set. A weak or cold battery reaches them under load
 * well before it is empty. Each level is a thermal sensor here, so that the
 * device tree can bind CPU and GPU cooling to it before the voltage collapses.
 *
 * Based on bcl_pmic5.c, Copyright (c) 2018-2021, The Linux Foundation.
 */

#include <linux/bits.h>
#include <linux/interrupt.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/property.h>
#include <linux/regmap.h>
#include <linux/thermal.h>

#define BCL_IRQ_STATUS		0x08
#define BCL_MONITOR_EN		0x46
#define BCL_ENABLE		BIT(7)

#define BCL_NUM_LEVELS		3
/* Not a temperature: what a sensor reports while its alarm is active. */
#define BCL_ACTIVE		1000

struct bcl;

struct bcl_level {
	struct bcl *bcl;
	struct thermal_zone_device *tz;
	unsigned int index;
};

struct bcl {
	struct regmap *regmap;
	u32 base;
	struct bcl_level level[BCL_NUM_LEVELS];
};

static int bcl_get_temp(struct thermal_zone_device *tz, int *temp)
{
	struct bcl_level *level = thermal_zone_device_priv(tz);
	unsigned int status;
	int ret;

	ret = regmap_read(level->bcl->regmap, level->bcl->base + BCL_IRQ_STATUS, &status);
	if (ret)
		return ret;

	*temp = status & BIT(level->index) ? BCL_ACTIVE : 0;
	return 0;
}

static const struct thermal_zone_device_ops bcl_ops = {
	.get_temp = bcl_get_temp,
};

static irqreturn_t bcl_irq(int irq, void *data)
{
	struct bcl_level *level = data;

	thermal_zone_device_update(level->tz, THERMAL_EVENT_UNSPECIFIED);
	return IRQ_HANDLED;
}

static int bcl_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct bcl *bcl;
	int i, irq, ret;

	bcl = devm_kzalloc(dev, sizeof(*bcl), GFP_KERNEL);
	if (!bcl)
		return -ENOMEM;

	bcl->regmap = dev_get_regmap(dev->parent, NULL);
	if (!bcl->regmap)
		return -ENODEV;

	ret = device_property_read_u32(dev, "reg", &bcl->base);
	if (ret)
		return ret;

	ret = regmap_write(bcl->regmap, bcl->base + BCL_MONITOR_EN, BCL_ENABLE);
	if (ret)
		return dev_err_probe(dev, ret, "cannot enable the monitor\n");

	for (i = 0; i < BCL_NUM_LEVELS; i++) {
		struct bcl_level *level = &bcl->level[i];

		level->bcl = bcl;
		level->index = i;
		level->tz = devm_thermal_of_zone_register(dev, i, level, &bcl_ops);
		if (IS_ERR(level->tz)) {
			if (PTR_ERR(level->tz) == -ENODEV)
				continue;
			return dev_err_probe(dev, PTR_ERR(level->tz),
					     "cannot register level %d\n", i);
		}

		irq = platform_get_irq(pdev, i);
		if (irq < 0)
			return irq;

		ret = devm_request_threaded_irq(dev, irq, NULL, bcl_irq, IRQF_ONESHOT,
						dev_name(dev), level);
		if (ret)
			return dev_err_probe(dev, ret, "cannot request level %d\n", i);
	}

	return 0;
}

static const struct of_device_id bcl_match[] = {
	{ .compatible = "qcom,bcl-v5" },
	{ }
};
MODULE_DEVICE_TABLE(of, bcl_match);

static struct platform_driver bcl_driver = {
	.driver = {
		.name = "qcom-spmi-bcl",
		.of_match_table = bcl_match,
	},
	.probe = bcl_probe,
};
module_platform_driver(bcl_driver);

MODULE_DESCRIPTION("Qualcomm PMIC battery current limiting driver");
MODULE_LICENSE("GPL");
