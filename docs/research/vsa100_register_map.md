# VSA-100 Register Map

## Sources
- **Primary**: `refs/glide/glide3x/h5/incsrc/h3regs.h` (struct layout)
- **Bit definitions**: `refs/glide/glide3x/h5/incsrc/h3defs.h`
- **DDX defines**: `refs/xf86-video-tdfx/src/tdfxdefs.h`
- **Skill knowledge**: tdfx-vsa100-driver skill (cross-referenced below)

## MMIO Address Space Layout (BAR 0 = memBaseAddr0)

Each VSA-100 chip maps 32MB of MMIO address space via BAR 0. The space is divided:

| Region         | Offset Range        | Size  | Description                          |
|----------------|---------------------|-------|--------------------------------------|
| IO Registers   | `0x000000-0x07FFFF` | 512KB | Init/DAC/PLL/Video/VGA regs          |
| CMD/AGP        | `0x080000-0x0FFFFF` | 512KB | AGP engine, command FIFOs            |
| 2D Engine      | `0x100000-0x1FFFFF` | 1MB   | 2D blitter/drawing registers         |
| 3D Engine      | `0x200000-0x3FFFFF` | 2MB   | 3D rendering registers               |
| 3D Alt Map     | `0x400000-0x5FFFFF` | 2MB   | Alternate 3D register mapping        |
| Texture        | `0x600000-0x7FFFFF` | 2MB   | Texture download port                |
| YUV            | `0x800000-0xBFFFFF` | 4MB   | YUV planar frame buffer access       |
| 3D LFB         | `0x1000000-0x1FFFFFF`| 16MB | Linear frame buffer (3D tiled)       |

Source: `h3defs.h` lines 2092-2102:
```c
#define SST_IO_OFFSET           0x000000
#define SST_CMDAGP_OFFSET       0x080000
#define SST_2D_OFFSET           0x100000
#define SST_3D_OFFSET           0x200000
#define SST_LFB_OFFSET          0x1000000
```

BAR 1 (`memBaseAddr1`) provides the raw (untiled) LFB access.

---

## IO Register Block (offset 0x000000)

These registers are at the base of BAR 0. The struct `SstIORegs` in h3regs.h
defines the layout. Each register is 4 bytes (FxU32).

### Init Registers

| Register              | Offset | R/W | Description                                |
|-----------------------|--------|-----|--------------------------------------------|
| `status`              | 0x000  | R   | Aliased status register                    |
| `pciInit0`            | 0x004  | R/W | PCI init configuration                     |
| `sipMonitor`          | 0x008  | R   | SIP monitor                                |
| `lfbMemoryConfig`     | 0x00C  | R/W | LFB memory tiling config access control    |
| `miscInit0`           | 0x010  | R/W | Miscellaneous init register 0              |
| `miscInit1`           | 0x014  | R/W | Miscellaneous init register 1              |
| `dramInit0`           | 0x018  | R/W | DRAM timing register 0                     |
| `dramInit1`           | 0x01C  | R/W | DRAM timing register 1                     |
| `agpInit`             | 0x020  | R/W | AGP initialization                         |
| `tmuGbeInit`          | 0x024  | R/W | TMU/GBE init (includes AA clock settings)  |
| `vgaInit0`            | 0x028  | R/W | VGA initialization 0                       |
| `vgaInit1`            | 0x02C  | R/W | VGA initialization 1                       |
| `dramCommand`         | 0x030  | W   | DRAM command register                      |
| `dramData`            | 0x034  | R/W | DRAM data register                         |
| `strapInfo`           | 0x038  | R   | Board strap/configuration info             |
| `vidTvOutBlankVCount` | 0x03C  | R/W | TV-out blanking V count                    |

### PLL Registers

| Register    | Offset | R/W | Description              |
|-------------|--------|-----|--------------------------|
| `pllCtrl0`  | 0x040  | R/W | PLL control 0            |
| `pllCtrl1`  | 0x044  | R/W | PLL control 1            |
| `pllCtrl2`  | 0x048  | R/W | PLL control 2            |

