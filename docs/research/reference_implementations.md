# Reference Implementations: SLI Code Analysis

## Sources
- `refs/glide/glide3x/h5/` -- Glide 3.x for Napalm/VSA-100
- `refs/MesaFX/src/mesa/drivers/dri/tdfx/` -- Mesa DRI tdfx driver
- `refs/xf86-video-tdfx/src/` -- Xorg DDX tdfx driver

---

## 1. Glide SLI Initialization

### Chip Detection (Linux path)

**File**: `refs/glide/glide3x/h5/minihwc/minihwc.c`

Detection happens in the `hwcInit()` function (around line 1780):

```c
/* Each board starts with numChips = 1 */
hInfo.boardInfo[i].pciInfo.numChips = 1;

/* Auto-detect multi-chip by probing slave config space */
if(IS_NAPALM(hInfo.boardInfo[i].pciInfo.deviceID)) {
    FxU32 device_vendor;

    /* Detect two-chip board */
    device_vendor = hwcReadConfigRegister(&hInfo.boardInfo[i], 1,
        offsetof(SstPCIConfigRegs, deviceID_vendorID));
    if((device_vendor & 0xFFFF) == 0x121a &&
       (IS_NAPALM((device_vendor >> 16)))) {
        hInfo.boardInfo[i].pciInfo.numChips = 2;
        mapSlavePhysical(&hInfo.boardInfo[i], 1);

        /* Detect four-chip board */
        device_vendor = hwcReadConfigRegister(&hInfo.boardInfo[i], 3,
            offsetof(SstPCIConfigRegs, deviceID_vendorID));
        if((device_vendor & 0xFFFF) == 0x121a &&
           (IS_NAPALM((device_vendor >> 16)))) {
            hInfo.boardInfo[i].pciInfo.numChips = 4;
            mapSlavePhysical(&hInfo.boardInfo[i], 2);
            mapSlavePhysical(&hInfo.boardInfo[i], 3);
        }
    }
}
```

Note: Detection reads **chip 1** for 2-chip detection, and **chip 3** (not chip 2)
for 4-chip detection. This is confirmed at line 1794.

### Slave Physical Memory Mapping (Linux)

**File**: `refs/glide/glide3x/h5/minihwc/lin_mode.c`, function `mapSlavePhysical()`

The slave chip's PCI BARs are programmed relative to the master's:

```c
/* Slave BAR 0 (MMIO) = master BAR 0 + 32MB * chipNum */
slaveMemBase0 = masterMemBase0 + 32*1024*1024 * chipNum;

/* Slave BAR 1 (LFB) shares a base but offset by master's decode range */
slaveMemBase1 = masterMemBase1 + memBase1Mem;

/* Slave IO = same as master (slaves have IO decode disabled) */
slaveIOBase = masterIOBase;
```

The master's PCI decode is reconfigured to only decode 32MB for BAR 0 (to make room):
```c
cfgPciDecode |= (SST_PCI_MEMBASE0_DECODE_32MB | SST_PCI_IOBASE0_DECODE_256);
```

The slave is then programmed:
```c
CFG_WRITE(chipNum, memBaseAddr0, slaveMemBase0);
CFG_WRITE(chipNum, memBaseAddr1, slaveMemBase1);
CFG_WRITE(chipNum, ioBaseAddr,   slaveIOBase);

/* Enable memory decode on slave, but keep IO disabled */
cmdStatus &= ~1;  /* clear IO enable */
cmdStatus |= 2;   /* set memory enable */
CFG_WRITE(chipNum, status_command, cmdStatus);
```

### Per-Chip BAR Address Collection

**File**: `refs/glide/glide3x/h5/minihwc/minihwc.c`, lines 1803-1810

After mapping, Glide reads back each slave's BAR addresses:
```c
for(chip = 1; chip < numChips; chip++) {
    pciBaseAddr[(chip << 2) + 0] =
        hwcReadConfigRegister(bInfo, chip, offsetof(SstPCIConfigRegs, memBaseAddr0));
    pciBaseAddr[(chip << 2) + 1] =
        hwcReadConfigRegister(bInfo, chip, offsetof(SstPCIConfigRegs, memBaseAddr1));
    pciBaseAddr[(chip << 2) + 2] =
        hwcReadConfigRegister(bInfo, chip, offsetof(SstPCIConfigRegs, ioBaseAddr));
}
```

### SLI Enable Function

**File**: `refs/glide/glide3x/h5/glide3/src/gsst.c`, function `_grEnableSliCtrl()`

Key call sequence:
1. Calculate `renderMask`, `scanMask`, `log2chipCount` based on chip count and band height
2. Loop over each chip:
   a. Calculate per-chip `compareMask` (with Y-origin correction if needed)
   b. Build `sliCtrl` value
   c. Use `_grChipMask(1 << chipIndex)` to target specific chip
   d. Write `sliCtrl` register via command FIFO
3. Restore `_grChipMask(gc->chipmask)` to broadcast mode

