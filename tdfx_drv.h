/* tdfx.h -- 3dfx DRM template customization -*- linux-c -*-
 * Created: Wed Feb 14 12:32:32 2001 by gareth@valinux.com
 */
/*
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
 * VA LINUX SYSTEMS AND/OR ITS SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 *
 * Authors:
 *    Gareth Hughes <gareth@valinux.com>
 */

#ifndef __TDFX_H__
#define __TDFX_H__

#include <linux/types.h>
#include <linux/mutex.h>
#include <linux/io.h>
#include <linux/pci.h>
#include <linux/version.h>

#include <drm/drm_device.h>

#include "tdfx_regs.h"

/*
 * Kernel 6.2 removed the legacy DRM infrastructure (drm_legacy_pci_init,
 * DRIVER_LEGACY, .load/.unload callbacks, dev->dev_private).  On older
 * kernels we keep the original code path; on 6.2+ we use the modern
 * PCI probe/remove + devm_drm_dev_alloc pattern.
 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 2, 0)
#define TDFX_USE_LEGACY_DRM 1
#else
#define TDFX_USE_LEGACY_DRM 0
#endif

/* General customization:
 */

#define DRIVER_AUTHOR		"VA Linux Systems Inc."

#define DRIVER_NAME		"tdfx"
#define DRIVER_DESC		"3dfx Banshee/Voodoo3/Voodoo5"
#define DRIVER_DATE		"20260327"

#define DRIVER_MAJOR		2
#define DRIVER_MINOR		0
#define DRIVER_PATCHLEVEL	0

/* Maximum number of chips in a multi-chip card */
#define TDFX_MAX_CHIPS		4

enum tdfx_chip_type {
	TDFX_CHIP_BANSHEE = 0,
	TDFX_CHIP_VOODOO3,
	TDFX_CHIP_VSA100,
};

struct tdfx_chip {
	struct pci_dev *pdev;
	void __iomem *mmio;
	resource_size_t mmio_start;
	resource_size_t mmio_len;
	int chip_id;			/* 0=master, 1=slave, ... */
};

struct tdfx_private {
#if !TDFX_USE_LEGACY_DRM
	struct drm_device drm;		/* embedded for container_of(); must be first */
#endif
	struct drm_device *dev;
	struct pci_dev *pdev;		/* master PCI device */
	enum tdfx_chip_type chip_type;
	int num_chips;
	struct tdfx_chip chips[TDFX_MAX_CHIPS];

	/* SLI state */
	bool sli_enabled;
	int sli_lines_log2;
	struct mutex sli_mutex;
};

#if !TDFX_USE_LEGACY_DRM
static inline struct tdfx_private *to_tdfx_private(struct drm_device *dev)
{
	return container_of(dev, struct tdfx_private, drm);
}
#endif

/* ------------------------------------------------------------------ */
/* MMIO register access helpers                                       */
/* ------------------------------------------------------------------ */
static inline u32 tdfx_read(struct tdfx_chip *chip, u32 reg)
{
	return readl(chip->mmio + reg);
}

static inline void tdfx_write(struct tdfx_chip *chip, u32 reg, u32 val)
{
	writel(val, chip->mmio + reg);
}

/* ------------------------------------------------------------------ */
/* SLI functions (tdfx_sli.c)                                         */
/* ------------------------------------------------------------------ */
int tdfx_detect_chips(struct tdfx_private *tdfx_priv);
int tdfx_sli_enable(struct tdfx_private *tdfx_priv);
void tdfx_sli_disable(struct tdfx_private *tdfx_priv);

#endif /* __TDFX_H__ */
