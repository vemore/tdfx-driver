/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * tdfx_regs.h -- VSA-100 register definitions for the tdfx DRM driver
 *
 * Ported from xf86-video-tdfx/src/tdfxdefs.h
 * Original authors: Daryll Strauss, 3dfx Interactive
 */

#ifndef __TDFX_REGS_H__
#define __TDFX_REGS_H__

/* ------------------------------------------------------------------ */
/* PCI Device IDs                                                     */
/* ------------------------------------------------------------------ */
/* 3dfx vendor ID (fallback if not in kernel headers) */
#ifndef PCI_VENDOR_ID_3DFX
#define PCI_VENDOR_ID_3DFX		0x121A
#endif

#define TDFX_PCI_ID_BANSHEE		0x0003
#define TDFX_PCI_ID_VELOCITY		0x0004
#define TDFX_PCI_ID_VOODOO3		0x0005
#define TDFX_PCI_ID_VOODOO4		0x0007
#define TDFX_PCI_ID_VOODOO5		0x0009
#define TDFX_PCI_ID_VOODOO5_OLD	0x000B

/* Napalm (VSA-100) detection range */
#define TDFX_IS_NAPALM(devid)	((devid) >= 0x0006 && (devid) <= 0x000F)

/* ------------------------------------------------------------------ */
/* Base MMIO registers (relative to chip BAR0)                        */
/* ------------------------------------------------------------------ */
#define TDFX_STATUS			0x000
#define TDFX_PCIINIT0			0x004
#define TDFX_SIPMONITOR			0x008
#define TDFX_LFBMEMORYCONFIG		0x00C
#define TDFX_MISCINIT0			0x010
#define TDFX_MISCINIT1			0x014
#define TDFX_DRAMINIT0			0x018
#define TDFX_DRAMINIT1			0x01C
#define TDFX_AGPINIT			0x020
#define TDFX_TMUGBEINIT			0x024
#define TDFX_VGAINIT0			0x028
#define TDFX_VGAINIT1			0x02C
#define TDFX_DRAMCOMMAND		0x030
#define TDFX_DRAMDATA			0x034
#define TDFX_PLLCTRL0			0x040
#define TDFX_PLLCTRL1			0x044
#define TDFX_PLLCTRL2			0x048
#define TDFX_DACMODE			0x04C
#define TDFX_DACADDR			0x050
#define TDFX_DACDATA			0x054
#define TDFX_VIDPROCCFG			0x05C
#define TDFX_VIDSCREENSIZE		0x098
#define TDFX_VIDDESKTOPSTARTADDR	0x0E4
#define TDFX_VIDDESKTOPOVERLAYSTRIDE	0x0E8

/* ------------------------------------------------------------------ */
/* 3D engine registers (relative to chip BAR0)                        */
/* ------------------------------------------------------------------ */
#define TDFX_3D_OFFSET			0x200000
#define TDFX_3D_STATUS			(TDFX_3D_OFFSET + 0x000)
#define TDFX_3D_LFBMODE			(TDFX_3D_OFFSET + 0x114)
#define TDFX_3D_COMMAND			(TDFX_3D_OFFSET + 0x120)
#define TDFX_3D_SWAPBUFFERCMD		(TDFX_3D_OFFSET + 0x128)
#define TDFX_3D_SLICTRL			(TDFX_3D_OFFSET + 0x20C)
#define TDFX_3D_AACTRL			(TDFX_3D_OFFSET + 0x210)
#define TDFX_3D_SWAPPENDING		(TDFX_3D_OFFSET + 0x24C)
#define TDFX_3D_LEFTOVERLAYBUF		(TDFX_3D_OFFSET + 0x250)
#define TDFX_3D_RIGHTOVERLAYBUF		(TDFX_3D_OFFSET + 0x254)
#define TDFX_3D_FBISWAPHISTORY		(TDFX_3D_OFFSET + 0x258)