### SLI/AA Mode Request (Windows VxD path)

**File**: `refs/glide/glide3x/h5/minihwc/minihwc.c`, around line 4730

On Windows, Glide sends an escape call to the VxD mini-driver:
```c
ctxReq.which = HWCEXT_SLI_AA_REQUEST;
ctxReq.optData.sliAAReq.ChipInfo.dwaaEn = (bInfo->h3pixelSample > 1);
ctxReq.optData.sliAAReq.ChipInfo.dwsliEn = (bInfo->h3nwaySli > 1);
ctxReq.optData.sliAAReq.ChipInfo.dwChips = bInfo->pciInfo.numChips;
ctxReq.optData.sliAAReq.ChipInfo.dwsliAaAnalog = bInfo->h3analogSli;
ctxReq.optData.sliAAReq.ChipInfo.dwsli_nlines = bInfo->h3sliBandHeight;
```

The `SLI_AA_REQUEST` struct is defined at `minihwc.c` line 892:
```c
typedef struct _sli_aa_chipinfo {
   DWORD dwChips;
   DWORD dwsliEn;
   DWORD dwaaEn;
   DWORD dwsliAaAnalog;
   DWORD dwsli_nlines;
   DWORD dwCfgSwapAlgorithm;
} SLI_AA_CHIPINFO;
```

### Register Base Mapping (Linux)

**File**: `refs/glide/glide3x/h5/minihwc/linhwc.c`, function `hwcInitRegisters()`

```c
bInfo->regInfo.ioMemBase   = linearAddress[0] + SST_IO_OFFSET;     /* +0x000000 */
bInfo->regInfo.cmdAGPBase  = linearAddress[0] + SST_CMDAGP_OFFSET; /* +0x080000 */
bInfo->regInfo.waxBase     = linearAddress[0] + SST_2D_OFFSET;     /* +0x100000 */
bInfo->regInfo.sstBase     = linearAddress[0] + SST_3D_OFFSET;     /* +0x200000 */
bInfo->regInfo.lfbBase     = linearAddress[0] + SST_LFB_OFFSET;    /* +0x1000000 */
bInfo->regInfo.rawLfbBase  = linearAddress[1]; /* BAR 1 */
```

---

## 2. Mesa DRI Driver (MesaFX)

### Dual-Chip Handling

**File**: `refs/MesaFX/src/mesa/drivers/dri/tdfx/`

The Mesa tdfx DRI driver does **NOT** implement multi-chip/SLI support directly.
Key observations:

- No references to `numChips`, `sli`, `SLI`, `dual`, `slave`, or `master` in the DRI code
- The driver has `haveTwoTMUs` for dual TMU (texture units within a single chip), not dual chips
- All multi-chip setup is expected to be done by the DDX driver (Xorg) or the kernel DRM module

The Mesa driver relies on:
1. The DDX driver to set up SLI before DRI is initialized
2. The Glide library (accessed via `dri_glide.h`) for actual 3D rendering
3. The kernel tdfx DRM module for DMA and synchronization

This means SLI must be handled at the DDX/kernel level, transparent to Mesa.

---

## 3. DDX Driver (xf86-video-tdfx)

### Architecture

**File**: `refs/xf86-video-tdfx/src/tdfx.h`

The DDX driver has full multi-chip awareness:

```c
#define MAXCHIPS 4

typedef struct _TDFXRec {
    void *MMIOBase[MAXCHIPS];       /* Per-chip MMIO mappings */
    unsigned long PIOBase[MAXCHIPS]; /* Per-chip PIO base */
    unsigned long LinearAddr[MAXCHIPS]; /* Per-chip linear addresses */
    unsigned long MMIOAddr[MAXCHIPS];   /* Per-chip MMIO addresses */
    int numChips;                   /* Number of detected chips */
    struct pci_device *PciInfo[MAXCHIPS]; /* Per-chip PCI device info */
    // ...
} TDFXRec;
```

### Chip Detection

**File**: `refs/xf86-video-tdfx/src/tdfx_driver.c`

Two paths depending on build:

**XSERVER_LIBPCIACCESS path** (modern, line 379):
```c
pTDFX->PciInfo[0] = dev;
pTDFX->numChips = 1;
```
Only detects the primary chip. Multi-chip detection appears incomplete in the
libpciaccess path.

**Legacy path** (`TDFXFindChips()`, line 574):
```c
for (ppPci = xf86GetPciVideoInfo(); *ppPci != NULL; ppPci++) {
    if ((*ppPci)->bus == match->bus &&
        (*ppPci)->device == match->device) {
        pTDFX->PciTag[pTDFX->numChips] = pciTag((*ppPci)->bus,
                                                  (*ppPci)->device,
                                                  (*ppPci)->func);
        pTDFX->PIOBase[pTDFX->numChips] = ...;
        pTDFX->numChips++;
    }
}
/* Disable the secondary chips for now */
pTDFX->numChips = 1;
```

**IMPORTANT**: Line 596 forcibly sets `numChips = 1`, meaning even in the legacy
path, multi-chip support is **disabled**. The detection code exists but is not used.

