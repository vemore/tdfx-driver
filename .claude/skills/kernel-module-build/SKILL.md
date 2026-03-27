---
name: kernel-module-build
description: Building Linux kernel modules out-of-tree, DKMS, Debian setup, module management for the tdfx driver. Triggers on "kernel module build", "Kbuild", "DKMS", "insmod", "modprobe", "external module", "out-of-tree", "kernel headers".
---

# Kernel Module Build System for tdfx

Expert knowledge for building, installing, and managing the tdfx driver as an external kernel module.

## Out-of-Tree Module Build (Kbuild)

### Complete Makefile

```makefile
# Makefile for out-of-tree tdfx DRM driver
#
# Usage:
#   make                    — build the module
#   make clean              — clean build artifacts
#   make install            — install to /lib/modules/
#   make check              — run checkpatch.pl
#   make sparse             — run sparse static analysis
#
KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

# Module definition
obj-m := tdfx.o

# Multi-file module: list all source files (without .c extension)
tdfx-y := tdfx_drv.o

# Add SLI support file for dual VSA-100
tdfx-y += tdfx_sli.o

# Compiler flags
ccflags-y := -I$(src)/include
ccflags-y += -DTDFX_DUAL_VSA100

# Debug build (uncomment for development)
# ccflags-y += -DDEBUG -g

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install:
	$(MAKE) -C $(KDIR) M=$(PWD) modules_install
	depmod -a

# Coding style check
check:
	$(KDIR)/scripts/checkpatch.pl --no-tree -f $(src)/*.c $(src)/*.h

# Sparse static analysis
sparse:
	$(MAKE) -C $(KDIR) M=$(PWD) C=2 modules

.PHONY: all clean install check sparse
```

### Directory Structure

```
tdfx_driver/
├── Makefile              # Out-of-tree Kbuild Makefile
├── tdfx_drv.c            # Main DRM driver (from kernel tree, modified)
├── tdfx_drv.h            # Driver private header (from kernel tree, modified)
├── tdfx_sli.c            # NEW: SLI/dual VSA-100 support
├── tdfx_sli.h            # NEW: SLI definitions and prototypes
├── include/
│   └── uapi/
│       └── drm/
│           └── tdfx_drm.h  # Userspace IOCTL definitions
├── dkms.conf             # DKMS configuration
├── spec.md               # Project specification
└── tests/
    ├── test_glxinfo.sh
    ├── test_glxgears.sh
    └── ...
```

## Extracting tdfx Source from Kernel

### Locate and Copy Source Files

```bash
#!/bin/bash
# extract_tdfx_source.sh — Extract tdfx driver from kernel source

KERNEL_VERSION="${1:-$(uname -r)}"
KERNEL_SRC="/usr/src/linux-headers-${KERNEL_VERSION}"

# Alternative: download kernel source
# apt source linux-image-$(uname -r)

# tdfx DRM driver files in kernel tree
TDFX_DRM_DIR="drivers/gpu/drm/tdfx"
TDFX_UAPI="include/uapi/drm/tdfx_drm.h"

echo "Extracting tdfx source for kernel ${KERNEL_VERSION}..."

# Check if full source is available
if [ -d "/usr/src/linux-source-*" ]; then
    SRC_DIR=$(ls -d /usr/src/linux-source-* | head -1)
    # May be a tarball
    if [ -f "$SRC_DIR/linux-source-*.tar.*" ]; then
        tar xf "$SRC_DIR"/linux-source-*.tar.* \
            --wildcards "*/drivers/gpu/drm/tdfx/*" \
            --wildcards "*/include/uapi/drm/tdfx_drm.h"
    fi
fi

echo "Files needed:"
echo "  - tdfx_drv.c  (main driver)"
echo "  - tdfx_drv.h  (private header)"
echo "  - tdfx_drm.h  (UAPI header)"
```

### Adapting In-Tree to Out-of-Tree

Key changes when converting from in-tree Kbuild to external module:

```c
/* In-tree include paths use relative paths:
 *   #include <drm/drm_drv.h>
 * These work unchanged for external modules as long as
 * kernel headers are installed.
 */

/* Module metadata — add to the main .c file */
MODULE_AUTHOR("3DFX Interactive / tdfx dual-VSA100 project");
MODULE_DESCRIPTION("DRM driver for 3DFX Voodoo cards with SLI support");
MODULE_LICENSE("GPL");
MODULE_VERSION("2.0.0");
```

## Debian Stable Environment Setup

### Required Packages