### DAC Registers

| Register    | Offset | R/W | Description              |
|-------------|--------|-----|--------------------------|
| `dacMode`   | 0x04C  | R/W | DAC mode control         |
| `dacAddr`   | 0x050  | R/W | DAC address register     |
| `dacData`   | 0x054  | R/W | DAC data register        |

### Video Registers I

| Register                     | Offset | R/W | Description                        |
|------------------------------|--------|-----|------------------------------------|
| `vidMaxRGBDelta`             | 0x058  | R/W | Max RGB delta for filtering        |
| `vidProcCfg`                 | 0x05C  | R/W | Video processor configuration      |
| `hwCurPatAddr`               | 0x060  | R/W | Hardware cursor pattern address    |
| `hwCurLoc`                   | 0x064  | R/W | Hardware cursor location           |
| `hwCurC0`                    | 0x068  | R/W | Hardware cursor color 0            |
| `hwCurC1`                    | 0x06C  | R/W | Hardware cursor color 1            |
| `vidInFormat`                | 0x070  | R/W | Video input format                 |
| `vidTvOutBlankHCount`        | 0x074  | R/W | TV-out blank H count               |
| `vidSerialParallelPort`      | 0x078  | R/W | Serial/parallel port (I2C, GPIO)   |
| `vidInXDecimDeltas`          | 0x07C  | R/W | Video input X decimation           |
| `vidInDecimInitErrs`         | 0x080  | R/W | Video input decimation init errors |
| `vidInYDecimDeltas`          | 0x084  | R/W | Video input Y decimation           |
| `vidPixelBufThold`           | 0x088  | R/W | Video pixel buffer threshold       |
| `vidChromaMin`               | 0x08C  | R/W | Chroma key minimum                 |
| `vidChromaMax`               | 0x090  | R/W | Chroma key maximum                 |
| `vidCurrentLine`             | 0x094  | R   | Current scanline being output      |
| `vidScreenSize`              | 0x098  | R/W | Screen dimensions                  |
| `vidOverlayStartCoords`      | 0x09C  | R/W | Overlay start coordinates          |
| `vidOverlayEndScreenCoord`   | 0x0A0  | R/W | Overlay end coordinates            |
| `vidOverlayDudx`             | 0x0A4  | R/W | Overlay horizontal scaling         |
| `vidOverlayDudxOffsetSrcWidth` | 0x0A8 | R/W | Overlay horiz scaling + src width |
| `vidOverlayDvdy`             | 0x0AC  | R/W | Overlay vertical scaling           |

### VGA Registers

| Register        | Offset Range    | Description                |
|-----------------|-----------------|----------------------------|
| `vgaRegister[]` | 0x0B0 - 0x0DC  | 12 VGA compatibility regs  |

### Video Registers II

| Register                     | Offset | R/W | Description                        |
|------------------------------|--------|-----|------------------------------------|
| `vidOverlayDvdyOffset`       | 0x0E0  | R/W | Overlay V scaling offset           |
| `vidDesktopStartAddr`        | 0x0E4  | R/W | Desktop framebuffer start address  |
| `vidDesktopOverlayStride`    | 0x0E8  | R/W | Desktop/overlay stride             |
| `vidInAddr0`                 | 0x0EC  | R/W | Video input address 0              |
| `vidInAddr1`                 | 0x0F0  | R/W | Video input address 1              |
| `vidInAddr2`                 | 0x0F4  | R/W | Video input address 2              |
| `vidInStride`                | 0x0F8  | R/W | Video input stride                 |
| `vidCurrOverlayStartAddr`    | 0x0FC  | R   | Current overlay start addr         |

---

## CMD/AGP Register Block (offset 0x080000)

### AGP Transfer Registers

