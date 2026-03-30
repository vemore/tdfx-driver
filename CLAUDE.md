# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project overview

Out-of-tree Linux kernel module extending the `tdfx` DRM driver to support dual VSA-100 chips on the 3DFX Voodoo 5 5500. The upstream driver only uses one VSA-100; this adds Scan Line Interleave (SLI) to use both chips for up to 2x rendering throughput.

## Build commands

```bash
make                    # build the tdfx.ko module (requires kernel headers)
make clean              # remove build artifacts
make check              # run checkpatch.pl on source files
make sparse             # run sparse static analysis
make install            # install via modules_install
```

Cross-compile with Docker (Debian 11):
```bash
docker build -t tdfx-build .
docker run --rm tdfx-build cat /build/tdfx.ko > tdfx.ko
```

Target kernel: `KVER` and `KDIR` are overridable. Requires `CONFIG_DRM_LEGACY=y` in the kernel config. Supported kernels: 5.4.x through 5.18.x.

## Testing

```bash
./tests/validate_build.sh           # build, checkpatch, sparse, cppcheck, symbols
sudo ./tests/validate_module.sh     # hardware detection, module load/unload, SLI test
```

Module loading:
```bash
sudo insmod tdfx.ko                 # SLI enabled by default
sudo insmod tdfx.ko enable_sli=0    # disable SLI
sudo rmmod tdfx
```

Full testing requires real Voodoo 5 5500 hardware on 32-bit Debian stable. See `docs/phase4_validation_guide.md` for the complete procedure.

## Architecture

The module is composed of three source files compiled into a single `tdfx.ko`:

- **`tdfx_drv.c`** — PCI probe, DRM driver registration (`drm_legacy_pci_init`), load/unload callbacks. The `.load` callback allocates `tdfx_private`, calls chip detection, then enables SLI. Uses `DRIVER_LEGACY` feature flag with `drm_legacy_*` APIs.

- **`tdfx_sli.c`** — All SLI logic: chip detection via `pci_get_slot()` on function 1, MMIO BAR mapping with `devm_ioremap`, and the full SLI enable/disable sequence ported from the xf86-video-tdfx DDX driver (`TDFXSetupSLI`/`TDFXDisableSLI`). The enable sequence programs PCI config space registers (snoop, LFB ctrl, video compositing muxes) and MMIO registers (sliCtrl, pciInit0, tmugbeInit) on both chips.

- **`tdfx_drv.h`** — `tdfx_private` struct (holds per-chip state, SLI mutex, chip count), `tdfx_chip` struct (PCI dev, MMIO pointer, BAR info), MMIO read/write helpers, chip type enum.

- **`tdfx_regs.h`** — VSA-100 register offset definitions and bitmask constants. Ported from the DDX `tdfxdefs.h`. All register names use `TDFX_` prefix.

Key design: the two VSA-100 chips appear as PCI functions 0 (master) and 1 (slave) on the same bus/device. The slave's MMIO lifetime is bound to the master via `devm_ioremap`. SLI state is protected by `sli_mutex`.

## Reference material

- `refs/xf86-video-tdfx/` — DDX driver source (primary reference for SLI register programming)
- `refs/glide/` — Glide 3.x with SLI code paths
- `refs/MesaFX/` — Mesa Glide backend
- `docs/research/` — VSA-100 hardware research notes
- `docs/source_analysis.md` — Analysis of the original upstream driver
- `docs/modification_points.md` — Where dual-chip code was added

## Code style

Follow Linux kernel coding style. Use `checkpatch.pl` (`make check`) before submitting changes. All new register definitions go in `tdfx_regs.h` with `TDFX_` prefix. MMIO access must use the `tdfx_read`/`tdfx_write` helpers in `tdfx_drv.h`.
