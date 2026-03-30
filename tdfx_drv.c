/* tdfx_drv.c -- tdfx driver -*- linux-c -*-
 * Created: Thu Oct  7 10:38:32 1999 by faith@precisioninsight.com
 *
 * Copyright 1999 Precision Insight, Inc., Cedar Park, Texas.
 * Copyright 2000 VA Linux Systems, Inc., Sunnyvale, California.
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 *
 * Authors:
 *    Rickard E. (Rik) Faith <faith@valinux.com>
 *    Daryll Strauss <daryll@valinux.com>
 *    Gareth Hughes <gareth@valinux.com>
 */

#include <linux/module.h>
#include <linux/pci.h>
#include <linux/slab.h>

#include <drm/drm_drv.h>
#include <drm/drm_file.h>
#include <drm/drm_ioctl.h>

#include "tdfx_drv.h"

#if TDFX_USE_LEGACY_DRM
#include <drm/drm_legacy.h>
#endif

/*
 * PCI device ID table with driver_data indicating chip type.
 * Covers Banshee, Voodoo3, and all VSA-100 variants.
 */
static const struct pci_device_id pciidlist[] = {
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, TDFX_PCI_ID_BANSHEE),
	  .driver_data = TDFX_CHIP_BANSHEE },
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, TDFX_PCI_ID_VELOCITY),
	  .driver_data = TDFX_CHIP_VOODOO3 },
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, TDFX_PCI_ID_VOODOO3),
	  .driver_data = TDFX_CHIP_VOODOO3 },
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, TDFX_PCI_ID_VOODOO4),
	  .driver_data = TDFX_CHIP_VSA100 },
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, TDFX_PCI_ID_VOODOO5),
	  .driver_data = TDFX_CHIP_VSA100 },
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, TDFX_PCI_ID_VOODOO5_OLD),
	  .driver_data = TDFX_CHIP_VSA100 },
	{ 0, }
};
MODULE_DEVICE_TABLE(pci, pciidlist);

/* ------------------------------------------------------------------ */
/* Shared hardware init / teardown (used by both legacy and modern)   */
/* ------------------------------------------------------------------ */

/**
 * tdfx_hw_init - Detect chips and enable SLI
 * @tdfx_priv: driver private data (pdev, dev, sli_mutex must be set)
 *
 * Returns 0 on success, negative errno on fatal failure.
 */
static int tdfx_hw_init(struct tdfx_private *tdfx_priv)
{
	int ret;

	ret = tdfx_detect_chips(tdfx_priv);
	if (ret) {
		dev_err(&tdfx_priv->pdev->dev,
			"chip detection failed: %d\n", ret);
		return ret;
	}

	/* Enable SLI if dual VSA-100 detected */
	if (tdfx_priv->num_chips > 1 &&
	    tdfx_priv->chip_type == TDFX_CHIP_VSA100) {
		ret = tdfx_sli_enable(tdfx_priv);
		if (ret) {
			dev_warn(&tdfx_priv->pdev->dev,
				 "SLI enable failed (%d), continuing single-chip\n",
				 ret);
			/* Non-fatal: fall back to single chip */
		}
	}

	return 0;
}

/**
 * tdfx_hw_fini - Disable SLI and release slave PCI device
 * @tdfx_priv: driver private data
 */
static void tdfx_hw_fini(struct tdfx_private *tdfx_priv)
{
	int i;

	tdfx_sli_disable(tdfx_priv);

	/* Release all slave PCI devices */
	for (i = 1; i < tdfx_priv->num_chips; i++) {
		if (tdfx_priv->chips[i].pdev) {
			pci_disable_device(tdfx_priv->chips[i].pdev);
			pci_dev_put(tdfx_priv->chips[i].pdev);
		}
	}
}

/* ================================================================== */
/* Legacy DRM path (kernels < 6.2 with CONFIG_DRM_LEGACY=y)          */
/* ================================================================== */

#if TDFX_USE_LEGACY_DRM

/**
 * tdfx_driver_load - Initialize tdfx hardware state (legacy path)
 * @dev: DRM device
 * @flags: driver_data from PCI ID table (unused directly)
 *
 * Called by drm_legacy_pci_init after the DRM device is registered.
 * Allocates driver private data, detects chips, and enables SLI
 * if a dual VSA-100 configuration is found.
 */
static int tdfx_driver_load(struct drm_device *dev, unsigned long flags)
{
	struct tdfx_private *tdfx_priv;
	int ret;

	tdfx_priv = kzalloc(sizeof(*tdfx_priv), GFP_KERNEL);
	if (!tdfx_priv)
		return -ENOMEM;

	tdfx_priv->dev = dev;
	tdfx_priv->pdev = to_pci_dev(dev->dev);
	mutex_init(&tdfx_priv->sli_mutex);

	dev->dev_private = tdfx_priv;

	ret = tdfx_hw_init(tdfx_priv);
	if (ret) {
		kfree(tdfx_priv);
		dev->dev_private = NULL;
		return ret;
	}

	return 0;
}

