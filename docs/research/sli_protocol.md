# VSA-100 SLI Protocol Details

## Sources
- `refs/glide/glide3x/h5/glide3/src/gsst.c` -- `_grEnableSliCtrl()`, `_grDisableSliCtrl()`
- `refs/xf86-video-tdfx/src/tdfx_sli.c` -- `TDFXSetupSLI()`, `TDFXDisableSLI()`
- `refs/glide/glide3x/h5/incsrc/h3defs.h` -- bit definitions
- `refs/xf86-video-tdfx/src/tdfxdefs.h` -- DDX register definitions

---

## 1. Master/Slave Chip Roles

### Identification
- **Master** (chip 0): The primary PCI function. Drives the DAC output to the monitor.
- **Slave** (chip 1+): Secondary PCI functions. Render their assigned scanlines and
  feed pixel data to the master for compositing.

### Configuration Differences
- Master chip: `CFG_SWAP_MASTER` bit set in `cfgInitEnable` (PCI offset 0x40)
- Slave chips: `CFG_SNOOP_SLAVE` bit set, plus snoop enable bits
- Slave chips: `CFG_ENHANCED_VIDEO_SLV` bit set in `cfgVideoCtrl0`
- Slave chips have I/O decode **disabled** (`SST_PCI_DISABLE_IO`), memory decode enabled

From DDX `tdfx_sli.c` line 148-151:
```c
PCI_WRITE_LONG(v |
    (CFGSWAPALGORITHM << CFG_SWAPBUFFER_ALGORITHM_SHIFT) |
    CFG_SWAP_ALGORITHM | ((!i)? CFG_SWAP_MASTER : 0),
    CFG_INIT_ENABLE, i);
```

---

## 2. Scanline Interleave Mode Configuration

### The SLI Ownership Algorithm

SLI uses a mask-based scanline ownership scheme. For each scanline Y:

```
chip_owns_scanline = ((Y & SCAN_MASK) & RENDER_MASK) == COMPARE_MASK
```

Where:
- `SCAN_MASK`: Determines which bits of the scanline number are significant
- `RENDER_MASK`: Mask applied to determine rendering responsibility
- `COMPARE_MASK`: Per-chip value compared against masked scanline

### Banding (Band Height)

Rather than strict alternating single scanlines, the VSA-100 supports **banding** --
groups of consecutive scanlines assigned to the same chip. The band height is always
a power of 2.

Common configurations for 2-chip SLI:

| sliLinesLog2 | Band Height | RENDER_MASK | SCAN_MASK | Chip 0 COMPARE | Chip 1 COMPARE |
|-------------|-------------|-------------|-----------|----------------|----------------|
| 0           | 1 line      | 0x01        | 0x00      | 0x00           | 0x01           |
| 4           | 16 lines    | 0x10        | 0x0F      | 0x00           | 0x10           |
| 5           | 32 lines    | 0x20        | 0x1F      | 0x00           | 0x20           |

The DDX driver selects:
- `sliLinesLog2 = 5` (32-line bands) for resolutions > 768 lines
- `sliLinesLog2 = 4` (16-line bands) for resolutions <= 768 lines

Source: `tdfx_sli.c` lines 106-108.

### Register Programming

SLI requires programming **two separate sets of registers**:

1. **3D sliCtrl register** (MMIO offset 0x20020C relative to BAR0):
   - Controls which chip renders which scanlines for 3D operations
   - Must be programmed per-chip with different COMPARE_MASK values

2. **PCI cfgSliLfbCtrl** (PCI config offset 0x8C / 140):
   - Controls LFB read/write routing in SLI mode
   - Determines which chip handles CPU framebuffer accesses

Both must be configured consistently.

From Glide `gsst.c` lines 3977-3988:
```c
sliCtrl =
  ( (renderMask << SST_SLI_CONTROL_RENDER_MASK_SHIFT) |
    (compareMask << SST_SLI_CONTROL_COMPARE_MASK_SHIFT) |
    (scanMask << SST_SLI_CONTROL_SCAN_MASK_SHIFT) |
    (log2chipCount << SST_SLI_CONTROL_LOG2_CHIP_COUNT_SHIFT) |
    SST_SLI_CONTROL_SLI_ENABLE);

_grChipMask( 1 << chipIndex );  /* target specific chip */
REG_GROUP_BEGIN(BROADCAST_ID, sliCtrl, 1, 0x1);
REG_GROUP_SET(hw, sliCtrl, sliCtrl);
REG_GROUP_END();
```

### Y-Origin Handling

