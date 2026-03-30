// SPDX-License-Identifier: GPL-2.0-only
/*
 * tdfx_sli.c -- SLI support for dual VSA-100 (Voodoo 5 5500)
 *
 * Ported from xf86-video-tdfx/src/tdfx_sli.c
 * Original authors: Scott Bertin, 3dfx Interactive
 *
 * This implements 2-chip and 4-chip digital scanline interleave (SLI).
 * AA modes and analog SLI are not supported.
 */

#include <linux/module.h>
#include <linux/pci.h>
#include <linux/delay.h>
#include <linux/log2.h>
#include <linux/mutex.h>

#include <drm/drm_drv.h>
#include <drm/drm_device.h>

#include "tdfx_drv.h"

/* AA clock output delay value from DDX reference */
#define TDFX_AACLKOUTDEL	0x2

/* Swap buffer algorithm: syncin */
#define TDFX_CFGSWAPALGORITHM	0x1

/* Module parameter */
static bool enable_sli = true;
module_param(enable_sli, bool, 0644);
MODULE_PARM_DESC(enable_sli, "Enable SLI on dual VSA-100 cards (default: true)");

/**
 * tdfx_detect_chip_type - Determine chip type from PCI device ID
 * @devid: PCI device ID
 *
 * Returns the chip type enum value.
 */
static enum tdfx_chip_type tdfx_detect_chip_type(u16 devid)
{
	if (TDFX_IS_NAPALM(devid))
		return TDFX_CHIP_VSA100;
	if (devid == TDFX_PCI_ID_VOODOO3 || devid == TDFX_PCI_ID_VELOCITY)
		return TDFX_CHIP_VOODOO3;
	return TDFX_CHIP_BANSHEE;
}

/**
 * tdfx_map_chip - Map BAR0 MMIO for a single chip
 * @chip: chip structure to populate
 * @pdev: PCI device for this chip
 * @chip_id: chip index (0=master, 1=slave)
 * @devm_dev: device to bind devm resource lifetime to (always the master)
 *
 * Returns 0 on success, negative errno on failure.
 */
static int tdfx_map_chip(struct tdfx_chip *chip, struct pci_dev *pdev,
			 int chip_id, struct device *devm_dev)
{
	chip->pdev = pdev;
	chip->chip_id = chip_id;
	chip->mmio_start = pci_resource_start(pdev, 0);
	chip->mmio_len = pci_resource_len(pdev, 0);

	if (!chip->mmio_start || !chip->mmio_len) {
		dev_err(&pdev->dev, "chip %d: BAR0 not available\n", chip_id);
		return -ENODEV;
	}

	/*
	 * Use the master device for devm lifetime so that all MMIO
	 * mappings are cleaned up together during driver unbind.
	 */
	chip->mmio = devm_ioremap(devm_dev, chip->mmio_start,
				  chip->mmio_len);
	if (!chip->mmio) {
		dev_err(&pdev->dev, "chip %d: failed to map BAR0 (%pR)\n",
			chip_id, &pdev->resource[0]);
		return -ENOMEM;
	}

	dev_dbg(&pdev->dev, "chip %d: MMIO at %pa (len %pa)\n",
		chip_id, &chip->mmio_start, &chip->mmio_len);
	return 0;
}

/**
 * tdfx_detect_chips - Detect and map all VSA-100 chips
 * @tdfx_priv: driver private data (pdev must be set)
 *
 * The master is function 0. Slave chips occupy functions 1-3 on the
 * same PCI bus/device (multi-function device). The Voodoo 5 5500 has
 * 2 chips (fn 0-1) and the Voodoo 5 6000 has 4 chips (fn 0-3).
 *
 * Returns 0 on success, negative errno on failure.
 */