```bash
#!/bin/bash
# setup_debian.sh — Install all build and test dependencies

sudo apt update

# --- Build essentials ---
sudo apt install -y \
    build-essential \
    gcc \
    make \
    linux-headers-$(uname -r) \
    linux-source

# --- DRM/graphics development ---
sudo apt install -y \
    libdrm-dev \
    libdrm2 \
    xserver-xorg-dev \
    x11proto-dev

# --- Mesa (OpenGL) ---
sudo apt install -y \
    mesa-utils \
    libgl1-mesa-dev \
    libglu1-mesa-dev \
    libglx-mesa0

# --- Testing tools ---
sudo apt install -y \
    glmark2 \
    mesa-utils-extra

# --- Wine (DirectX testing) ---
sudo dpkg --add-architecture i386
sudo apt update
sudo apt install -y \
    wine \
    wine32 \
    winetricks

# --- DKMS ---
sudo apt install -y dkms

# --- Static analysis ---
sudo apt install -y \
    sparse \
    cppcheck

# --- 32-bit specific (if building for i386) ---
# sudo apt install -y gcc-multilib

echo "Build environment ready."
echo "Kernel: $(uname -r)"
echo "GCC: $(gcc --version | head -1)"
```

## DKMS Integration

### dkms.conf

```ini
# /usr/src/tdfx-2.0.0/dkms.conf
PACKAGE_NAME="tdfx"
PACKAGE_VERSION="2.0.0"
BUILT_MODULE_NAME[0]="tdfx"
DEST_MODULE_LOCATION[0]="/updates/dkms"
AUTOINSTALL="yes"

# Build configuration
MAKE[0]="make -C ${kernel_source_dir} M=${dkms_tree}/${PACKAGE_NAME}/${PACKAGE_VERSION}/build modules"
CLEAN="make -C ${kernel_source_dir} M=${dkms_tree}/${PACKAGE_NAME}/${PACKAGE_VERSION}/build clean"
```

### DKMS Workflow

```bash
#!/bin/bash
# dkms_install.sh — Install tdfx via DKMS

VERSION="2.0.0"
MODULE="tdfx"
SRC_DIR="/usr/src/${MODULE}-${VERSION}"

# Copy source to DKMS directory
sudo mkdir -p "$SRC_DIR"
sudo cp -r ./*.c ./*.h ./Makefile ./dkms.conf "$SRC_DIR/"
sudo cp -r ./include "$SRC_DIR/" 2>/dev/null

# Register with DKMS
sudo dkms add -m "$MODULE" -v "$VERSION"

# Build
sudo dkms build -m "$MODULE" -v "$VERSION"

# Install
sudo dkms install -m "$MODULE" -v "$VERSION"

# Verify
dkms status | grep "$MODULE"
modinfo "$MODULE"
```

## Module Loading and Management

### Blacklist In-Tree tdfx

To use the modified module instead of the kernel's built-in:

```bash
# /etc/modprobe.d/tdfx-blacklist.conf
# Blacklist the in-tree tdfx module to use our modified version
blacklist tdfx

# Alternative: install override (loads our module instead)
# install tdfx /sbin/modprobe --ignore-install tdfx
```

### Loading the Module

```bash
#!/bin/bash
# load_tdfx.sh — Load the modified tdfx module

# Unload existing module if loaded
if lsmod | grep -q "^tdfx"; then
    echo "Unloading existing tdfx module..."
    sudo rmmod tdfx
fi

# Load the modified module
echo "Loading modified tdfx module..."
sudo insmod ./tdfx.ko enable_sli=1 sli_mode=0

# Verify
if lsmod | grep -q "^tdfx"; then
    echo "Module loaded successfully"
    modinfo tdfx | grep -E "^(filename|version|description|parm)"
    echo ""
    echo "=== dmesg output ==="
    dmesg | tail -20 | grep -i tdfx
else
    echo "FAILED to load module"
    echo "=== dmesg errors ==="
    dmesg | tail -10
fi
```

### Module Parameters at Runtime

```bash
# View current parameters
cat /sys/module/tdfx/parameters/enable_sli
cat /sys/module/tdfx/parameters/sli_mode

# Change at runtime (if writable — 0644 permission)
echo 1 | sudo tee /sys/module/tdfx/parameters/enable_sli
echo 0 | sudo tee /sys/module/tdfx/parameters/sli_mode
```

## Debugging

### Kernel Logging

```c
/* Use dev_*() macros for device-context logging */
dev_info(&pdev->dev, "tdfx: detected %d VSA-100 chips\n",
	 tdfx->num_chips);
dev_err(&pdev->dev, "tdfx: SLI sync timeout on chip %d\n",
	chip_id);
dev_dbg(&pdev->dev, "tdfx: FIFO depth = %u\n", depth);

/* For hot paths, use pr_debug() — compiled out unless DEBUG */
pr_debug("tdfx: cmd submit to chip %d, reg 0x%x\n",
	 chip_id, reg);
```

