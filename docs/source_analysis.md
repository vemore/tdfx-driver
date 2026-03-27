# tdfx DRM Driver Source Analysis

Extracted from Linux kernel v5.15 (`drivers/gpu/drm/tdfx/`).

## Overview

The tdfx DRM driver is one of the simplest DRM drivers in the Linux kernel. It is a
**legacy DRM driver** that provides only the basic DRM infrastructure (open, close,
ioctl, mmap) with no hardware-specific command submission, no modesetting, and no
custom ioctls. All 3D rendering is handled in userspace via the Glide library or Mesa,
which access the hardware through direct MMIO mapping provided by the DRM mmap interface.

Total source: ~90 lines in tdfx_drv.c, ~47 lines in tdfx_drv.h.

---

## File: tdfx_drv.h

### Macros Defined

| Macro              | Value                     | Purpose                          |
|--------------------|---------------------------|----------------------------------|
| `DRIVER_AUTHOR`    | "VA Linux Systems Inc."   | Module author string             |
| `DRIVER_NAME`      | "tdfx"                    | Module/driver name               |
| `DRIVER_DESC`      | "3dfx Banshee/Voodoo3+"   | Human-readable description       |
| `DRIVER_DATE`      | "20010216"                | Driver date (Feb 16, 2001)       |
| `DRIVER_MAJOR`     | 1                         | Major version                    |
| `DRIVER_MINOR`     | 0                         | Minor version                    |
| `DRIVER_PATCHLEVEL`| 0                         | Patch level                      |

No data structures, no function declarations. The header is purely metadata.

---

## File: tdfx_drv.c

### Includes

| Header              | Purpose                                           |
|---------------------|---------------------------------------------------|
| `linux/module.h`    | Module macros (MODULE_*, module_init/exit)         |
| `linux/pci.h`      | PCI device infrastructure                         |
| `drm/drm_drv.h`    | Core DRM driver structures (`struct drm_driver`)  |
| `drm/drm_file.h`   | File operations (`drm_open`, `drm_release`)       |
| `drm/drm_ioctl.h`  | `drm_ioctl`, `drm_compat_ioctl`                   |
| `drm/drm_legacy.h` | Legacy DRM APIs (`drm_legacy_pci_init/exit`, `drm_legacy_mmap`) |
| `drm/drm_pciids.h` | PCI device ID macros (`tdfx_PCI_IDS`)             |

### Data Structures

#### `pciidlist` (static struct pci_device_id[])
- Line 44-46
- Populated via the `tdfx_PCI_IDS` macro from `drm_pciids.h`
- Contains 6 device entries (vendor 0x121a):
  - 0x0003: Voodoo Banshee
  - 0x0004: Voodoo3 2000
  - 0x0005: Voodoo3 3000/3500
  - 0x0007: Voodoo4 4500 (single VSA-100)
  - 0x0009: Voodoo5 5500 (dual VSA-100)
  - 0x000b: Voodoo5 6000 (quad VSA-100, prototype)

#### `tdfx_driver_fops` (static const struct file_operations)
- Line 48-57
- Maps standard file operations to DRM generic handlers:
  - `.owner`          = THIS_MODULE
  - `.open`           = `drm_open`
  - `.release`        = `drm_release`
  - `.unlocked_ioctl` = `drm_ioctl`
  - `.mmap`           = `drm_legacy_mmap`
  - `.poll`           = `drm_poll`
  - `.compat_ioctl`   = `drm_compat_ioctl`
  - `.llseek`         = `noop_llseek`
- **Note**: Uses `drm_legacy_mmap`, not the modern `drm_gem_mmap`.

#### `driver` (static const struct drm_driver)
- Line 59-68
- `.driver_features` = `DRIVER_LEGACY` -- marks this as a legacy (non-GEM, non-KMS) driver
- `.fops`            = &tdfx_driver_fops
- `.name`/`.desc`/`.date`/`.major`/`.minor`/`.patchlevel` from tdfx_drv.h macros
- **No** `.load`, `.unload`, `.postclose`, `.preclose` callbacks
- **No** `.ioctls` table -- zero custom ioctls
- **No** `.dma_ioctl` -- no DMA support
- **No** `.irq_handler` -- no interrupt handling