When `SST_YORIGIN` is set in `fbzMode` (OpenGL-style bottom-up coordinates), the
COMPARE_MASK must be **inverted** to account for the flipped coordinate system:

```c
if (gc->state.shadow.fbzMode & SST_YORIGIN)
    compareMask = ((gc->chipCount - chipIndex - 1) / sliChipCountDivisor)
                  << gc->sliBandHeight;
else
    compareMask = (chipIndex / sliChipCountDivisor) << gc->sliBandHeight;
```

Source: Glide `gsst.c` lines 3972-3975.

---

## 3. DAC Compositing Mechanism

### Digital SLI Compositing

In **digital SLI** mode, the master chip's DAC composites the final image. The
slave chip sends its rendered scanlines to the master over an inter-chip digital bus
(the "AA FIFO" bus, repurposed for SLI).

The compositing path is configured via `cfgVideoCtrl0` (PCI offset 0x80):

**Master chip (2-chip digital SLI)**:
```c
CFG_ENHANCED_VIDEO_EN |
CFG_VIDEO_OTHERMUX_SEL_AAFIFO << CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT |
CFG_VIDEO_OTHERMUX_SEL_PIPE   << CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT |
CFG_DIVIDE_VIDEO_BY_1
```

This means: When the scanline ownership test is TRUE (slave owns it), use data from
the AA FIFO (inter-chip bus). When FALSE (master owns it), use local pipe data.

**Slave chip (2-chip digital SLI)**:
```c
CFG_ENHANCED_VIDEO_EN | CFG_ENHANCED_VIDEO_SLV |
CFG_VIDEO_OTHERMUX_SEL_PIPE << CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT |
CFG_VIDEO_OTHERMUX_SEL_PIPE << CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT |
CFG_DIVIDE_VIDEO_BY_1
```

Source: `tdfx_sli.c` lines 352-389.

### Analog SLI Compositing

For **analog SLI**, each chip drives its own DAC output. The analog signals are
combined externally (likely summed on the PCB). The slave's HSYNC is tristated:
```c
CFG_DAC_HSYNC_TRISTATE  /* slave only */
```

Analog SLI is used when:
- Resolution > 1600x1024 pixels (DDX heuristic)
- 4-chip configurations (always analog)

Source: `tdfx_sli.c` lines 109, `minihwc.c` line 4500.

### Video Control Registers for Compositing

The three video control PCI config registers work together:

| Register       | PCI Offset | Purpose                                    |
|----------------|------------|--------------------------------------------|
| `cfgVideoCtrl0`| 0x80       | Mux selection, enhanced video enable, slave flag |
| `cfgVideoCtrl1`| 0x84       | SLI render/compare masks for fetch and CRT |
| `cfgVideoCtrl2`| 0x88       | SLI render/compare masks for AA FIFO       |

`cfgVideoCtrl1` contains two sets of masks:
- **Fetch masks** (bits [15:0]): Control which scanlines a chip fetches from local memory
- **CRT masks** (bits [31:16]): Control which scanlines a chip sends to its CRT output

`cfgVideoCtrl2` contains:
- **AA FIFO masks** (bits [15:0]): Control which scanlines are sent/received via the
  inter-chip AA FIFO bus

---

## 4. Frame Synchronization Protocol

### VSync Offset

Slave chips must have their video timing offset from the master to ensure proper
compositing. The `cfgSliAAMisc` register (PCI offset 0xAC / 172) configures this:

```c
PCI_WRITE_LONG((v & ~CFG_VGA_VSYNC_OFFSET) |
    (vsyncOffsetPixels << CFG_VGA_VSYNC_OFFSET_PIXELS_SHIFT) |
    (vsyncOffsetChars  << CFG_VGA_VSYNC_OFFSET_CHARS_SHIFT) |
    (vsyncOffsetHXtra  << CFG_VGA_VSYNC_OFFSET_HXTRA_SHIFT),
    CFG_SLI_AA_MISC, i);
```

Typical values for SLI mode (from DDX):
- `vsyncOffsetPixels = 7`
- `vsyncOffsetChars = 5` (SLI) or `4` (AA)
- `vsyncOffsetHXtra = 0`

Source: `tdfx_sli.c` lines 255-272.

### Swap Buffer Algorithm

The swap algorithm is configured in `cfgInitEnable`:
- `CFG_SWAP_ALGORITHM` bit [25]: Select swap algorithm (0=vsync, 1=sync-in)
- `CFG_SWAP_MASTER` bit [26]: Mark this chip as swap master
- `CFG_SWAP_QUICK` bit [27]: Quick sampling mode (used for >2 chips)