/* ------------------------------------------------------------------ */
/* PCI config-space registers (Napalm / VSA-100)                      */
/* Accessed via pci_read_config_dword / pci_write_config_dword        */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_PCI_COMMAND		0x04
#define TDFX_CFG_MEM0BASE		0x10
#define TDFX_CFG_MEM1BASE		0x14
#define TDFX_CFG_INIT_ENABLE		0x40
#define TDFX_CFG_PCI_DECODE		0x48
#define TDFX_CFG_VIDEO_CTRL0		0x80
#define TDFX_CFG_VIDEO_CTRL1		0x84
#define TDFX_CFG_VIDEO_CTRL2		0x88
#define TDFX_CFG_SLI_LFB_CTRL		0x8C
#define TDFX_CFG_AA_ZBUFF_APERTURE	0x90
#define TDFX_CFG_AA_LFB_CTRL		0x94
#define TDFX_CFG_SLI_AA_MISC		0xAC

/* ------------------------------------------------------------------ */
/* Status register bits                                               */
/* ------------------------------------------------------------------ */
#define TDFX_STATUS_FBI_BUSY		BIT(7)
#define TDFX_STATUS_BUSY		BIT(9)
#define TDFX_STATUS_RETRACE		BIT(6)

/* ------------------------------------------------------------------ */
/* PCIINIT0 bits                                                      */
/* ------------------------------------------------------------------ */
#define TDFX_PCI_STALL_ENABLE		BIT(0)
#define TDFX_PCI_LOWTHRESH_SHIFT	2
#define TDFX_PCI_LOWTHRESH		(0xF << TDFX_PCI_LOWTHRESH_SHIFT)
#define TDFX_PCI_HARDCODE_BASE		BIT(7)
#define TDFX_PCI_READ_WS		BIT(8)
#define TDFX_PCI_WRITE_WS		BIT(9)
#define TDFX_PCI_DISABLE_IO		BIT(11)
#define TDFX_PCI_DISABLE_MEM		BIT(12)
#define TDFX_PCI_RETRY_INTERVAL_SHIFT	13
#define TDFX_PCI_RETRY_INTERVAL		(0x1F << TDFX_PCI_RETRY_INTERVAL_SHIFT)
#define TDFX_PCI_INTERRUPT_ENABLE	BIT(18)
#define TDFX_PCI_TIMEOUT_ENABLE		BIT(19)
#define TDFX_PCI_FORCE_FB_HIGH		BIT(26)

/* ------------------------------------------------------------------ */
/* TMUGBEINIT bits (AA clock delay)                                   */
/* ------------------------------------------------------------------ */
#define TDFX_AA_CLK_INVERT		BIT(20)
#define TDFX_AA_CLK_DELAY_SHIFT		21
#define TDFX_AA_CLK_DELAY		(0xF << TDFX_AA_CLK_DELAY_SHIFT)

/* ------------------------------------------------------------------ */
/* MISCINIT1 bits                                                     */
/* ------------------------------------------------------------------ */
#define TDFX_POWERDOWN_DAC		BIT(8)

/* ------------------------------------------------------------------ */
/* CFG_INIT_ENABLE bits                                               */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_UPDATE_MEMBASE_LSBS	BIT(10)
#define TDFX_CFG_SNOOP_EN		BIT(11)
#define TDFX_CFG_SNOOP_MEMBASE0_EN	BIT(12)
#define TDFX_CFG_SNOOP_MEMBASE1_EN	BIT(13)
#define TDFX_CFG_SNOOP_SLAVE		BIT(14)
#define TDFX_CFG_SNOOP_MEMBASE0_SHIFT	15
#define TDFX_CFG_SNOOP_MEMBASE0		(0x3FF << TDFX_CFG_SNOOP_MEMBASE0_SHIFT)
#define TDFX_CFG_SWAP_ALGORITHM		BIT(25)
#define TDFX_CFG_SWAP_MASTER		BIT(26)
#define TDFX_CFG_SWAP_QUICK		BIT(27)
#define TDFX_CFG_MULTI_FUNCTION_DEV	BIT(28)
#define TDFX_CFG_LFB_RD_CACHE_DISABLE	BIT(29)
#define TDFX_CFG_SNOOP_FBIINIT_WR_EN	BIT(30)