#### `tdfx_pci_driver` (static struct pci_driver)
- Line 70-73
- `.name`     = DRIVER_NAME
- `.id_table` = pciidlist
- **No** `.probe` or `.remove` callbacks -- uses legacy DRM PCI init path

### Functions

#### `tdfx_init(void)` -- module init
- Line 75-78
- Signature: `static int __init tdfx_init(void)`
- Returns: int (0 on success, negative errno on failure)
- Calls: `drm_legacy_pci_init(&driver, &tdfx_pci_driver)`
- This registers the PCI driver and binds matching devices via the legacy DRM path.

#### `tdfx_exit(void)` -- module exit
- Line 80-83
- Signature: `static void __exit tdfx_exit(void)`
- Returns: void
- Calls: `drm_legacy_pci_exit(&driver, &tdfx_pci_driver)`
- Unregisters the PCI driver and unbinds devices.

### Module Declarations (Lines 85-90)
- `module_init(tdfx_init)`
- `module_exit(tdfx_exit)`
- `MODULE_AUTHOR(DRIVER_AUTHOR)`
- `MODULE_DESCRIPTION(DRIVER_DESC)`
- `MODULE_LICENSE("GPL and additional rights")`

---

## MMIO Register Access Patterns

**None.** The current driver performs zero direct hardware register access. There are
no `readl()`, `writel()`, `ioread32()`, `iowrite32()`, or `ioremap()` calls anywhere
in the driver. All hardware interaction is done by userspace (Glide/Mesa) through the
mmap'd MMIO region provided by the DRM legacy mmap interface.

---

## Initialization Flow

```
module_init(tdfx_init)
  -> drm_legacy_pci_init(&driver, &tdfx_pci_driver)
       -> pci_register_driver()
            -> for each matching PCI device:
                 -> drm_get_pci_dev()  [internal legacy DRM]
                      -> drm_dev_alloc()
                      -> pci_enable_device()
                      -> drm_dev_register()
                      -> driver->load() [NULL for tdfx -- nothing to do]
```

The flow is entirely generic. The driver provides no probe, load, or
hardware-initialization logic of its own.

---

## Kernel Version Compatibility Concerns

### Critical: drm_legacy_* API Removal

The `drm_legacy_*` APIs have been progressively deprecated and are being removed
from the kernel:

1. **`drm_legacy_pci_init()` / `drm_legacy_pci_exit()`**: These are the entry points
   for legacy PCI DRM drivers. They were removed in kernel v6.2 (commit series by
   Thomas Zimmermann that dropped all legacy DRM drivers including tdfx).

2. **`drm_legacy_mmap()`**: Legacy mmap implementation for non-GEM drivers. Also
   removed alongside the legacy driver infrastructure.

3. **`DRIVER_LEGACY` flag**: The flag itself and all code paths gated by it are
   being eliminated.

4. **`drm_pciids.h`**: This header with its PCI ID macros was removed as part of
   the legacy driver cleanup.

### Implication for This Project

Since the target machine runs kernel 5.15 (per `uname -r`), these legacy APIs are
still available. However, if the target kernel is upgraded beyond v6.1, the driver
will need to be ported to the modern DRM infrastructure:
- Replace `drm_legacy_pci_init/exit` with standard `pci_register_driver` + proper
  `.probe`/`.remove` callbacks
- Replace `drm_legacy_mmap` with a GEM-based or custom mmap implementation
- Remove `DRIVER_LEGACY` flag

For the dual VSA-100 project on kernel 5.15, the legacy API is fully functional.

---

## What the Driver Does NOT Do (Relevant to Dual VSA-100)

The driver currently:
- Does NOT detect which chip variant is present (Banshee vs Voodoo3 vs VSA-100)
- Does NOT map or access hardware registers
- Does NOT know about SLI configuration
- Does NOT manage framebuffer memory
- Does NOT handle interrupts
- Does NOT implement DMA transfers
- Does NOT have any command submission mechanism
- Does NOT synchronize buffer swaps

All of these capabilities must be **added** for dual VSA-100 support.