---

## 5. Buffer Swap Coordination

### Swap Buffer Command

The `swapbufferCMD` register (3D offset 0x128) triggers a buffer swap. In SLI mode,
this command must be issued to **all chips** (via FIFO broadcast with `chipMask = ALL_CHIPS`).

Key bit: `SST_SWAP_EN_WAIT_ON_VSYNC` (bit 0) -- when set, the swap waits for vsync.

### Snoop Mechanism

The VSA-100's snoop mechanism allows the slave to monitor the master's PCI writes.
This is how synchronized state updates (including swap commands) propagate:

For the master (chip 0):
```c
CFG_SNOOP_EN  /* Enable snoop */
```

For each slave:
```c
CFG_SNOOP_EN | CFG_SNOOP_MEMBASE0_EN | CFG_SNOOP_MEMBASE1_EN |
CFG_SNOOP_SLAVE | CFG_SNOOP_FBIINIT_WR_EN |
(((masterMMIOAddr >> 22) & 0x3ff) << CFG_SNOOP_MEMBASE0_SHIFT)
```

The slave snoops the master's MMIO address range. When the master writes to certain
registers, the slave sees the write and applies it too. The `CFG_SNOOP_FBIINIT_WR_EN`
bit enables snooping of init register writes.

Source: `tdfx_sli.c` lines 147-171.

### PCI Init for Coordinated Operation

Both chips must be configured with specific PCI init settings:
```c
SST_PCI_READ_WS | SST_PCI_WRITE_WS |
SST_PCI_DISABLE_IO | SST_PCI_DISABLE_MEM |
(5 << SST_PCI_RETRY_INTERVAL_SHIFT)
```

The retry interval of 5 ensures proper bus arbitration between the two chips.

Source: `tdfx_sli.c` lines 130-139.

---

## 6. AA SLI Mode (Secondary Use of Multi-Chip)

### 2-Sample AA on 1 Chip

A single VSA-100 can do 2x AA by rendering to a primary and secondary color buffer
with different subpixel jitter offsets, then blending during scanout:
```c
CFG_DIVIDE_VIDEO_BY_2  /* halves pixel clock, blends 2 samples */
```

### 4-Sample AA on 2 Chips (No SLI)

Each chip renders with 2 jitter samples. The master blends all 4:
```c
CFG_DIVIDE_VIDEO_BY_4  /* quarters pixel clock, blends 4 samples */
```

### 2-Sample AA + 2-Way SLI on 2 Chips

Combines SLI (each chip renders half the scanlines) with 2x AA on each chip:
```c
CFG_DIVIDE_VIDEO_BY_2  /* master does 2x AA blend */
/* Plus SLI masks configured for scanline interleave */
```

### AA Jitter Values

The aaCtrl register programs subpixel jitter offsets in 3.4 fixed-point format.
Default values for 2-sample AA:
- Primary: X=-0.250, Y=-0.250
- Secondary: X=0.250, Y=0.250

Source: `h3defs.h` lines 560-676.

---

## 7. SLI Initialization Sequence Summary

Complete sequence to enable 2-chip scanline interleave SLI:

1. **Detect chips**: Read vendor/device ID from slave PCI config (Glide `mapSlavePhysical`)
2. **Configure PCI decode**: Set 32MB decode for BAR0, program slave addresses
3. **Enable snoop**: Set snoop bits in `cfgInitEnable` for master and slave
4. **Set PCI init**: Configure retry interval, read/write wait states
5. **Program AA clock**: Set `tmuGbeInit` AA clock delay and invert
6. **Program cfgSliLfbCtrl**: Set LFB routing masks (PCI offset 0x8C)
7. **Program sliCtrl**: Set 3D rendering masks per-chip (3D offset 0x20C)
8. **Program cfgVideoCtrl0/1/2**: Configure video compositing muxes
9. **Program cfgSliAAMisc**: Set vsync offset for slave chips
10. **Set LFB config**: Call `TDFXSetLFBConfig()` to update LFB tiling

### Disabling SLI

1. Clear snoop bits in `cfgInitEnable`
2. Clear `cfgSliLfbCtrl` write/read enables
3. Write 0 to `sliCtrl` (3D offset 0x20C) on each chip
4. Write 0 to `aaCtrl` (3D offset 0x210) on each chip
5. Clear `cfgAALfbCtrl` write/read enables
6. Reset vsync offset to 0
7. Clear video control registers
8. Reset PCI init0 flags

Source: `TDFXDisableSLI()` in `tdfx_sli.c` lines 17-72.