| Register         | Relative Offset | Description                  |
|------------------|-----------------|------------------------------|
| `agpReqSize`     | 0x00            | AGP request size             |
| `hostAddrLow`    | 0x04            | Host address low 32 bits     |
| `hostAddrHigh`   | 0x08            | Host address high + stride   |
| `graphicsAddr`   | 0x0C            | Graphics address             |
| `graphicsStride` | 0x10            | Graphics stride              |
| `moveCMD`        | 0x14            | AGP move command             |

### Command FIFO 0

| Register        | Relative Offset | Description                  |
|-----------------|-----------------|------------------------------|
| `baseAddrL`     | 0x20            | FIFO base address (low)      |
| `baseSize`      | 0x24            | FIFO base size + enable bits |
| `bump`          | 0x28            | FIFO write bump              |
| `readPtrL`      | 0x2C            | FIFO read pointer (low)      |
| `readPtrH`      | 0x30            | FIFO read pointer (high)     |
| `aMin`          | 0x34            | Address minimum              |
| `aMax`          | 0x3C            | Address maximum              |
| `depth`         | 0x44            | FIFO depth (entries pending) |
| `holeCount`     | 0x48            | FIFO hole count              |

### Command FIFO 1

Same structure as FIFO 0, offset by 0x30 (starts at relative 0x50).

### FIFO Threshold and Misc

| Register         | Relative Offset | Description                  |
|------------------|-----------------|------------------------------|
| `cmdFifoThresh`  | 0x80            | FIFO fetch/highwater thresh  |
| `cmdHoleInit`    | 0x84            | Hole timeout configuration   |
| `yuvBaseAddr`    | 0xC0            | YUV base address             |
| `yuvStride`      | 0xC4            | YUV stride                   |

---

## 3D Register Block (offset 0x200000)

The 3D registers are defined by `struct sstregs` in h3regs.h.

### Core Status and Control

| Register          | 3D Offset | Absolute Offset | Description                  |
|-------------------|-----------|-----------------|------------------------------|
| `status`          | 0x000     | 0x200000        | Chip status (read-only)      |
| `intrCtrl`        | 0x004     | 0x200004        | Interrupt control            |

### Rendering State (selected key registers)

| Register          | 3D Offset | Description                                 |
|-------------------|-----------|---------------------------------------------|
| `fbzColorPath`    | 0x104     | Color path configuration                    |
| `fogMode`         | 0x108     | Fog mode                                    |
| `alphaMode`       | 0x10C     | Alpha test/blend mode                       |
| `fbzMode`         | 0x110     | Framebuffer and Z mode                      |
| `lfbMode`         | 0x114     | Linear framebuffer mode                     |
| `clipLeftRight`   | 0x118     | Clip rectangle left/right                   |
| `clipBottomTop`   | 0x11C     | Clip rectangle bottom/top                   |

### Command Registers

| Register          | 3D Offset | Description                                 |
|-------------------|-----------|---------------------------------------------|
| `nopCMD`          | 0x120     | Execute NOP command                         |
| `fastfillCMD`     | 0x124     | Execute fast fill command                   |
| `swapbufferCMD`   | 0x128     | Execute swap buffer command                 |
| `fogColor`        | 0x12C     | Fog color (8)888                            |

### Render Mode and SLI Registers (VSA-100 / Napalm specific)

| Register          | 3D Offset | Absolute Offset | Description                  |
|-------------------|-----------|-----------------|------------------------------|
| `renderMode`      | 0x200     | 0x200200        | 32bpp/1555 mode select       |
| `stencilMode`     | 0x204     | 0x200204        | Stencil buffer mode          |
| `stencilOp`       | 0x208     | 0x200208        | Stencil operations           |
| **`sliCtrl`**     | 0x20C     | 0x20020C        | **SLI control register**     |
| **`aaCtrl`**      | 0x210     | 0x200210        | **Anti-aliasing control**    |
| **`chipMask`**    | 0x214     | 0x200214        | **Chip selection mask**      |
| `leftDesktopBuf`  | 0x218     | 0x200218        | Left desktop buffer          |
| `swapBufferPend`  | 0x24C     | 0x20024C        | Swap buffer pending count    |
| `fbiSwapHistory`  | 0x258     | 0x200258        | Swap history                 |

