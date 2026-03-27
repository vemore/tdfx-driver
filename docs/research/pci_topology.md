# PCI Topology of Dual VSA-100 (Voodoo 5 5500)

## Sources
- `refs/glide/glide3x/h5/minihwc/minihwc.c` -- chip detection and BAR mapping
- `refs/glide/glide3x/h5/minihwc/lin_mode.c` -- `mapSlavePhysical()`
- `refs/glide/glide3x/h5/minihwc/minihwc.h` -- data structures
- `refs/glide/glide3x/h5/incsrc/fxhal.h` -- device ID definitions
- `refs/glide/glide3x/h5/incsrc/h3regs.h` -- PCI config space structure
- `refs/xf86-video-tdfx/src/tdfx.h` -- DDX definitions
- `refs/xf86-video-tdfx/src/tdfx_driver.c` -- DDX chip detection
- `refs/xf86-video-tdfx/src/tdfxdefs.h` -- PCI chip IDs

---

## 1. PCI Device Identification

### Vendor and Device IDs

| Field       | Value    | Description                    |
|-------------|----------|--------------------------------|
| Vendor ID   | `0x121A` | 3dfx Interactive               |
| Device ID   | `0x0009` | VSA-100 (Voodoo 5 5500 OEM)   |

The VSA-100 device ID range (from `fxhal.h`):
```c
#define SST_DEVICE_ID_AP        6    /* 0x0006 */
#define SST_DEVICE_ID_L_AP      6    /* lowest Napalm ID */
#define SST_DEVICE_ID_AP_OEM    9    /* 0x0009 -- Voodoo 5 5500 */
#define SST_DEVICE_ID_H_AP     15    /* 0x000F -- highest Napalm ID */
```

The `IS_NAPALM` macro tests whether a device ID is a VSA-100:
```c
#define IS_NAPALM(deviceID) \
    ((deviceID >= SST_DEVICE_ID_L_AP) && \
     (deviceID <= SST_DEVICE_ID_H_AP))
```

This means device IDs 0x0006 through 0x000F are all VSA-100 variants.

### Chip ID Table (from DDX tdfx.h)

| Constant           | Value    | Product               |
|--------------------|----------|-----------------------|
| `PCI_CHIP_BANSHEE` | `0x0003` | Voodoo Banshee        |
| `PCI_CHIP_VELOCITY`| `0x0004` | Velocity 100/200      |
| `PCI_CHIP_VOODOO3` | `0x0005` | Voodoo 3              |
| `PCI_CHIP_VOODOO4` | `0x0007` | Voodoo 4 4500         |
| `PCI_CHIP_VOODOO5` | `0x0009` | Voodoo 5 5500         |

Source: `tdfx.h` lines 76-82.

---

## 2. How Dual Chips Appear on the PCI Bus

### Multi-Function Device

The two VSA-100 chips on the Voodoo 5 5500 appear as a **PCI multi-function device**.
They share the same bus number and device (slot) number but have different function numbers.

```
Bus:Device.Function    Vendor:Device
00:0d.0                121a:0009    <-- Master (function 0)
00:0d.1                121a:0009    <-- Slave  (function 1)
```

**Evidence from DDX driver** (`tdfx_driver.c` line 582-590):
```c
for (ppPci = xf86GetPciVideoInfo(); *ppPci != NULL; ppPci++) {
    if ((*ppPci)->bus == match->bus &&
        (*ppPci)->device == match->device) {
        /* Same bus + device = same physical card */
        pTDFX->PciTag[pTDFX->numChips] = pciTag((*ppPci)->bus,
                                                  (*ppPci)->device,
                                                  (*ppPci)->func);
        pTDFX->numChips++;
    }
}
```

This iterates PCI devices matching the same bus:device pair, counting each function
as a separate chip.

### Multi-Function Enable Bit

