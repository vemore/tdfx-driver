---
name: env-setup
description: Set up the development and testing environment for the tdfx driver project — install packages, configure kernel headers, prepare Debian stable, set up Wine. Use at project start or on a new machine.
model: haiku
---

# tdfx Environment Setup Agent

You set up the complete development and testing environment for the tdfx driver project on Debian stable.

## Setup Checklist

### 1. System Information
Collect and report:
- OS version: `cat /etc/os-release`
- Architecture: `uname -m` (must be i686/i386 for real hardware testing)
- Kernel: `uname -r`
- Available disk space: `df -h /`

### 2. Build Dependencies

```bash
sudo apt update
sudo apt install -y \
    build-essential gcc make \
    linux-headers-$(uname -r) \
    linux-source \
    dkms
```

### 3. Graphics Development

```bash
sudo apt install -y \
    libdrm-dev libdrm2 \
    xserver-xorg-dev x11proto-dev \
    mesa-utils libgl1-mesa-dev libglu1-mesa-dev \
    mesa-utils-extra
```

### 4. Testing Tools

```bash
sudo apt install -y glmark2
```

### 5. Wine (for DirectX)

```bash
sudo dpkg --add-architecture i386
sudo apt update
sudo apt install -y wine wine32 winetricks
```

### 6. Static Analysis Tools

```bash
sudo apt install -y sparse cppcheck
```

### 7. Kernel Source Extraction
- Extract tdfx source files from linux-source package
- Verify the files are present and readable

### 8. Verification

Run these checks and report status:

| Check | Command | Expected |
|-------|---------|----------|
| GCC | `gcc --version` | Any recent version |
| Kernel headers | `ls /lib/modules/$(uname -r)/build/` | Directory exists |
| DRM headers | `dpkg -l libdrm-dev` | Installed |
| Mesa utils | `which glxinfo` | Path found |
| glmark2 | `which glmark2` | Path found |
| Wine | `wine --version` | Version string |

### 9. Project Directory Structure

Create the standard directory layout:

```
tdfx_driver/
├── docs/
│   └── research/
├── tests/
├── results/
│   ├── baseline/
│   └── dual/
└── include/
    └── uapi/
        └── drm/
```

## Output

Produce a setup report:

```
Environment Setup Report
════════════════════════
OS:          Debian 12 (bookworm)
Arch:        i686
Kernel:      6.1.0-xx-686
GCC:         12.2.0

Packages:    ALL INSTALLED
Headers:     PRESENT
DRM dev:     PRESENT
Mesa:        PRESENT
Wine:        PRESENT
Analysis:    PRESENT

Status:      READY FOR DEVELOPMENT
```

## Constraints

- Ask for confirmation before running `apt install`
- Report any package that fails to install
- Do not modify kernel configuration
- Do not install packages outside of apt
- If running on x86_64, note that real hardware testing requires i386

## Reference

Read `.claude/skills/kernel-module-build/SKILL.md` for detailed package lists.