int tdfx_detect_chips(struct tdfx_private *tdfx_priv)
{
	struct pci_dev *master = tdfx_priv->pdev;
	int ret, fn;

	tdfx_priv->chip_type = tdfx_detect_chip_type(master->device);
	tdfx_priv->num_chips = 1;

	/* Map master chip (function 0) */
	ret = tdfx_map_chip(&tdfx_priv->chips[0], master, 0,
			    &master->dev);
	if (ret)
		return ret;

	/* Only VSA-100 supports multi-chip */
	if (tdfx_priv->chip_type != TDFX_CHIP_VSA100) {
		dev_info(&master->dev,
			 "single-chip %s detected\n",
			 tdfx_priv->chip_type == TDFX_CHIP_VOODOO3 ?
			 "Voodoo3" : "Banshee");
		return 0;
	}

	/* Probe functions 1-3 for additional VSA-100 chips */
	for (fn = 1; fn < TDFX_MAX_CHIPS; fn++) {
		unsigned int devfn_slave;
		struct pci_dev *slave;

		devfn_slave = PCI_DEVFN(PCI_SLOT(master->devfn), fn);
		slave = pci_get_slot(master->bus, devfn_slave);
		if (!slave)
			break;

		/* Verify this function is also a 3dfx VSA-100 */
		if (slave->vendor != master->vendor ||
		    !TDFX_IS_NAPALM(slave->device)) {
			dev_warn(&master->dev,
				 "fn %d device %04x:%04x is not VSA-100, ignoring\n",
				 fn, slave->vendor, slave->device);
			pci_dev_put(slave);
			break;
		}

		ret = pci_enable_device(slave);
		if (ret) {
			dev_warn(&master->dev,
				 "failed to enable slave fn %d: %d\n",
				 fn, ret);
			pci_dev_put(slave);
			break;
		}

		ret = tdfx_map_chip(&tdfx_priv->chips[fn], slave, fn,
				    &master->dev);
		if (ret) {
			dev_warn(&master->dev,
				 "failed to map slave fn %d, stopping\n", fn);
			pci_disable_device(slave);
			pci_dev_put(slave);
			break;
		}

		tdfx_priv->num_chips++;

		/*
		 * We keep a reference in chips[fn].pdev for the
		 * lifetime of the driver (released in tdfx_hw_fini).
		 */
	}

	if (tdfx_priv->num_chips == 1) {
		dev_info(&master->dev,
			 "single VSA-100 chip (Voodoo 4)\n");
	} else {
		dev_info(&master->dev,
			 "%d VSA-100 chips detected (%s)\n",
			 tdfx_priv->num_chips,
			 tdfx_priv->num_chips == 4 ?
			 "Voodoo 5 6000" : "Voodoo 5 5500");
	}

	return 0;
}

/**
 * tdfx_sli_enable - Enable multi-chip digital scanline interleave
 * @tdfx_priv: driver private data
 *
 * Ports the TDFXSetupSLI() logic from the DDX driver for 2-chip
 * and 4-chip digital SLI (no AA). Programs all chips with the
 * correct render/compare/scan masks and video compositing muxes.
 *
 * Returns 0 on success, negative errno on failure.
 */
