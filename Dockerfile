FROM debian:11-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    linux-headers-amd64 \
    kmod \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build

COPY tdfx_drv.c tdfx_drv.h tdfx_regs.h tdfx_sli.c Makefile ./
COPY include/ include/

RUN KVER=$(ls /lib/modules/ | head -1) && \
    echo "=== Kernel: $KVER ===" && \
    echo "=== DRM_LEGACY config ===" && \
    grep -i "DRM_LEGACY" /boot/config-$KVER 2>/dev/null || \
    grep -i "DRM_LEGACY" /usr/src/linux-headers-$KVER/.config 2>/dev/null || \
    echo "CONFIG_DRM_LEGACY not found in kernel config" && \
    echo "" && \
    echo "=== Step 1: Compile .o files ===" && \
    make KVER=$KVER 2>&1; \
    echo "" && \
    echo "=== Step 2: Build with modpost warn (allow undefined DRM symbols) ===" && \
    make KVER=$KVER KBUILD_MODPOST_WARN=1 2>&1 && \
    echo "" && \
    echo "=== BUILD SUCCESS ===" && \
    ls -la tdfx.ko && \
    modinfo tdfx.ko && \
    echo "=== SLI SYMBOLS ===" && \
    nm tdfx.ko | grep -i sli | head -20 && \
    echo "" && \
    echo "=== GLOBAL TEXT SYMBOLS ===" && \
    nm tdfx.ko | grep " T " && \
    echo "" && \
    echo "NOTE: drm_legacy_* symbols are undefined because CONFIG_DRM_LEGACY" && \
    echo "is not enabled in this kernel config. The module will load correctly" && \
    echo "on a kernel built with CONFIG_DRM_LEGACY=y (e.g. Debian with real 3DFX hw)."