/* CFG_PCI_DECODE snoop fields */
#define TDFX_CFG_SNOOP_MEMBASE0_DECODE_SHIFT	10
#define TDFX_CFG_SNOOP_MEMBASE0_DECODE	(0xF << TDFX_CFG_SNOOP_MEMBASE0_DECODE_SHIFT)
#define TDFX_CFG_SNOOP_MEMBASE1_DECODE_SHIFT	14
#define TDFX_CFG_SNOOP_MEMBASE1_DECODE	(0xF << TDFX_CFG_SNOOP_MEMBASE1_DECODE_SHIFT)
#define TDFX_CFG_SNOOP_MEMBASE1_SHIFT	18
#define TDFX_CFG_SNOOP_MEMBASE1		(0x3FF << TDFX_CFG_SNOOP_MEMBASE1_SHIFT)

/* ------------------------------------------------------------------ */
/* Swap buffer algorithm                                              */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_SWAP_ALGORITHM_VSYNC	0x00
#define TDFX_CFG_SWAP_ALGORITHM_SYNCIN	0x01
#define TDFX_CFG_SWAPBUFFER_ALGORITHM_SHIFT	25

/* ------------------------------------------------------------------ */
/* CFG_VIDEO_CTRL0 bits                                               */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_ENHANCED_VIDEO_EN	BIT(0)
#define TDFX_CFG_ENHANCED_VIDEO_SLV	BIT(1)
#define TDFX_CFG_VIDEO_TV_OUTPUT_EN	BIT(2)
#define TDFX_CFG_VIDEO_LOCALMUX_SEL	BIT(3)
#define TDFX_CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY	BIT(3)
#define TDFX_CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT	4
#define TDFX_CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT	6
#define TDFX_CFG_VIDEO_OTHERMUX_SEL_TRUE \
	(0x3 << TDFX_CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT)
#define TDFX_CFG_VIDEO_OTHERMUX_SEL_FALSE \
	(0x3 << TDFX_CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT)
#define TDFX_CFG_VIDEO_OTHERMUX_SEL_PIPE			0
#define TDFX_CFG_VIDEO_OTHERMUX_SEL_PIPE_PLUS_AAFIFO		1
#define TDFX_CFG_VIDEO_OTHERMUX_SEL_AAFIFO			2
#define TDFX_CFG_SLI_FETCH_COMPARE_INV	BIT(8)
#define TDFX_CFG_SLI_CRT_COMPARE_INV	BIT(9)
#define TDFX_CFG_SLI_AAFIFO_COMPARE_INV	BIT(10)
#define TDFX_CFG_VIDPLL_SEL		BIT(11)
#define TDFX_CFG_DIVIDE_VIDEO_SHIFT	12
#define TDFX_CFG_DIVIDE_VIDEO		(0x7 << TDFX_CFG_DIVIDE_VIDEO_SHIFT)
#define TDFX_CFG_DIVIDE_VIDEO_BY_1	(0x0 << TDFX_CFG_DIVIDE_VIDEO_SHIFT)
#define TDFX_CFG_DIVIDE_VIDEO_BY_2	(0x1 << TDFX_CFG_DIVIDE_VIDEO_SHIFT)
#define TDFX_CFG_DIVIDE_VIDEO_BY_4	(0x2 << TDFX_CFG_DIVIDE_VIDEO_SHIFT)
#define TDFX_CFG_DIVIDE_VIDEO_BY_8	(0x3 << TDFX_CFG_DIVIDE_VIDEO_SHIFT)
#define TDFX_CFG_DIVIDE_VIDEO_BY_16	(0x4 << TDFX_CFG_DIVIDE_VIDEO_SHIFT)
#define TDFX_CFG_DIVIDE_VIDEO_BY_32	(0x5 << TDFX_CFG_DIVIDE_VIDEO_SHIFT)
#define TDFX_CFG_ALWAYS_DRIVE_AA_BUS	BIT(15)
#define TDFX_CFG_VSYNC_IN_DEL_SHIFT	16
#define TDFX_CFG_VSYNC_IN_DEL		(0xF << TDFX_CFG_VSYNC_IN_DEL_SHIFT)
#define TDFX_CFG_DAC_VSYNC_TRISTATE	BIT(24)
#define TDFX_CFG_DAC_HSYNC_TRISTATE	BIT(25)

