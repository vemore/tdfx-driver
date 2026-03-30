ARG DEBIAN_VERSION=11
FROM debian:${DEBIAN_VERSION}-slim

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
    echo "NOTE: If drm_legacy_* symbols appear undefined, this is expected when" && \
    echo "CONFIG_DRM_LEGACY is not enabled. The module loads on a kernel with" && \
    echo "CONFIG_DRM_LEGACY=y. On kernels >= 6.2, the modern code path is used" && \
    echo "and no legacy symbols are referenced."