**IMPORTANT CORRECTION**: The skill knowledge lists sliCtrl at 0x200 and sliAACtrl at 0x204.
The actual offsets from h3regs.h struct layout are **0x20C** and **0x210** respectively
(relative to 3D block at 0x200000). The DDX driver confirms this:
```c
#define SST_3D_SLICTRL    SST_3D_OFFSET+0x20C   /* = 0x20020C */
#define SST_3D_AACTRL     SST_3D_OFFSET+0x210   /* = 0x200210 */
```

---

## Key Register Bit Definitions

### status (0x200000) -- Read Only

| Bits   | Name               | Description                              |
|--------|--------------------|------------------------------------------|
| [4:0]  | `PCIFIFO_FREE`     | PCI FIFO free entries (5 bits)           |
| [5]    | `PCIFIFO_BUSY`     | PCI FIFO is busy                         |
| [6]    | `VRETRACE`         | Vertical retrace active                  |
| [7]    | `FBI_BUSY`         | FBI (framebuffer interface) busy         |
| [8]    | `TMU_BUSY`         | Texture mapping unit busy                |
| [9]    | `BUSY`             | Overall chip busy                        |
| [10]   | `GUI_BUSY`         | 2D GUI engine busy                       |
| [11]   | `CMD0_BUSY`        | Command FIFO 0 busy                      |
| [12]   | `CMD1_BUSY`        | Command FIFO 1 busy                      |
| [30:28]| `SWAPBUFPENDING`   | Number of pending buffer swaps           |
| [31]   | `PCIINTERRUPTED`   | PCI interrupt pending                    |

### sliCtrl (3D offset 0x20C)

| Bits    | Name                 | Description                            |
|---------|----------------------|----------------------------------------|
| [7:0]   | `RENDER_MASK`        | Render ownership mask                  |
| [15:8]  | `COMPARE_MASK`       | Compare value for this chip            |
| [23:16] | `SCAN_MASK`          | Scanline mask (band height - 1)        |
| [25:24] | `LOG2_CHIP_COUNT`    | Log2 of number of SLI chips            |
| [26]    | `SLI_ENABLE`         | Enable SLI mode                        |

**How SLI ownership works**:
A chip renders a scanline if: `(scanline & SCAN_MASK & RENDER_MASK) == COMPARE_MASK`

For 2-chip scanline interleave with band height 1:
- `SCAN_MASK = 0` (not used), but with `RENDER_MASK = 1, SCAN_MASK = 0`:
  - Actually for band height = 1 (sliLinesLog2 = 0): `RENDER_MASK = (2/1 - 1) << 0 = 1`, `SCAN_MASK = (1 << 0) - 1 = 0`

For 2-chip SLI with band height 16 (sliLinesLog2 = 4):
- `RENDER_MASK = 1 << 4 = 0x10`
- `SCAN_MASK = (1 << 4) - 1 = 0x0F`
- Chip 0: `COMPARE_MASK = 0 << 4 = 0x00`
- Chip 1: `COMPARE_MASK = 1 << 4 = 0x10`

### aaCtrl (3D offset 0x210)

| Bits     | Name                    | Description                        |
|----------|-------------------------|------------------------------------|
| [6:0]    | `PRIMARY_X_OFFSET`      | Primary buffer X jitter (3.4 fmt)  |
| [13:7]   | `PRIMARY_Y_OFFSET`      | Primary buffer Y jitter (3.4 fmt)  |
| [20:14]  | `SECONDARY_X_OFFSET`    | Secondary buffer X jitter          |
| [27:21]  | `SECONDARY_Y_OFFSET`    | Secondary buffer Y jitter          |
| [28]     | `AA_ENABLE`             | Enable anti-aliasing               |
| [30]     | `AA_DISABLE_FIRST`      | Disable first sample (debug)       |