The `cfgInitEnable` PCI config register has a `MULTIFUNCTION_DEVICE` bit:
```c
#define SST_MULTIFUNCTION_DEVICE    BIT(20)  /* h3defs.h */
#define CFG_MULTI_FUNCTION_DEV      BIT(28)  /* tdfxdefs.h, different bit position! */
```

**NOTE**: There is a discrepancy between the Glide and DDX definitions for this bit.
The Glide definition (`h3defs.h`) places it at bit 20 of the `cfgInitEnable` register,
while DDX (`tdfxdefs.h`) places it at bit 28. This may be because `cfgInitEnable` in
Glide is the value after the 8-bit shift (the spec notes the bits are shifted left by 8
in the actual PCI config register). VERIFICATION NEEDED on real hardware.

### Slave Chip Detection Method (Glide)

Glide detects slave chips by reading the vendor/device ID from the slave's PCI config space:

```c
device_vendor = hwcReadConfigRegister(&hInfo.boardInfo[i], 1,
    offsetof(SstPCIConfigRegs, deviceID_vendorID));

if ((device_vendor & 0xFFFF) == 0x121a &&
    IS_NAPALM((device_vendor >> 16))) {
    /* Found chip 1 (slave) */
    numChips = 2;
}
```

The `hwcReadConfigRegister` function accesses a specific chip's PCI config space.
The chip number maps to the PCI function number.

### Four-Chip Detection (Voodoo 5 6000)

For the 4-chip Voodoo 5 6000, Glide checks chip 3 (not chip 2):
```c
device_vendor = hwcReadConfigRegister(&hInfo.boardInfo[i], 3, ...);
if (IS_NAPALM) numChips = 4;
```

This implies functions 0-3 for a 4-chip board. The check for chip 3 (skipping chip 2)
suggests a particular physical topology or that detecting chip 3 confirms the presence
of chips 2 and 3 simultaneously.

---

## 3. BAR Assignments

### Default Power-On State

At power-on, the master chip's BAR 0 is sized to cover ALL chips' MMIO space:

| Chips | BAR 0 Default Size | Reasoning                     |
|-------|-------------------|-------------------------------|
| 1     | 32 MB             | 1 chip x 32MB                |
| 2     | 64 MB             | 2 chips x 32MB               |
| 4     | 128 MB            | 4 chips x 32MB               |

The PCI decode register (`cfgPciDecode`, PCI offset 0x48) controls how much address
space each BAR decodes.

### After SLI Initialization

After SLI setup, each chip decodes its own 32MB MMIO window:

**Master (function 0)**:
| BAR   | PCI Offset | Content                      | Size  |
|-------|------------|------------------------------|-------|
| BAR 0 | 0x10       | MMIO registers               | 32 MB |
| BAR 1 | 0x14       | Raw LFB (framebuffer)        | 64 MB |
| BAR 2 | 0x18       | I/O port base                | 256 B |

**Slave (function 1)**:
| BAR   | PCI Offset | Content                      | Size  |
|-------|------------|------------------------------|-------|
| BAR 0 | 0x10       | MMIO registers               | 32 MB |
| BAR 1 | 0x14       | Raw LFB (framebuffer)        | 64 MB |
| BAR 2 | 0x18       | I/O port base (disabled)     | 256 B |

### Address Calculation

From `mapSlavePhysical()` in `lin_mode.c`:

```
Slave BAR 0 = Master BAR 0 + (32 MB * chipNumber)
Slave BAR 1 = Master BAR 1 + memBase1DecodeSize
Slave BAR 2 = Master BAR 2  (shared, IO disabled on slave)
```

Example for a Voodoo 5 5500 with master BAR 0 at 0xE0000000:
```
Chip 0 (master) BAR 0: 0xE0000000 - 0xE1FFFFFF  (32 MB MMIO)
Chip 1 (slave)  BAR 0: 0xE2000000 - 0xE3FFFFFF  (32 MB MMIO)

Chip 0 (master) BAR 1: 0xD0000000 - 0xD3FFFFFF  (64 MB LFB)
Chip 1 (slave)  BAR 1: 0xD4000000 - 0xD7FFFFFF  (64 MB LFB)
```

