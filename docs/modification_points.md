# Modification Points for Dual VSA-100 Support

This document identifies where the tdfx driver must be extended to support
dual VSA-100 chips on the Voodoo 5 5500.

---

## 1. New Data Structures Needed

### 1a. Per-device private data structure

The driver currently has NO private data structure. A `struct tdfx_private` must
be created in `tdfx_drv.h` to hold:

```c
struct tdfx_private {
    /* Hardware identification */
    u16 device_id;              /* PCI device ID */
    int chip_type;              /* enum: BANSHEE, VOODOO3, VSA100 */
    int num_chips;              /* 1 for single, 2 for V5 5500, 4 for V5 6000 */

    /* MMIO register mapping */
    void __iomem *mmio_base;    /* Primary chip MMIO base (BAR0) */
    resource_size_t mmio_size;  /* MMIO region size */

    /* Framebuffer mapping */
    void __iomem *fb_base;      /* Framebuffer base (BAR1) */
    resource_size_t fb_size;    /* Framebuffer region size */

    /* SLI state */
    bool sli_enabled;           /* Whether SLI is currently active */
    u32 sli_mode;               /* SLI mode (scanline interleave, etc.) */

    /* Chip detection results */
    u32 chip_rev;               /* Silicon revision */
    u32 mem_per_chip;           /* Memory per VSA-100 chip in bytes */
    u32 total_mem;              /* Total video memory */
};
```

### 1b. Chip type enumeration

```c
enum tdfx_chip_type {
    TDFX_CHIP_BANSHEE = 0,
    TDFX_CHIP_VOODOO3,
    TDFX_CHIP_VSA100,
};
```

---

## 2. Modifications to Existing Structures

### 2a. `struct drm_driver driver` (tdfx_drv.c, line 59)

Add callbacks:
- `.load`       = `tdfx_driver_load`   -- hardware init, chip detection, SLI setup
- `.unload`     = `tdfx_driver_unload` -- SLI teardown, unmap MMIO
- `.postclose`  = `tdfx_driver_postclose` -- per-file cleanup if needed
- `.driver_features` -- keep `DRIVER_LEGACY`, possibly add custom feature flags

### 2b. `struct pci_driver tdfx_pci_driver` (tdfx_drv.c, line 70)

Consider adding:
- `.probe`   -- if migrating away from `drm_legacy_pci_init`
- `.remove`  -- cleanup on device removal
- `.suspend` / `.resume` -- for SLI state save/restore across power events

### 2c. `pciidlist[]` (tdfx_drv.c, line 44)

The PCI ID table already includes 0x0009 (Voodoo5 5500) and 0x000b (Voodoo5 6000),
so no changes needed to the ID table itself. However, the `driver_data` field
(currently 0 for all entries) could be set to encode chip type:

```c
{0x121a, 0x0003, PCI_ANY_ID, PCI_ANY_ID, 0, 0, TDFX_CHIP_BANSHEE},
{0x121a, 0x0004, PCI_ANY_ID, PCI_ANY_ID, 0, 0, TDFX_CHIP_VOODOO3},
{0x121a, 0x0005, PCI_ANY_ID, PCI_ANY_ID, 0, 0, TDFX_CHIP_VOODOO3},
{0x121a, 0x0007, PCI_ANY_ID, PCI_ANY_ID, 0, 0, TDFX_CHIP_VSA100},
{0x121a, 0x0009, PCI_ANY_ID, PCI_ANY_ID, 0, 0, TDFX_CHIP_VSA100},
{0x121a, 0x000b, PCI_ANY_ID, PCI_ANY_ID, 0, 0, TDFX_CHIP_VSA100},
```

**Note:** Cannot use the `tdfx_PCI_IDS` macro from `drm_pciids.h` if we want
per-device driver_data. The IDs must be spelled out explicitly.

---

## 3. New Functions to Implement

### 3a. Chip Detection (`tdfx_detect_chips`)

**Where**: New file or in `tdfx_drv.c` after the existing structures.

**Purpose**: Read PCI config and MMIO registers to determine:
- Chip variant and revision
- Number of VSA-100 chips present
- Memory configuration per chip
- SLI capability

**Key registers to read** (at MMIO base, BAR0):
- `0x000000` (status register) -- chip identification
- `0x000004` (intrCtrl) -- interrupt control
- `0x00000C` (fbiInit0) -- FBI initialization, contains chip config bits
- `0x000210` (fbiInit5) -- on VSA-100, contains SLI/AA configuration
- `0x000214` (fbiInit6) -- additional VSA-100 configuration
- `0x00020C` (fbiInit3) -- memory sizing information

### 3b. SLI Enable/Disable (`tdfx_sli_enable`, `tdfx_sli_disable`)

**Where**: New source file `tdfx_sli.c` (recommended) or in `tdfx_drv.c`.

**Purpose**: Program the SLI configuration registers on both VSA-100 chips.