/* ------------------------------------------------------------------ */
/* CFG_VIDEO_CTRL1 bits                                               */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_SLI_RENDERMASK_FETCH_SHIFT	0
#define TDFX_CFG_SLI_RENDERMASK_FETCH \
	(0xFF << TDFX_CFG_SLI_RENDERMASK_FETCH_SHIFT)
#define TDFX_CFG_SLI_COMPAREMASK_FETCH_SHIFT	8
#define TDFX_CFG_SLI_COMPAREMASK_FETCH \
	(0xFF << TDFX_CFG_SLI_COMPAREMASK_FETCH_SHIFT)
#define TDFX_CFG_SLI_RENDERMASK_CRT_SHIFT	16
#define TDFX_CFG_SLI_RENDERMASK_CRT \
	(0xFF << TDFX_CFG_SLI_RENDERMASK_CRT_SHIFT)
#define TDFX_CFG_SLI_COMPAREMASK_CRT_SHIFT	24
#define TDFX_CFG_SLI_COMPAREMASK_CRT \
	(0xFF << TDFX_CFG_SLI_COMPAREMASK_CRT_SHIFT)

/* ------------------------------------------------------------------ */
/* CFG_VIDEO_CTRL2 bits                                               */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_SLI_RENDERMASK_AAFIFO_SHIFT	0
#define TDFX_CFG_SLI_RENDERMASK_AAFIFO \
	(0xFF << TDFX_CFG_SLI_RENDERMASK_AAFIFO_SHIFT)
#define TDFX_CFG_SLI_COMPAREMASK_AAFIFO_SHIFT	8
#define TDFX_CFG_SLI_COMPAREMASK_AAFIFO \
	(0xFF << TDFX_CFG_SLI_COMPAREMASK_AAFIFO_SHIFT)

/* ------------------------------------------------------------------ */
/* CFG_SLI_LFB_CTRL bits                                              */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_SLI_LFB_RENDERMASK_SHIFT	0
#define TDFX_CFG_SLI_LFB_RENDERMASK \
	(0xFF << TDFX_CFG_SLI_LFB_RENDERMASK_SHIFT)
#define TDFX_CFG_SLI_LFB_COMPAREMASK_SHIFT	8
#define TDFX_CFG_SLI_LFB_COMPAREMASK \
	(0xFF << TDFX_CFG_SLI_LFB_COMPAREMASK_SHIFT)
#define TDFX_CFG_SLI_LFB_SCANMASK_SHIFT	16
#define TDFX_CFG_SLI_LFB_SCANMASK \
	(0xFF << TDFX_CFG_SLI_LFB_SCANMASK_SHIFT)
#define TDFX_CFG_SLI_LFB_NUMCHIPS_LOG2_SHIFT	24
#define TDFX_CFG_SLI_LFB_NUMCHIPS_LOG2 \
	(0x3 << TDFX_CFG_SLI_LFB_NUMCHIPS_LOG2_SHIFT)
#define TDFX_CFG_SLI_LFB_CPU_WR_EN	BIT(26)
#define TDFX_CFG_SLI_LFB_DPTCH_WR_EN	BIT(27)
#define TDFX_CFG_SLI_RD_EN		BIT(28)

/* ------------------------------------------------------------------ */
/* CFG_AA_ZBUFF_APERTURE bits                                         */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_AA_DEPTH_BUFFER_BEG_SHIFT	0
#define TDFX_CFG_AA_DEPTH_BUFFER_BEG \
	(0x7FFF << TDFX_CFG_AA_DEPTH_BUFFER_BEG_SHIFT)
#define TDFX_CFG_AA_DEPTH_BUFFER_END_SHIFT	16
#define TDFX_CFG_AA_DEPTH_BUFFER_END \
	(0xFFFF << TDFX_CFG_AA_DEPTH_BUFFER_END_SHIFT)