/**
 * tdfx_driver_unload - Clean up tdfx hardware state (legacy path)
 * @dev: DRM device
 */
static void tdfx_driver_unload(struct drm_device *dev)
{
	struct tdfx_private *tdfx_priv = dev->dev_private;

	if (!tdfx_priv)
		return;

	tdfx_hw_fini(tdfx_priv);

	kfree(tdfx_priv);
	dev->dev_private = NULL;
}

static const struct file_operations tdfx_driver_fops = {
	.owner = THIS_MODULE,
	.open = drm_open,
	.release = drm_release,
	.unlocked_ioctl = drm_ioctl,
	.mmap = drm_legacy_mmap,
	.poll = drm_poll,
	.compat_ioctl = drm_compat_ioctl,
	.llseek = noop_llseek,
};

static struct drm_driver driver = {
	.driver_features = DRIVER_LEGACY,
	.load = tdfx_driver_load,
	.unload = tdfx_driver_unload,
	.fops = &tdfx_driver_fops,
	.name = DRIVER_NAME,
	.desc = DRIVER_DESC,
	.date = DRIVER_DATE,
	.major = DRIVER_MAJOR,
	.minor = DRIVER_MINOR,
	.patchlevel = DRIVER_PATCHLEVEL,
};

static struct pci_driver tdfx_pci_driver = {
	.name = DRIVER_NAME,
	.id_table = pciidlist,
};

static int __init tdfx_init(void)
{
	return drm_legacy_pci_init(&driver, &tdfx_pci_driver);
}

static void __exit tdfx_exit(void)
{
	drm_legacy_pci_exit(&driver, &tdfx_pci_driver);
}

module_init(tdfx_init);
module_exit(tdfx_exit);

/* ================================================================== */
/* Modern DRM path (kernels >= 6.2, no legacy infrastructure)         */
/* ================================================================== */

#else /* !TDFX_USE_LEGACY_DRM */

static const struct file_operations tdfx_driver_fops = {
	.owner = THIS_MODULE,
	.open = drm_open,
	.release = drm_release,
	.unlocked_ioctl = drm_ioctl,
	.poll = drm_poll,
	.compat_ioctl = drm_compat_ioctl,
	.llseek = noop_llseek,
};

static const struct drm_driver driver = {
	.fops = &tdfx_driver_fops,
	.name = DRIVER_NAME,
	.desc = DRIVER_DESC,
	.date = DRIVER_DATE,
	.major = DRIVER_MAJOR,
	.minor = DRIVER_MINOR,
	.patchlevel = DRIVER_PATCHLEVEL,
};

static int tdfx_pci_probe(struct pci_dev *pdev,
			   const struct pci_device_id *ent)
{
	struct tdfx_private *tdfx_priv;
	struct drm_device *dev;
	int ret;

	ret = pcim_enable_device(pdev);
	if (ret)
		return ret;

	tdfx_priv = devm_drm_dev_alloc(&pdev->dev, &driver,
					struct tdfx_private, drm);
	if (IS_ERR(tdfx_priv))
		return PTR_ERR(tdfx_priv);

	dev = &tdfx_priv->drm;
	tdfx_priv->dev = dev;
	tdfx_priv->pdev = pdev;
	mutex_init(&tdfx_priv->sli_mutex);

	pci_set_drvdata(pdev, dev);

	ret = tdfx_hw_init(tdfx_priv);
	if (ret)
		return ret;

	ret = drm_dev_register(dev, ent->driver_data);
	if (ret) {
		tdfx_hw_fini(tdfx_priv);
		return ret;
	}

	return 0;
}

static void tdfx_pci_remove(struct pci_dev *pdev)
{
	struct drm_device *dev = pci_get_drvdata(pdev);
	struct tdfx_private *tdfx_priv = to_tdfx_private(dev);

	drm_dev_unregister(dev);
	tdfx_hw_fini(tdfx_priv);
}

static struct pci_driver tdfx_pci_driver = {
	.name = DRIVER_NAME,
	.id_table = pciidlist,
	.probe = tdfx_pci_probe,
	.remove = tdfx_pci_remove,
};

module_pci_driver(tdfx_pci_driver);

#endif /* TDFX_USE_LEGACY_DRM */

MODULE_AUTHOR(DRIVER_AUTHOR);
MODULE_DESCRIPTION(DRIVER_DESC);
MODULE_LICENSE("GPL v2");