### Chip Initialization

**File**: `refs/xf86-video-tdfx/src/tdfx_driver.c`, function `TDFXInitChips()` (line 601)

When multi-chip is enabled, the DDX programs slave BARs:
```c
for (i = 0; i < pTDFX->numChips; i++) {
    PCI_WRITE_LONG(initbits | BIT(10), CFG_INIT_ENABLE, i);

    pTDFX->MMIOAddr[i] = mem0base + (i * mem0size);  /* 32MB apart */
    PCI_WRITE_LONG(pTDFX->MMIOAddr[i], CFG_MEM0BASE, i);

    pTDFX->LinearAddr[i] = mem1base + (i * mem1size);
    PCI_WRITE_LONG(pTDFX->LinearAddr[i], CFG_MEM1BASE, i);

    PCI_WRITE_LONG(cfgbits, CFG_PCI_DECODE, i);
}
```

Each chip gets:
- BAR 0: Master's BAR 0 + (i * 32MB) -- for MMIO registers
- BAR 1: Master's BAR 1 + (i * 2 * videoRam) -- for raw LFB

### Per-Chip Register Access

**File**: `refs/xf86-video-tdfx/src/tdfx_io.c` (referenced)

The DDX provides per-chip register read/write via function pointers:
```c
void TDFXWriteChipLongMMIO(TDFXPtr pTDFX, int chip, int addr, int val);
int  TDFXReadChipLongMMIO(TDFXPtr pTDFX, int chip, int addr);
```

These access `pTDFX->MMIOBase[chip]` + addr.

### SLI Setup

**File**: `refs/xf86-video-tdfx/src/tdfx_sli.c`

The DDX has the most complete SLI implementation. Function `TDFXSetupSLI()` handles
all SLI/AA mode combinations:

| Configuration                    | Chips | SLI | AA Samples | Analog |
|----------------------------------|-------|-----|------------|--------|
| 1 chip, 2x AA                   | 1     | No  | 2          | -      |
| 2 chips, 4x digital AA          | 2     | No  | 4          | No     |
| 2 chips, 4x analog AA           | 2     | No  | 4          | Yes    |
| 2 chips, 2-way digital SLI      | 2     | Yes | 0          | No     |
| 2+ chips, 2/4-way analog SLI    | 2-4   | Yes | 0          | Yes    |
| 2 chips, 2x AA + 2-way SLI      | 2     | Yes | 2          | No     |
| 4 chips, 4x AA + 4-way SLI      | 4     | Yes | 4          | -      |

The function is ~500 lines and handles all these cases with different
cfgVideoCtrl0/1/2 programming.

### MMIO Mapping

**File**: `refs/xf86-video-tdfx/src/tdfx_driver.c`, lines 1233-1265

```c
for (i = 0; i < pTDFX->numChips; i++) {
    err = pci_device_map_range(pTDFX->PciInfo[i],
                               pTDFX->MMIOAddr[i],
                               TDFXIOMAPSIZE,  /* 0x2000000 = 32MB */
                               PCI_DEV_MAP_FLAG_WRITABLE,
                               &pTDFX->MMIOBase[i]);
}

/* Map framebuffer once (shared) */
err = pci_device_map_range(pTDFX->PciInfo[0],
                           pTDFX->LinearAddr[0],
                           pTDFX->FbMapSize, ...);
```

---

## 4. Key Takeaways for Kernel Driver Implementation

### What must happen at the kernel level:

1. **PCI enumeration**: The kernel driver must detect multiple PCI functions on the
   same bus/device. The VSA-100 chips appear as separate PCI functions (same bus,
   same device number, different function numbers).

2. **BAR remapping**: The master's PCI decode must be narrowed from its default
   (potentially 64-128MB) to 32MB to make address space for slave chips. The kernel
   must then program slave BARs relative to master.

3. **MMIO mapping**: Each chip needs its own 32MB MMIO mapping via `pci_iomap()` or
   `devm_ioremap()`.

4. **Snoop setup**: The PCI config space snoop registers must be programmed for
   command broadcast to work.

5. **SLI register programming**: Both the 3D `sliCtrl` register and PCI `cfgSliLfbCtrl`
   must be programmed for SLI scanline interleave.

6. **Video compositing**: The `cfgVideoCtrl0/1/2` PCI config registers control how
   the DAC composites scanlines from both chips.

### What can stay in userspace:

- AA jitter value selection (aaCtrl register)
- Band height selection (performance tuning parameter)
- Analog vs digital SLI selection

### Confirmed from all three codebases:

- VSA-100 chips are **separate PCI functions** (same bus:device, different function)
- BAR 0 is 32MB MMIO per chip
- BAR 1 is raw LFB access
- SLI works via mask-based scanline ownership
- Digital SLI uses the AA FIFO inter-chip bus for pixel transfer
- The master chip's DAC composites the final image
- Buffer swaps must be coordinated via the snoop mechanism