### Dynamic Debug

```bash
# Enable all tdfx debug messages at runtime
echo 'module tdfx +p' | sudo tee /sys/kernel/debug/dynamic_debug/control

# Enable for specific file
echo 'file tdfx_sli.c +p' | sudo tee /sys/kernel/debug/dynamic_debug/control

# Enable for specific function
echo 'func tdfx_sli_submit +p' | sudo tee /sys/kernel/debug/dynamic_debug/control

# Watch output
sudo dmesg -w | grep tdfx
```

### ftrace Function Tracing

```bash
# Trace all tdfx functions
echo 'tdfx_*' | sudo tee /sys/kernel/debug/tracing/set_ftrace_filter
echo function | sudo tee /sys/kernel/debug/tracing/current_tracer
echo 1 | sudo tee /sys/kernel/debug/tracing/tracing_on

# Run test, then read trace
cat /sys/kernel/debug/tracing/trace

# Disable
echo 0 | sudo tee /sys/kernel/debug/tracing/tracing_on
```

### perf Profiling

```bash
# Profile kernel functions during 3D rendering
sudo perf record -g -a --call-graph dwarf -- sleep 10 &
# Run glxgears or benchmark during those 10 seconds
glxgears &
wait

# Analyze
sudo perf report --call-graph --symbol-filter=tdfx
```

## Version Compatibility

### Kernel Version Guards

```c
#include <linux/version.h>

/* Handle API changes across kernel versions */

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 11, 0)
/* drm_legacy_pci_init() was removed in 5.11 */
static int tdfx_pci_probe(struct pci_dev *pdev,
			   const struct pci_device_id *id)
{
	struct drm_device *dev;
	int ret;

	dev = drm_dev_alloc(&tdfx_driver, &pdev->dev);
	if (IS_ERR(dev))
		return PTR_ERR(dev);

	ret = pci_enable_device(pdev);
	if (ret)
		goto err_free;

	dev->pdev = pdev;
	pci_set_drvdata(pdev, dev);

	ret = tdfx_driver_load(dev, 0);
	if (ret)
		goto err_disable;

	ret = drm_dev_register(dev, 0);
	if (ret)
		goto err_unload;

	return 0;

err_unload:
	tdfx_driver_unload(dev);
err_disable:
	pci_disable_device(pdev);
err_free:
	drm_dev_put(dev);
	return ret;
}
#else
/* Use legacy path for older kernels */
static int tdfx_pci_probe(struct pci_dev *pdev,
			   const struct pci_device_id *id)
{
	return drm_legacy_pci_init(&tdfx_driver, pdev, id);
}
#endif

/* devm_ioremap_resource() — available since 3.5 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(3, 5, 0)
#define devm_ioremap_resource(dev, res) \
	devm_ioremap(dev, (res)->start, resource_size(res))
#endif
```

## CI / Build Validation Script

```bash
#!/bin/bash
# build_check.sh — Validate module compiles and passes checks
set -e

echo "=== tdfx Module Build Validation ==="
echo "Kernel: $(uname -r)"
echo "GCC: $(gcc --version | head -1)"
echo ""

# 1. Clean build
echo "[1/5] Clean build..."
make clean
make 2>&1 | tee build.log

if [ ! -f tdfx.ko ]; then
    echo "FAIL: tdfx.ko not produced"
    exit 1
fi
echo "PASS: Module built successfully"
echo "  Size: $(stat -c%s tdfx.ko) bytes"
echo ""

# 2. Check for warnings
echo "[2/5] Checking for warnings..."
if grep -c "warning:" build.log; then
    echo "WARN: Build warnings detected"
else
    echo "PASS: No warnings"
fi
echo ""

# 3. Module info
echo "[3/5] Module info..."
modinfo tdfx.ko
echo ""

# 4. Sparse analysis (if available)
echo "[4/5] Sparse analysis..."
if command -v sparse &>/dev/null; then
    make sparse 2>&1 | tee sparse.log
    if grep -c "warning:" sparse.log; then
        echo "WARN: Sparse warnings detected"
    else
        echo "PASS: No sparse warnings"
    fi
else
    echo "SKIP: sparse not installed"
fi
echo ""

# 5. checkpatch (if kernel source available)
echo "[5/5] Coding style check..."
CHECKPATCH="/lib/modules/$(uname -r)/build/scripts/checkpatch.pl"
if [ -x "$CHECKPATCH" ]; then
    for f in *.c *.h; do
        [ -f "$f" ] || continue
        echo "  Checking $f..."
        "$CHECKPATCH" --no-tree -f "$f" 2>&1 | tail -3
    done
else
    echo "SKIP: checkpatch.pl not found"
fi

echo ""
echo "=== Build validation complete ==="
```