### chipMask (3D offset 0x214)

| Bits     | Name                    | Description                        |
|----------|-------------------------|------------------------------------|
| [0]      | `CHIP_0_ENABLE`         | Enable writes to chip 0            |
| [1]      | `CHIP_1_ENABLE`         | Enable writes to chip 1            |
| [2]      | `CHIP_2_ENABLE`         | Enable writes to chip 2            |
| [3]      | `CHIP_3_ENABLE`         | Enable writes to chip 3            |
| [31:0]   | `ALL_CHIPS`             | 0xFFFFFFFF = all chips enabled     |

The chipMask register is used by the command FIFO broadcast mechanism. When writing
commands via FIFO, the chipMask determines which chips execute the command.

### miscInit0 (IO offset 0x010)

| Bit(s) | Name                       | Description                          |
|--------|----------------------------|--------------------------------------|
| [0]    | `GRX_RESET`                | Graphics reset                       |
| [1]    | `FBI_FIFO_RESET`           | FBI FIFO reset                       |
| [2]    | `REGISTER_BYTE_SWIZZLE_EN` | Register byte swizzle enable         |
| [3]    | `REGISTER_WORD_SWIZZLE_EN` | Register word swizzle enable         |
| [4]    | `VIDEO_RESET`              | Video reset                          |
| [5]    | `2D_RESET`                 | 2D engine reset                      |
| [6]    | `MEMORY_TIMING_RESET`      | Memory timing reset                  |
| [7]    | `VGA_TIMING_RESET`         | VGA timing reset                     |
| [29:18]| `YORIGIN_TOP`              | Y origin for top-of-screen           |
| [30]   | `RAWLFB_BYTE_SWIZZLE_EN`   | Raw LFB byte swizzle enable          |
| [31]   | `RAWLFB_WORD_SWIZZLE_EN`   | Raw LFB word swizzle enable          |

### miscInit1 (IO offset 0x014)

| Bit(s) | Name                       | Description                          |
|--------|----------------------------|--------------------------------------|
| [0]    | `INVERT_CLUT_ADDRESS`      | Invert CLUT address                  |
| [2:1]  | `TRI_MODE`                 | Triangle mode                        |
| [3]    | `WRITE_SUBSYSTEM`          | Write subsystem enable               |
| [4]    | `ENABLE_ROM_WRITES`        | Enable ROM writes                    |
| [5]    | `ALT_REGMAPPING`           | Alternate register mapping           |
| [6]    | `DISABLE_TEXTURE`          | Disable texture unit                 |
| [7]    | `POWERDOWN_CLUT`           | Power down CLUT                      |
| [8]    | `POWERDOWN_DAC`            | Power down DAC                       |
| [9]    | `POWERDOWN_VID_PLL`        | Power down video PLL                 |
| [10]   | `POWERDOWN_GRX_PLL`        | Power down graphics PLL              |
| [11]   | `POWERDOWN_MEM_PLL`        | Power down memory PLL                |
| [14:12]| `BLOCK_WRITE_THRESH`       | Block write threshold                |
| [15]   | `DISABLE_2D_BLOCK_WRITE`   | Disable 2D block writes              |
| [19]   | `CMDSTREAM_RESET`          | Command stream reset                 |

### swapbufferCMD (3D offset 0x128)

| Bit(s) | Name                       | Description                          |
|--------|----------------------------|--------------------------------------|
| [0]    | `SWAP_EN_WAIT_ON_VSYNC`    | Wait for vsync before swap           |
| [8:1]  | `SWAP_BUFFER_INTERVAL`     | Swap interval (frames to wait)       |
| [9]    | `SWAP_DONT_SWAP`           | Don't actually swap (NOP)            |
| [10]   | `SWAP_DESKTOP_EN`          | Swap affects desktop buffer          |