**What it does**:
1. Read current fbiInit5/fbiInit6 registers on both chips
2. Set SLI mode bits (scanline interleave for V5 5500: odd/even lines)
3. Configure the SLI AA (anti-aliasing) mode if applicable
4. Write back configuration to both chips
5. Issue chip reset sequence to activate new configuration

**Key register bits** (fbiInit5, offset 0x000210):
- Bits [1:0]: SLI chip number (0 = master, 1 = slave)
- Bit 2: SLI enable
- Bits [4:3]: SLI mode select (00=disabled, 01=scanline, 10=AA)

### 3c. Driver Load (`tdfx_driver_load`)

**Where**: `tdfx_drv.c`, assigned to `driver.load`.

**Initialization sequence**:
1. Allocate `struct tdfx_private`
2. Map PCI BAR0 (MMIO registers) via `pci_iomap()` or `ioremap()`
3. Map PCI BAR1 (framebuffer) -- or defer to userspace
4. Call `tdfx_detect_chips()` to identify hardware
5. If dual VSA-100 detected, call `tdfx_sli_enable()`
6. Store private data in `dev->dev_private`
7. Log chip configuration via `DRM_INFO()`

### 3d. Driver Unload (`tdfx_driver_unload`)

**Where**: `tdfx_drv.c`, assigned to `driver.unload`.

**Teardown sequence**:
1. If SLI enabled, call `tdfx_sli_disable()`
2. Unmap MMIO regions via `pci_iounmap()` or `iounmap()`
3. Free `struct tdfx_private`

### 3e. Buffer Swap Synchronization (`tdfx_swap_bufs`)

**Where**: New function, possibly exposed as a custom DRM ioctl.

**Purpose**: Synchronize double-buffer page flips across both VSA-100 chips to
prevent tearing at the SLI boundary.

**Mechanism**:
1. Wait for both chips to reach vertical blank (read status registers)
2. Issue swap-buffer command to both chips simultaneously
3. Alternatively, program the hardware swap-on-vsync and let the SLI logic handle it

### 3f. Custom ioctls (optional, for userspace control)

If userspace needs to query or control SLI:
- `TDFX_IOCTL_GET_CHIP_INFO` -- return chip count, type, memory
- `TDFX_IOCTL_SET_SLI_MODE` -- enable/disable/configure SLI
- `TDFX_IOCTL_SWAP_BUFS` -- trigger synchronized buffer swap

These would be added to `driver.ioctls` and declared in a new UAPI header.

---

## 4. Insertion Points in Existing Code

### 4a. In `tdfx_drv.h` (after existing macros, before #endif):
- Add `#include <linux/types.h>`
- Add chip type enum
- Add `struct tdfx_private` definition
- Add function prototypes for all new functions
- Update DRIVER_MAJOR to 2

### 4b. In `tdfx_drv.c`:

**Line 44** -- Replace `tdfx_PCI_IDS` macro with explicit PCI ID table including
driver_data for chip type identification.

**Line 59** -- Add `.load`, `.unload` callbacks to the `drm_driver` structure.

**After line 73** -- Add all new function implementations (or reference new source
files via the Makefile).

**Line 77** -- The `tdfx_init()` function remains as-is unless migrating away from
legacy PCI init.

### 4c. In Makefile:
- Add new object files: `tdfx-y := tdfx_drv.o tdfx_sli.o` (if using separate file)

---

## 5. File Organization Plan

```
tdfx_drv.h         -- Data structures, enums, prototypes (modify)
tdfx_drv.c         -- Core driver, PCI init, drm_driver struct (modify)
tdfx_sli.c         -- SLI detection, enable, disable, sync (new)
tdfx_regs.h        -- VSA-100 register definitions/offsets (new)
include/uapi/drm/tdfx_drm.h  -- Custom ioctl definitions (new, if needed)
```

---

## 6. Register Access Pattern to Adopt

All MMIO register access should use proper Linux kernel functions:

```c
/* Read a 32-bit register */
static inline u32 tdfx_read(struct tdfx_private *priv, u32 reg)
{
    return readl(priv->mmio_base + reg);
}

/* Write a 32-bit register */
static inline void tdfx_write(struct tdfx_private *priv, u32 reg, u32 val)
{
    writel(val, priv->mmio_base + reg);
}
```

These helpers should be defined in `tdfx_drv.h` and used consistently throughout
the new code for readability and potential debugging instrumentation.

---

## 7. Priority Order for Implementation

1. **tdfx_drv.h**: Add structures, enums, prototypes
2. **tdfx_regs.h**: Define VSA-100 register offsets
3. **tdfx_drv.c**: Add `.load`/`.unload`, explicit PCI IDs, chip detection
4. **tdfx_sli.c**: SLI enable/disable logic
5. **Testing**: Verify on actual Voodoo5 5500 hardware
6. **Custom ioctls**: Only if userspace needs direct SLI control
