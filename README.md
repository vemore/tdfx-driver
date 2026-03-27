# tdfx -- Linux DRM driver with dual VSA-100 SLI support

Extended Linux kernel module for the **3DFX Voodoo 5 5500** graphics card, adding Scan Line Interleave (SLI) support for both VSA-100 chips.

The original upstream `tdfx` DRM driver only uses one VSA-100, leaving half the hardware idle. This modified driver detects and programs both chips for up to 2x rendering throughput.

## Hardware

| Card | Chips | SLI support |
|------|-------|-------------|
| Voodoo Banshee | 1 (non-VSA) | N/A |
| Voodoo 3 | 1 (non-VSA) | N/A |
| Voodoo 4 4500 | 1 VSA-100 | single-chip only |
| **Voodoo 5 5500** | **2 VSA-100** | **scanline interleave** |
| Voodoo 5 6000 | 4 VSA-100 | not yet supported |

## How it works

The two VSA-100 chips appear as a PCI multi-function device (same bus/device, functions 0 and 1). The driver:

1. Detects the slave chip via `pci_get_slot()` on function 1
2. Maps MMIO registers (BAR0, 32 MB) for each chip
3. Configures PCI snoop registers so the slave monitors the master's writes
4. Programs the `sliCtrl` register on each chip with scanline ownership masks
5. Configures the video compositing muxes so the master DAC composites the final image

In scanline interleave mode, each chip renders alternating bands of scanlines. The hardware DAC on the master chip composites both chips' output -- no software compositing is needed.

## Building

### Requirements

- Linux kernel 5.4 to 5.18 with `CONFIG_DRM_LEGACY=y`
- Kernel headers for your running kernel
- GCC, make

### On the target machine (Debian stable)

```bash
sudo apt install build-essential linux-headers-$(uname -r)
make
sudo insmod tdfx.ko
```

### Cross-compile with Docker (Debian 11)

```bash
docker build -t tdfx-build .
docker run --rm tdfx-build cat /build/tdfx.ko > tdfx.ko
```

Note: the Debian 11 default kernel does not enable `CONFIG_DRM_LEGACY`, so modpost will emit warnings about undefined `drm_legacy_*` symbols. These resolve at load time on a kernel built with `CONFIG_DRM_LEGACY=y`.

## Installation

### Manual

```bash
make
sudo insmod tdfx.ko          # load with SLI enabled (default)
sudo insmod tdfx.ko enable_sli=0   # load without SLI
sudo rmmod tdfx               # unload
```

### DKMS

```bash
sudo cp -r . /usr/src/tdfx-2.0.0
sudo dkms add -m tdfx -v 2.0.0
sudo dkms build -m tdfx -v 2.0.0
sudo dkms install -m tdfx -v 2.0.0
```

### Blacklisting the in-tree driver

If the original `tdfx` module is installed, blacklist it:

```bash
echo "blacklist tdfx" | sudo tee /etc/modprobe.d/tdfx-blacklist.conf
sudo rmmod tdfx 2>/dev/null
```

## Module parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `enable_sli` | bool | `true` | Enable SLI on dual VSA-100 cards |

## Verifying

After loading, check `dmesg`:

```
tdfx 0000:00:0d.0: chip 0: MMIO at 0xe0000000 (len 0x2000000)
tdfx 0000:00:0d.0: chip 1: MMIO at 0xe2000000 (len 0x2000000)
tdfx 0000:00:0d.0: dual VSA-100 detected (Voodoo 5 5500)
tdfx 0000:00:0d.0: SLI enabled: 16-line interleave, 2 chips
```

## Testing

Two validation scripts are provided:

```bash
./tests/validate_build.sh       # build, checkpatch, sparse, cppcheck, symbols
sudo ./tests/validate_module.sh  # hardware detection, module load/unload, SLI test
```

See [docs/phase4_validation_guide.md](docs/phase4_validation_guide.md) for the complete manual validation procedure.

## Project structure

```
tdfx_drv.c          Main DRM driver (PCI probe, load/unload, SLI init)
tdfx_drv.h          Data structures, MMIO helpers, function prototypes
tdfx_regs.h         VSA-100 register definitions (ported from DDX tdfxdefs.h)
tdfx_sli.c          SLI implementation (chip detection, enable, disable)
Makefile             Out-of-tree Kbuild
Dockerfile           Debian 11 build environment
dkms.conf            DKMS configuration
include/uapi/drm/
  tdfx_drm.h         UAPI header (unchanged from upstream)
tests/
  validate_build.sh   Build validation script
  validate_module.sh  Module loading validation script
docs/
  source_analysis.md         Original driver analysis
  modification_points.md     Where dual-chip code was added
  phase4_validation_guide.md Build and test validation guide
  research/                  VSA-100 hardware research
```

## Technical references

- [3DFX technical documents archive](https://3dfx.retropc.se/reference.html)
- [VSA-100 chip specs](https://theretroweb.com/chips/3962)
- [sezero/glide](https://github.com/sezero/glide) -- Glide 3.x with SLI code paths (primary reference for register programming)
- [xf86-video-tdfx](https://cgit.freedesktop.org/xorg/driver/xf86-video-tdfx/) -- Xorg DDX driver with `TDFXSetupSLI()` / `TDFXDisableSLI()` (ported to this kernel driver)
- [kjliew/qemu-3dfx](https://github.com/kjliew/qemu-3dfx) -- QEMU with 3DFX emulation (alternative test environment)

## Kernel compatibility

| Kernel | Status |
|--------|--------|
| 5.4.x -- 5.18.x | Supported (`DRIVER_LEGACY` + `drm_legacy_*` APIs available) |
| 5.19.x -- 6.1.x | May work (`.load`/`.unload` callbacks being removed) |
| 6.2+ | Not supported (`drm_legacy_*` removed from mainline) |

## License

GPL-2.0-only. Original driver copyright Precision Insight / VA Linux Systems. SLI code ported from the xf86-video-tdfx DDX driver.
