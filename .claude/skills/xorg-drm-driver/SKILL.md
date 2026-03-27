---
name: xorg-drm-driver
description: Expert knowledge for Linux graphics driver stack - DRM, Xorg DDX, Mesa/OpenGL, DRI integration. Triggers on "DRM driver", "Xorg", "Mesa", "DRI", "KMS", "framebuffer", "graphics driver", "DDX", "EXA", "XAA".
---

# Linux Graphics Driver Stack for tdfx

Expert knowledge for DRM, Xorg, Mesa, and DRI integration relevant to the tdfx driver.

## Architecture Overview

```
┌─────────────────────────────────────────────┐
│           Application (OpenGL/Glide)        │
├─────────────────────────────────────────────┤
│  Mesa (OpenGL)  │  Glide (native 3DFX API)  │
├─────────────────────────────────────────────┤
│       DRI (Direct Rendering Infrastructure) │
├─────────────────────────────────────────────┤
│   Xorg DDX Driver (xf86-video-tdfx)        │
├─────────────────────────────────────────────┤
│         DRM Kernel Module (tdfx.ko)         │
├─────────────────────────────────────────────┤
│          Hardware (VSA-100 chips)            │
└─────────────────────────────────────────────┘
```

## DRM (Direct Rendering Manager)

### DRM Core Concepts
- **DRM device**: `/dev/dri/card0` — the userspace interface
- **GEM (Graphics Execution Manager)**: buffer object management
- **KMS (Kernel Mode Setting)**: display mode configuration
- **IOCTL interface**: userspace-to-kernel communication for 3D

### tdfx DRM Driver Structure

The tdfx DRM driver is a "legacy" DRM driver (not GEM/KMS-based). Key components:

```c
#include <drm/drm_drv.h>
#include <drm/drm_pci.h>
#include <drm/drm_ioctl.h>

/* tdfx DRM driver operations */
static const struct file_operations tdfx_fops = {
	.owner		= THIS_MODULE,
	.open		= drm_open,
	.release	= drm_release,
	.unlocked_ioctl	= drm_ioctl,
	.mmap		= drm_legacy_mmap,
	.poll		= drm_poll,
	.read		= drm_read,
};

static struct drm_driver tdfx_driver = {
	.driver_features = DRIVER_LEGACY,
	.load		= tdfx_driver_load,
	.unload		= tdfx_driver_unload,
	.fops		= &tdfx_fops,
	.name		= DRIVER_NAME,
	.desc		= DRIVER_DESC,
	.date		= DRIVER_DATE,
	.major		= DRIVER_MAJOR,
	.minor		= DRIVER_MINOR,
	.patchlevel	= DRIVER_PATCHLEVEL,
};
```

### DRM Driver Registration

```c
static struct pci_device_id tdfx_pci_ids[] = {
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, PCI_DEVICE_ID_3DFX_VOODOO5) },
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, PCI_DEVICE_ID_3DFX_VOODOO4) },
	{ PCI_DEVICE(PCI_VENDOR_ID_3DFX, PCI_DEVICE_ID_3DFX_VOODOO3) },
	{ 0, }
};
MODULE_DEVICE_TABLE(pci, tdfx_pci_ids);

static int tdfx_pci_probe(struct pci_dev *pdev,
			   const struct pci_device_id *id)
{
	return drm_legacy_pci_init(&tdfx_driver, pdev, id);
}

static struct pci_driver tdfx_pci_driver = {
	.name		= DRIVER_NAME,
	.id_table	= tdfx_pci_ids,
	.probe		= tdfx_pci_probe,
	.remove		= drm_pci_remove,
};

module_pci_driver(tdfx_pci_driver);
```

### Driver Load — Resource Mapping

```c
static int tdfx_driver_load(struct drm_device *dev, unsigned long flags)
{
	struct tdfx_private *dev_priv;
	int ret;

	dev_priv = devm_kzalloc(dev->dev, sizeof(*dev_priv), GFP_KERNEL);
	if (!dev_priv)
		return -ENOMEM;

	dev->dev_private = dev_priv;

	/* Map MMIO registers */
	dev_priv->mmio = devm_ioremap(dev->dev,
		pci_resource_start(dev->pdev, 0),
		pci_resource_len(dev->pdev, 0));
	if (!dev_priv->mmio)
		return -ENOMEM;

	/* Map framebuffer memory */
	dev_priv->fb = devm_ioremap(dev->dev,
		pci_resource_start(dev->pdev, 1),
		pci_resource_len(dev->pdev, 1));
	if (!dev_priv->fb)
		return -ENOMEM;

	return 0;
}
```

## Xorg DDX Driver (xf86-video-tdfx)

### Key Responsibilities
- 2D acceleration (XAA or EXA)
- Cursor management
- Mode setting (resolution, refresh rate)
- DRI initialization for 3D
- Memory manager for on-card framebuffer

### Acceleration Architecture

The tdfx Xorg driver uses **XAA (XFree86 Acceleration Architecture)**:
- Solid fills, screen-to-screen copies
- Pattern fills, color expansion
- Offscreen pixmap management

For Voodoo 5 dual-chip: 2D operations run on the master chip only. SLI is for 3D rendering.