int tdfx_sli_enable(struct tdfx_private *tdfx_priv)
{
	int i, sli_lines_log2, sli_lines;
	int sli_render_mask, sli_compare_mask, sli_scan_mask;
	int n_chips_log2;
	int num_chips = tdfx_priv->num_chips;
	u32 v;

	if (!enable_sli) {
		dev_info(&tdfx_priv->pdev->dev,
			 "SLI disabled by module parameter\n");
		return 0;
	}

	if (num_chips < 2) {
		dev_dbg(&tdfx_priv->pdev->dev,
			"single chip, SLI not applicable\n");
		return 0;
	}

	if (tdfx_priv->chip_type != TDFX_CHIP_VSA100) {
		dev_dbg(&tdfx_priv->pdev->dev,
			"not VSA-100, SLI not supported\n");
		return -EOPNOTSUPP;
	}

	if (num_chips != 2 && num_chips != 4) {
		dev_err(&tdfx_priv->pdev->dev,
			"unsupported chip count %d for SLI\n", num_chips);
		return -EOPNOTSUPP;
	}

	n_chips_log2 = ilog2(num_chips);

	/*
	 * SLI line granularity: 16 lines for <=768 height, 32 for larger.
	 * We default to 16 lines (log2=4) since we do not know the
	 * resolution at this point. The DDX uses virtualY to decide.
	 */
	sli_lines_log2 = 4;
	sli_lines = 1 << sli_lines_log2;

	mutex_lock(&tdfx_priv->sli_mutex);

	for (i = 0; i < num_chips; i++) {
		struct tdfx_chip *chip = &tdfx_priv->chips[i];
		struct pci_dev *pdev = chip->pdev;

		/*
		 * Step 1: Configure PCIINIT0
		 * Set wait states, retry interval = 5, disable IO/MEM
		 * decode on slave (handled by SLI snooping instead).
		 */
		v = tdfx_read(chip, TDFX_PCIINIT0);
		v &= ~(TDFX_PCI_RETRY_INTERVAL | TDFX_PCI_FORCE_FB_HIGH);
		v |= TDFX_PCI_READ_WS | TDFX_PCI_WRITE_WS |
		     TDFX_PCI_DISABLE_IO | TDFX_PCI_DISABLE_MEM |
		     (5 << TDFX_PCI_RETRY_INTERVAL_SHIFT);
		tdfx_write(chip, TDFX_PCIINIT0, v);

		/*
		 * Step 2: Configure TMUGBEINIT (AA clock delay)
		 */
		v = tdfx_read(chip, TDFX_TMUGBEINIT);
		v &= ~(TDFX_AA_CLK_DELAY | TDFX_AA_CLK_INVERT);
		v |= (TDFX_AACLKOUTDEL << TDFX_AA_CLK_DELAY_SHIFT) |
		     TDFX_AA_CLK_INVERT;
		tdfx_write(chip, TDFX_TMUGBEINIT, v);

		/*
		 * Step 3: Configure CFG_INIT_ENABLE
		 * Set swap algorithm and master/slave role.
		 */
		pci_read_config_dword(pdev, TDFX_CFG_INIT_ENABLE, &v);
		v |= (TDFX_CFGSWAPALGORITHM <<
		      TDFX_CFG_SWAPBUFFER_ALGORITHM_SHIFT) |
		     TDFX_CFG_SWAP_ALGORITHM;
		if (i == 0)
			v |= TDFX_CFG_SWAP_MASTER;
		pci_write_config_dword(pdev, TDFX_CFG_INIT_ENABLE, v);

		if (i == 0) {
			/* Master: enable snooping */
			pci_read_config_dword(pdev,
					      TDFX_CFG_INIT_ENABLE, &v);
			v |= TDFX_CFG_SNOOP_EN;
			pci_write_config_dword(pdev,
					       TDFX_CFG_INIT_ENABLE, v);
		} else {
			/* Slave: configure snoop to master's BAR0/BAR1 */
			resource_size_t master_mmio =
				tdfx_priv->chips[0].mmio_start;
			resource_size_t master_lfb =
				pci_resource_start(
					tdfx_priv->chips[0].pdev, 1);

			pci_read_config_dword(pdev,
					      TDFX_CFG_INIT_ENABLE, &v);
			v &= ~TDFX_CFG_SNOOP_MEMBASE0;
			v |= TDFX_CFG_SNOOP_EN |
			     TDFX_CFG_SNOOP_MEMBASE0_EN |
			     TDFX_CFG_SNOOP_MEMBASE1_EN |
			     TDFX_CFG_SNOOP_SLAVE |
			     TDFX_CFG_SNOOP_FBIINIT_WR_EN |
			     (((master_mmio >> 22) & 0x3FF) <<
			      TDFX_CFG_SNOOP_MEMBASE0_SHIFT);
			/* 4-chip requires quick swap on slaves (DDX) */
			if (num_chips > 2)
				v |= TDFX_CFG_SWAP_QUICK;
			pci_write_config_dword(pdev,
					       TDFX_CFG_INIT_ENABLE, v);

			/* Configure snoop membase1 in PCI_DECODE */
			pci_read_config_dword(pdev,
					      TDFX_CFG_PCI_DECODE, &v);
			v &= ~TDFX_CFG_SNOOP_MEMBASE1;
			v |= (((master_lfb >> 22) & 0x3FF) <<
			      TDFX_CFG_SNOOP_MEMBASE1_SHIFT);
			pci_write_config_dword(pdev,
					       TDFX_CFG_PCI_DECODE, v);
		}

		/*
		 * Step 4: Configure CFG_SLI_LFB_CTRL
		 * Set render/compare/scan masks for LFB SLI.
		 */
		sli_render_mask = (num_chips - 1) << sli_lines_log2;
		sli_compare_mask = i << sli_lines_log2;
		sli_scan_mask = sli_lines - 1;

		v = (sli_render_mask <<
		     TDFX_CFG_SLI_LFB_RENDERMASK_SHIFT) |
		    (sli_compare_mask <<
		     TDFX_CFG_SLI_LFB_COMPAREMASK_SHIFT) |
		    (sli_scan_mask <<
		     TDFX_CFG_SLI_LFB_SCANMASK_SHIFT) |
		    (n_chips_log2 <<
		     TDFX_CFG_SLI_LFB_NUMCHIPS_LOG2_SHIFT) |
		    TDFX_CFG_SLI_LFB_CPU_WR_EN |
		    TDFX_CFG_SLI_LFB_DPTCH_WR_EN |
		    TDFX_CFG_SLI_RD_EN;
		pci_write_config_dword(pdev, TDFX_CFG_SLI_LFB_CTRL, v);

		/*
		 * Step 5: Configure SST_3D_SLICTRL via MMIO
		 */
		tdfx_write(chip, TDFX_3D_SLICTRL,
			   (sli_render_mask <<
			    TDFX_SLICTL_3D_RENDERMASK_SHIFT) |
			   (sli_compare_mask <<
			    TDFX_SLICTL_3D_COMPAREMASK_SHIFT) |
			   (sli_scan_mask <<
			    TDFX_SLICTL_3D_SCANMASK_SHIFT) |
			   (n_chips_log2 <<
			    TDFX_SLICTL_3D_NUMCHIPS_LOG2_SHIFT) |
			   TDFX_SLICTL_3D_EN);

		/*
		 * Step 6: Configure CFG_SLI_AA_MISC (vsync offset)
		 * All slave chips get a vsync offset to sync
		 * their scanout to the master.
		 */
		if (i > 0) {
			int vsync_offset_pixels = 7;
			int vsync_offset_chars = 5;
			int vsync_offset_hxtra = 0;

			pci_read_config_dword(pdev,
					      TDFX_CFG_SLI_AA_MISC, &v);
			v &= ~TDFX_CFG_VGA_VSYNC_OFFSET;
			v |= (vsync_offset_pixels <<
			      TDFX_CFG_VGA_VSYNC_OFFSET_PIXELS_SHIFT) |
			     (vsync_offset_chars <<
			      TDFX_CFG_VGA_VSYNC_OFFSET_CHARS_SHIFT) |
			     (vsync_offset_hxtra <<
			      TDFX_CFG_VGA_VSYNC_OFFSET_HXTRA_SHIFT);
			pci_write_config_dword(pdev,
					       TDFX_CFG_SLI_AA_MISC, v);
		}

		/*
		 * Step 7: Configure CFG_VIDEO_CTRL0/1/2
		 * Set up the digital compositing muxes.
		 *
		 * 2-chip: master reads slave via AA FIFO.
		 * 4-chip: master additionally sets AAFIFO_COMPARE_INV
		 *         to composite data from all 3 slaves.
		 * (Ported from DDX TDFXSetupSLI, lines 567-608)
		 */
		if (i == 0) {
			/* Master: route slave data through AA FIFO */
			u32 ctrl0 = TDFX_CFG_ENHANCED_VIDEO_EN |
				(TDFX_CFG_VIDEO_OTHERMUX_SEL_AAFIFO <<
				 TDFX_CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
				(TDFX_CFG_VIDEO_OTHERMUX_SEL_PIPE <<
				 TDFX_CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
				TDFX_CFG_DIVIDE_VIDEO_BY_1;

			if (num_chips == 4)
				ctrl0 |= TDFX_CFG_SLI_AAFIFO_COMPARE_INV;

			pci_write_config_dword(pdev,
				TDFX_CFG_VIDEO_CTRL0, ctrl0);

			pci_write_config_dword(pdev,
				TDFX_CFG_VIDEO_CTRL1,
				(((num_chips - 1) << sli_lines_log2) <<
				 TDFX_CFG_SLI_RENDERMASK_FETCH_SHIFT) |
				(0x0 <<
				 TDFX_CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
				(0x0 <<
				 TDFX_CFG_SLI_RENDERMASK_CRT_SHIFT) |
				(0x0 <<
				 TDFX_CFG_SLI_COMPAREMASK_CRT_SHIFT));

			pci_write_config_dword(pdev,
				TDFX_CFG_VIDEO_CTRL2,
				(((num_chips - 1) << sli_lines_log2) <<
				 TDFX_CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
				((0x0 << sli_lines_log2) <<
				 TDFX_CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
		} else {
			/* Slave: feed data to master via digital SLI bus */
			pci_write_config_dword(pdev,
				TDFX_CFG_VIDEO_CTRL0,
				TDFX_CFG_ENHANCED_VIDEO_EN |
				TDFX_CFG_ENHANCED_VIDEO_SLV |
				(TDFX_CFG_VIDEO_OTHERMUX_SEL_PIPE <<
				 TDFX_CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
				(TDFX_CFG_VIDEO_OTHERMUX_SEL_PIPE <<
				 TDFX_CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
				TDFX_CFG_DIVIDE_VIDEO_BY_1);

			pci_write_config_dword(pdev,
				TDFX_CFG_VIDEO_CTRL1,
				(((num_chips - 1) << sli_lines_log2) <<
				 TDFX_CFG_SLI_RENDERMASK_FETCH_SHIFT) |
				((i << sli_lines_log2) <<
				 TDFX_CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
				(0x0 <<
				 TDFX_CFG_SLI_RENDERMASK_CRT_SHIFT) |
				(0xFF <<
				 TDFX_CFG_SLI_COMPAREMASK_CRT_SHIFT));

			pci_write_config_dword(pdev,
				TDFX_CFG_VIDEO_CTRL2,
				(((num_chips - 1) << sli_lines_log2) <<
				 TDFX_CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
				((i << sli_lines_log2) <<
				 TDFX_CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));

			/*
			 * Step 8: Slave-only post-config
			 * Select video PLL from master and power down
			 * the slave DAC (it is not driving a display).
			 */
			pci_read_config_dword(pdev,
					      TDFX_CFG_VIDEO_CTRL0, &v);
			v |= TDFX_CFG_VIDPLL_SEL;
			pci_write_config_dword(pdev,
					       TDFX_CFG_VIDEO_CTRL0, v);

			v = tdfx_read(chip, TDFX_MISCINIT1);
			v |= TDFX_POWERDOWN_DAC;
			tdfx_write(chip, TDFX_MISCINIT1, v);
		}
	}

	tdfx_priv->sli_enabled = true;
	tdfx_priv->sli_lines_log2 = sli_lines_log2;

	mutex_unlock(&tdfx_priv->sli_mutex);

	dev_info(&tdfx_priv->pdev->dev,
		 "SLI enabled: %d-line interleave, %d chips\n",
		 sli_lines, tdfx_priv->num_chips);
	return 0;
}

/**
 * tdfx_sli_disable - Disable SLI and restore single-chip operation
 * @tdfx_priv: driver private data
 *
 * Ports TDFXDisableSLI() from the DDX driver. Clears all SLI
 * register programming and restores each chip to standalone mode.
 */
void tdfx_sli_disable(struct tdfx_private *tdfx_priv)
{
	int i;
	u32 v;

	if (!tdfx_priv->sli_enabled)
		return;

	mutex_lock(&tdfx_priv->sli_mutex);

	for (i = 0; i < tdfx_priv->num_chips; i++) {
		struct tdfx_chip *chip = &tdfx_priv->chips[i];
		struct pci_dev *pdev = chip->pdev;

		/* Clear snoop and swap bits in CFG_INIT_ENABLE */
		pci_read_config_dword(pdev, TDFX_CFG_INIT_ENABLE, &v);
		v &= ~(TDFX_CFG_SNOOP_MEMBASE0 |
		       TDFX_CFG_SNOOP_EN |
		       TDFX_CFG_SNOOP_MEMBASE0_EN |
		       TDFX_CFG_SNOOP_MEMBASE1_EN |
		       TDFX_CFG_SNOOP_SLAVE |
		       TDFX_CFG_SNOOP_FBIINIT_WR_EN |
		       TDFX_CFG_SWAP_ALGORITHM |
		       TDFX_CFG_SWAP_QUICK);
		pci_write_config_dword(pdev, TDFX_CFG_INIT_ENABLE, v);

		/* Clear SLI LFB control */
		pci_read_config_dword(pdev, TDFX_CFG_SLI_LFB_CTRL, &v);
		v &= ~(TDFX_CFG_SLI_LFB_CPU_WR_EN |
		       TDFX_CFG_SLI_LFB_DPTCH_WR_EN |
		       TDFX_CFG_SLI_RD_EN);
		pci_write_config_dword(pdev, TDFX_CFG_SLI_LFB_CTRL, v);

		/* Clear 3D SLI control via MMIO */
		tdfx_write(chip, TDFX_3D_SLICTRL, 0);
		tdfx_write(chip, TDFX_3D_AACTRL, 0);

		/* Clear AA LFB control */
		pci_read_config_dword(pdev, TDFX_CFG_AA_LFB_CTRL, &v);
		v &= ~(TDFX_CFG_AA_LFB_CPU_WR_EN |
		       TDFX_CFG_AA_LFB_DPTCH_WR_EN |
		       TDFX_CFG_AA_LFB_RD_EN);
		pci_write_config_dword(pdev, TDFX_CFG_AA_LFB_CTRL, v);

		/* Clear vsync offset */
		pci_read_config_dword(pdev, TDFX_CFG_SLI_AA_MISC, &v);
		v &= ~TDFX_CFG_VGA_VSYNC_OFFSET;
		pci_write_config_dword(pdev, TDFX_CFG_SLI_AA_MISC, v);

		/* Clear video compositing */
		pci_write_config_dword(pdev, TDFX_CFG_VIDEO_CTRL0, 0);
		pci_write_config_dword(pdev, TDFX_CFG_VIDEO_CTRL1, 0);
		pci_write_config_dword(pdev, TDFX_CFG_VIDEO_CTRL2, 0);

		/* Restore PCIINIT0: clear wait states, retry=0 */
		if (tdfx_priv->num_chips > 1) {
			v = tdfx_read(chip, TDFX_PCIINIT0);
			v &= ~(TDFX_PCI_DISABLE_IO |
			       TDFX_PCI_DISABLE_MEM |
			       TDFX_PCI_RETRY_INTERVAL);
			v |= TDFX_PCI_FORCE_FB_HIGH;
			tdfx_write(chip, TDFX_PCIINIT0, v);
		}
	}

	tdfx_priv->sli_enabled = false;

	mutex_unlock(&tdfx_priv->sli_mutex);

	dev_info(&tdfx_priv->pdev->dev, "SLI disabled\n");
}