/* ------------------------------------------------------------------ */
/* CFG_AA_LFB_CTRL bits                                               */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_AA_BASEADDR_SHIFT	0
#define TDFX_CFG_AA_BASEADDR		(0x3FFFFFF << TDFX_CFG_AA_BASEADDR_SHIFT)
#define TDFX_CFG_AA_LFB_CPU_WR_EN	BIT(26)
#define TDFX_CFG_AA_LFB_DPTCH_WR_EN	BIT(27)
#define TDFX_CFG_AA_LFB_RD_EN		BIT(28)
#define TDFX_CFG_AA_LFB_RD_FORMAT_SHIFT	29
#define TDFX_CFG_AA_LFB_RD_FORMAT \
	(0x3 << TDFX_CFG_AA_LFB_RD_FORMAT_SHIFT)
#define TDFX_CFG_AA_LFB_RD_FORMAT_16BPP \
	(0x0 << TDFX_CFG_AA_LFB_RD_FORMAT_SHIFT)
#define TDFX_CFG_AA_LFB_RD_FORMAT_15BPP \
	(0x1 << TDFX_CFG_AA_LFB_RD_FORMAT_SHIFT)
#define TDFX_CFG_AA_LFB_RD_FORMAT_32BPP \
	(0x2 << TDFX_CFG_AA_LFB_RD_FORMAT_SHIFT)
#define TDFX_CFG_AA_LFB_RD_DIVIDE_BY_4	BIT(31)

/* ------------------------------------------------------------------ */
/* CFG_SLI_AA_MISC bits                                               */
/* ------------------------------------------------------------------ */
#define TDFX_CFG_VGA_VSYNC_OFFSET_SHIFT		0
#define TDFX_CFG_VGA_VSYNC_OFFSET \
	(0x1FF << TDFX_CFG_VGA_VSYNC_OFFSET_SHIFT)
#define TDFX_CFG_VGA_VSYNC_OFFSET_PIXELS_SHIFT	0
#define TDFX_CFG_VGA_VSYNC_OFFSET_CHARS_SHIFT	3
#define TDFX_CFG_VGA_VSYNC_OFFSET_HXTRA_SHIFT	6
#define TDFX_CFG_HOTPLUG_SHIFT		9
#define TDFX_CFG_HOTPLUG_TRISTATE	(0x0 << TDFX_CFG_HOTPLUG_SHIFT)
#define TDFX_CFG_HOTPLUG_DRIVE0		(0x2 << TDFX_CFG_HOTPLUG_SHIFT)
#define TDFX_CFG_HOTPLUG_DRIVE1		(0x3 << TDFX_CFG_HOTPLUG_SHIFT)
#define TDFX_CFG_AA_LFB_RD_SLV_WAIT	BIT(12)

/* ------------------------------------------------------------------ */
/* SST_3D_SLICTRL (MMIO) bits                                        */
/* ------------------------------------------------------------------ */
#define TDFX_SLICTL_3D_RENDERMASK_SHIFT		0
#define TDFX_SLICTL_3D_RENDERMASK \
	(0xFF << TDFX_SLICTL_3D_RENDERMASK_SHIFT)
#define TDFX_SLICTL_3D_COMPAREMASK_SHIFT	8
#define TDFX_SLICTL_3D_COMPAREMASK \
	(0xFF << TDFX_SLICTL_3D_COMPAREMASK_SHIFT)
#define TDFX_SLICTL_3D_SCANMASK_SHIFT		16
#define TDFX_SLICTL_3D_SCANMASK \
	(0xFF << TDFX_SLICTL_3D_SCANMASK_SHIFT)
#define TDFX_SLICTL_3D_NUMCHIPS_LOG2_SHIFT	24
#define TDFX_SLICTL_3D_NUMCHIPS_LOG2 \
	(0x3 << TDFX_SLICTL_3D_NUMCHIPS_LOG2_SHIFT)
#define TDFX_SLICTL_3D_EN			BIT(26)

/* ------------------------------------------------------------------ */
/* VIDPROCCFG bits                                                    */
/* ------------------------------------------------------------------ */
#define TDFX_VIDEO_PROCESSOR_EN		BIT(0)
#define TDFX_DESKTOP_EN			BIT(7)
#define TDFX_DESKTOP_PIXEL_FORMAT_SHIFT	18
#define TDFX_DESKTOP_CLUT_BYPASS	BIT(10)
#define TDFX_CURSOR_EN			BIT(27)

#endif /* __TDFX_REGS_H__ */