### Command FIFO baseSize

| Bit(s) | Name                | Description                              |
|--------|---------------------|------------------------------------------|
| [3:0]  | `BASESIZE`          | Log2 of FIFO size in pages               |
| [8]    | `CMDFIFOEN`         | Command FIFO enable                      |
| [9]    | `CMDFIFOAGP`        | Command FIFO uses AGP memory             |
| [10]   | `HOLECNTDISABLE`    | Disable hole count tracking              |

---

## PCI Configuration Space Registers (Extended, Napalm-specific)

These are accessed via PCI config cycles, not MMIO. They are critical for SLI setup.

| Register                  | PCI Offset | Description                              |
|---------------------------|------------|------------------------------------------|
| `deviceID_vendorID`       | 0x00       | Device ID (high 16) / Vendor ID (low 16) |
| `status_command`          | 0x04       | PCI status and command                    |
| `memBaseAddr0`            | 0x10       | BAR 0: MMIO registers (32MB per chip)    |
| `memBaseAddr1`            | 0x14       | BAR 1: Raw LFB access                    |
| `ioBaseAddr`              | 0x18       | BAR 2: I/O base address                  |
| `cfgInitEnable_FabID`     | 0x40       | Init enable / Fab ID                      |
| `cfgPciDecode`            | 0x48       | PCI decode size control                   |
| `cfgStatus`               | 0x4C       | Aliased status register via config space  |
| `cfgVideoCtrl0`           | 0x80       | Enhanced video control 0                  |
| `cfgVideoCtrl1`           | 0x84       | Enhanced video control 1 (SLI masks)      |
| `cfgVideoCtrl2`           | 0x88       | Enhanced video control 2 (AA FIFO masks)  |
| `cfgSliLfbCtrl`           | 0x8C       | SLI LFB access control                    |
| `cfgAADepthBufferAperture`| 0x90       | AA depth buffer aperture                  |
| `cfgAALfbCtrl`            | 0x94       | AA LFB access control                     |
| `cfgSliAAMisc`            | 0xAC       | SLI/AA miscellaneous control              |

---

## Cross-reference with Skill Knowledge

| Skill Value  | Actual Source Value | Source File     | Notes                        |
|-------------|---------------------|-----------------|------------------------------|
| status=0x000| 0x000 (3D block)    | h3regs.h        | CONFIRMED                    |
| intrCtrl=0x004| 0x004 (3D block)  | h3regs.h        | CONFIRMED                    |
| vRetrace=0x008| N/A               | h3regs.h        | vRetrace not in 3D struct; vidCurrentLine is at IO+0x094 |
| cmdFifoBase=0x1e0| 0x20 (CMD block)| h3regs.h       | DIFFERENT: relative to CMD block at 0x080000, so absolute = 0x080020 |
| cmdFifoDepth=0x1ec| 0x44 (CMD block)| h3regs.h      | DIFFERENT: absolute = 0x080044 |
| cmdFifoHoles=0x1f0| 0x48 (CMD block)| h3regs.h      | DIFFERENT: absolute = 0x080048 |
| sliCtrl=0x200| 0x20C (3D block)   | h3regs.h/DDX    | DIFFERENT: absolute = 0x20020C |
| sliAACtrl=0x204| 0x210 (3D block) | h3regs.h/DDX    | DIFFERENT: absolute = 0x200210 |
| miscInit0=0x210| 0x010 (IO block) | h3regs.h/DDX    | DIFFERENT: absolute = 0x000010 |
| miscInit1=0x214| 0x014 (IO block) | h3regs.h/DDX    | DIFFERENT: absolute = 0x000014 |

**CRITICAL**: The skill knowledge register offsets are INCORRECT. They appear to be
simplified/flattened values. The actual hardware uses block-relative offsets within the
32MB BAR 0 address space. When implementing the kernel driver, use the actual offsets
from Glide source and DDX defines.