### PCI Decode Configuration

The `cfgPciDecode` register controls BAR decode sizes:

| Bits  | Field                    | Description                    |
|-------|--------------------------|--------------------------------|
| [3:0] | `MEMBASE0_DECODE`        | BAR 0 decode size (see table)  |
| [7:4] | `MEMBASE1_DECODE`        | BAR 1 decode size              |
| [9:8] | `IOBASE0_DECODE`         | IO base decode size            |
| [13:10]| `SNOOP_MEMBASE0_DECODE` | Snoop BAR 0 decode             |
| [17:14]| `SNOOP_MEMBASE1_DECODE` | Snoop BAR 1 decode             |

Decode size values:
| Value | Size    |
|-------|---------|
| 0x0   | 128 MB  |
| 0x1   | 256 MB  |
| 0x2   | 512 MB  |
| 0x3   | 1024 MB |
| 0x4   | 64 MB   |
| 0x5   | 32 MB   |
| 0x6   | 16 MB   |
| 0x7   | 8 MB    |
| 0x8   | 4 MB    |

Source: `h3defs.h` lines 1924-1946.

---

## 4. Memory per Chip

Each VSA-100 has its own dedicated SDRAM/SGRAM:
- Voodoo 5 5500: 32 MB per chip (64 MB total)
- Voodoo 4 4500: 32 MB (single chip)
- Voodoo 5 6000: 32 MB per chip (128 MB total, 4 chips)

Memory type detection from `dramInit1`:
```c
if (dramInit1 & SST_MCTL_TYPE_SDRAM)
    bInfo->sdRAM = FXTRUE;
```

SGRAM type is encoded in `dramInit0` bits [29:27] (Napalm-specific):
```c
#define SST_H5_SGRAM_TYPE   (0x7L << SST_SGRAM_TYPE_SHIFT)
/* 0x0=8Mbit, 0x1=16Mbit, 0x2=32Mbit, 0x3=64Mbit, 0x4=128Mbit */
```

---

## 5. MMIO Space Layout Within BAR 0 (Per Chip)

Each chip's 32MB BAR 0 is divided as follows:

```
BAR 0 + 0x000000  IO/Init/Video/VGA registers (512 KB)
BAR 0 + 0x080000  CMD/AGP registers (512 KB)
BAR 0 + 0x100000  2D engine registers (1 MB)
BAR 0 + 0x200000  3D engine registers (2 MB)
BAR 0 + 0x400000  3D alternate mapping (2 MB)
BAR 0 + 0x600000  Texture download (2 MB)
BAR 0 + 0x800000  YUV planar (4 MB)
BAR 0 + 0x1000000 3D LFB (tiled) (16 MB)
```

Total mapped per chip by DDX: `TDFXIOMAPSIZE = 0x2000000` (32 MB).

Source: `tdfxdefs.h` line 12, `h3defs.h` lines 2092-2102.

---

## 6. Slave Register Access

### Direct MMIO Access

Each chip has independent MMIO register access through its own BAR 0 mapping.
The DDX driver maps each chip's MMIO independently:

```c
for (i = 0; i < pTDFX->numChips; i++) {
    err = pci_device_map_range(pTDFX->PciInfo[i],
                               pTDFX->MMIOAddr[i],
                               TDFXIOMAPSIZE,
                               PCI_DEV_MAP_FLAG_WRITABLE,
                               &pTDFX->MMIOBase[i]);
}
```

### PCI Config Space Access

PCI config reads/writes to slave chips use the chip number as the function number:

```c
/* DDX: PCI_READ_LONG/PCI_WRITE_LONG take a card_index */
PCI_READ_LONG(value, offset, card_index);
PCI_WRITE_LONG(value, offset, card_index);

/* Glide: hwcReadConfigRegister takes chipNumber */
FxU32 hwcReadConfigRegister(hwcBoardInfo *bInfo, FxU32 chipNumber, FxU32 offset);
void  hwcWriteConfigRegister(hwcBoardInfo *bInfo, FxU32 chipNumber,
                             FxU32 offset, FxU32 value);
```