## DRI (Direct Rendering Infrastructure)

### DRI1 (used by tdfx)

The tdfx driver uses DRI1 (the original protocol):

```
┌──────────────┐     ┌──────────────┐
│  X Client    │     │  3D Client   │
│  (2D ops)    │     │  (Mesa/DRI)  │
└──────┬───────┘     └──────┬───────┘
       │                    │
       ▼                    ▼
┌──────────────┐     ┌──────────────┐
│  Xorg DDX    │     │  Mesa DRI    │
│  Driver      │     │  Driver      │
└──────┬───────┘     └──────┬───────┘
       │                    │
       └────────┬───────────┘
                ▼
       ┌────────────────┐
       │  DRM Kernel    │
       │  Module        │
       └────────┬───────┘
                ▼
       ┌────────────────┐
       │  Hardware      │
       └────────────────┘
```

### DRI1 Lock Mechanism

DRI1 uses a hardware lock to serialize access between X server and direct rendering clients:

```c
/* The DRI lock ensures mutual exclusion between
 * the X server (2D) and 3D clients */
#define TDFX_DRI_LOCK(dev_priv) \
	do { \
		mutex_lock(&dev_priv->dri_lock); \
	} while (0)

#define TDFX_DRI_UNLOCK(dev_priv) \
	do { \
		mutex_unlock(&dev_priv->dri_lock); \
	} while (0)
```

## Mesa/OpenGL Integration

### Mesa tdfx DRI Driver

Mesa has a classic (non-Gallium) DRI driver for tdfx:
- Source path: `mesa/src/mesa/drivers/dri/tdfx/`
- Uses Glide internally for hardware access
- Supports OpenGL 1.3 (limited by hardware)

### Supported OpenGL Features (VSA-100 limits)

| Feature             | Supported | Notes                      |
|---------------------|-----------|----------------------------|
| Texture mapping     | Yes       | Up to 2048x2048            |
| Multitexture (TMU)  | Yes       | 2 TMUs per VSA-100         |
| Alpha blending      | Yes       | All standard modes         |
| Depth buffer        | Yes       | 16-bit or 24-bit           |
| Stencil buffer      | Yes       | 8-bit (with 24-bit depth)  |
| Fog                 | Yes       | Table and vertex fog       |
| T&L                 | **No**    | Software fallback in Mesa  |
| Vertex shaders      | **No**    | Not available              |
| Fragment shaders    | **No**    | Not available              |
| FSAA                | Yes       | Via SLI AA mode            |

## Multi-GPU Considerations for DRM

### Transparent Dual-Chip in Single DRM Device

The dual VSA-100 should NOT appear as two separate DRM devices. Instead:

1. **Single `/dev/dri/card0`** — applications see one GPU
2. **Internal dispatch** — the kernel driver splits work between chips
3. **Unified command stream** — DRM IOCTLs are handled by the driver which fans out to both chips
4. **Single framebuffer** — the composed output is presented as one framebuffer to Xorg

```c
/*
 * IOCTL handler for 3D command submission.
 * In SLI mode, the driver internally dispatches to both chips.
 * The application is unaware of the dual-chip configuration.
 */
static int tdfx_submit_ioctl(struct drm_device *dev, void *data,
			     struct drm_file *file_priv)
{
	struct tdfx_private *dev_priv = dev->dev_private;
	struct drm_tdfx_submit *submit = data;

	if (dev_priv->sli_enabled)
		return tdfx_sli_submit(dev_priv, submit);
	else
		return tdfx_single_submit(dev_priv, submit);
}
```

## Building as External Module

### Out-of-tree Makefile

```makefile
# Makefile for out-of-tree tdfx DRM module
KDIR ?= /lib/modules/$(shell uname -r)/build

obj-m := tdfx.o
tdfx-y := tdfx_drv.o tdfx_sli.o

ccflags-y := -I$(src)/include

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install:
	$(MAKE) -C $(KDIR) M=$(PWD) modules_install

.PHONY: all clean install
```

### Module Parameters

```c
static bool enable_sli = true;
module_param(enable_sli, bool, 0644);
MODULE_PARM_DESC(enable_sli,
	"Enable SLI for dual VSA-100 (default: true)");

static int sli_mode = 0;
module_param(sli_mode, int, 0644);
MODULE_PARM_DESC(sli_mode,
	"SLI mode: 0=scanline interleave, 1=AA (default: 0)");
```

## Key Files in the Kernel Tree

| File                          | Purpose                       |
|-------------------------------|-------------------------------|
| `drivers/gpu/drm/tdfx/tdfx_drv.c` | Main DRM driver               |
| `drivers/gpu/drm/tdfx/tdfx_drv.h` | Driver private structures     |
| `include/uapi/drm/tdfx_drm.h`     | Userspace IOCTL definitions   |

## Compatibility Notes

- The tdfx DRM driver uses the **legacy DRM path** (`DRIVER_LEGACY`)
- Modern kernels (5.x+) still support legacy DRM but it is deprecated
- The driver does NOT use GEM, KMS, or atomic modesetting
- The Xorg DDX driver handles modesetting via the legacy X11 path
- DRI1 is required; DRI2/DRI3 are not supported by this hardware