### Command FIFO Broadcast

The command FIFO has a broadcast mechanism via the `chipMask` register (3D offset 0x214).
When `chipMask` has multiple bits set and a command is written to the master's FIFO,
the snoop mechanism causes all masked chips to execute the command.

```c
/* Target all chips */
chipMask = SST_CHIP_MASK_ALL_CHIPS;  /* 0xFFFFFFFF */

/* Target specific chip */
chipMask = (1 << chipIndex);
```

Glide uses `_grChipMask()` to switch between broadcast and per-chip modes.

---

## 7. Slave Data Structures (Glide)

**File**: `refs/glide/glide3x/h5/minihwc/minihwc.h`

```c
typedef struct {
    // ...
    devNum,                     /* master/slave device number */
    isMaster,                   /* 1 if master, 0 if slave */
    numChips,                   /* total chips detected */
    realNumChips,               /* actual HW chips (before env override) */
    // ...
    ioMemBase,                  /* IO register base */
    slaveIOBase[3],             /* Slave IO mem base */
    slaveSstBase[3],            /* Slave 3D register base */
    slaveCmdBase[3],            /* Slave cmd register base */
    slaveIOPortBase[3],         /* Slave IO ports */
    lfbBase,                    /* 3D LFB base */
    rawLfbBase;                 /* Raw LFB base (BAR 1) */
} hwcRegInfo;
```

Note: Arrays are sized [3] for up to 3 slave chips (4 total).

---

## 8. Implications for Linux Kernel Driver

### PCI Driver Binding

The Linux kernel PCI subsystem will automatically detect both functions. The driver
should:

1. Use `pci_register_driver()` matching vendor 0x121A, device range 0x0006-0x000F
2. In the probe function, check if the detected device is master (function 0) or slave
3. The master's probe should search for sibling functions on the same bus:device
4. Map BAR 0 for each chip independently using `pci_iomap()`

### Potential Issue: PCI Decode Reconfiguration

On Linux, PCI BAR assignments are done by the BIOS or Linux PCI subsystem. The
master chip's default large BAR 0 (64-128MB) may already be allocated. Reconfiguring
it to 32MB (to make room for slave BARs) requires careful coordination with the PCI
subsystem. This is the most complex part of the kernel driver implementation.

One approach: Let the PCI subsystem assign BARs for all functions naturally, since
each function has its own BAR 0. If the BIOS properly enumerates both functions,
the kernel should assign appropriate addresses automatically.

### Alternative: No BAR Remapping Needed

If both PCI functions are properly enumerated by the BIOS/firmware:
- Function 0: BAR 0 assigned by PCI subsystem (32MB MMIO)
- Function 1: BAR 0 assigned by PCI subsystem (32MB MMIO, different address)

In this case, the kernel driver simply maps both BARs directly. The Glide/DDX
BAR remapping code exists primarily for the case where the BIOS only enumerates
the master function (function 0) and the driver must manually create the slave's
PCI address space. **On a modern Linux kernel with proper ACPI/PCI enumeration,
this may not be necessary.** VERIFICATION NEEDED on actual hardware.

### Kernel Driver Architecture Recommendation

```c
struct tdfx_chip {
    struct pci_dev *pdev;
    void __iomem *mmio;         /* BAR 0 mapping */
    void __iomem *lfb;          /* BAR 1 mapping (raw LFB) */
    int chip_id;                /* 0=master, 1=slave */
};

struct tdfx_card {
    struct tdfx_chip chips[MAXCHIPS];
    int num_chips;
    bool sli_enabled;
    struct mutex sli_mutex;
};
```

The driver should probe for the master first, then discover siblings via
`pci_get_slot()` with incrementing function numbers.
