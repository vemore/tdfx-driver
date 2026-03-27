#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
#
# validate_module.sh -- Module loading validation for tdfx dual VSA-100
#
# Run this on the target machine with real 3DFX Voodoo 5 5500 hardware.
# Must be run as root.
#
# Usage:
#   sudo ./tests/validate_module.sh
#

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SRC_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
RESULTS_DIR="$SRC_DIR/results/module_validation"
TIMESTAMP="$(date +%Y%m%d_%H%M%S)"
REPORT="$RESULTS_DIR/report_$TIMESTAMP.txt"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

pass_count=0
fail_count=0
warn_count=0

log() { echo "$1" | tee -a "$REPORT"; }
pass() { echo -e "${GREEN}[PASS]${NC} $1" | tee -a "$REPORT"; pass_count=$((pass_count + 1)); }
fail() { echo -e "${RED}[FAIL]${NC} $1" | tee -a "$REPORT"; fail_count=$((fail_count + 1)); }
warn() { echo -e "${YELLOW}[WARN]${NC} $1" | tee -a "$REPORT"; warn_count=$((warn_count + 1)); }

if [ "$(id -u)" -ne 0 ]; then
    echo "This script must be run as root."
    exit 1
fi

mkdir -p "$RESULTS_DIR"

log "tdfx Module Validation Report"
log "Date: $(date)"
log "Kernel: $(uname -r)"
log "================================================================"

# ---------------------------------------------------------------
# Step 1: Check for 3DFX hardware
# ---------------------------------------------------------------
log ""
log "Step 1: Hardware Detection"

LSPCI_OUT="$RESULTS_DIR/lspci_$TIMESTAMP.txt"
lspci -nn | grep -i "3dfx\|121a" > "$LSPCI_OUT" 2>&1 || true

CHIP_COUNT=$(wc -l < "$LSPCI_OUT")
if [ "$CHIP_COUNT" -ge 2 ]; then
    pass "Dual 3DFX chips detected ($CHIP_COUNT PCI functions)"
elif [ "$CHIP_COUNT" -eq 1 ]; then
    warn "Only 1 3DFX PCI function detected"
else
    fail "No 3DFX hardware detected"
fi

cat "$LSPCI_OUT" | tee -a "$REPORT"

# Detailed PCI info
for dev in $(lspci -nn | grep -i "121a" | awk '{print $1}'); do
    log ""
    log "PCI device $dev:"
    lspci -vvv -s "$dev" >> "$RESULTS_DIR/lspci_detail_$TIMESTAMP.txt" 2>&1
done

log "================================================================"

# ---------------------------------------------------------------
# Step 2: Unload existing tdfx if loaded
# ---------------------------------------------------------------
log ""
log "Step 2: Prepare Module Loading"

if lsmod | grep -q "^tdfx"; then
    log "  Removing existing tdfx module..."
    rmmod tdfx 2>&1 | tee -a "$REPORT" || true
    sleep 1
fi

if lsmod | grep -q "^tdfx"; then
    fail "Could not unload existing tdfx module"
else
    pass "No tdfx module loaded"
fi

log "================================================================"

# ---------------------------------------------------------------
# Step 3: Load the modified module
# ---------------------------------------------------------------
log ""
log "Step 3: Load Modified Module"

if [ ! -f "$SRC_DIR/tdfx.ko" ]; then
    fail "tdfx.ko not found. Run validate_build.sh first."
    exit 1
fi

# Clear dmesg ring buffer for clean capture
dmesg -c > /dev/null 2>&1

# Load module with SLI enabled
log "  Loading: insmod $SRC_DIR/tdfx.ko enable_sli=1"
if insmod "$SRC_DIR/tdfx.ko" enable_sli=1 2>&1 | tee -a "$REPORT"; then
    pass "Module loaded successfully"
else
    fail "Module loading FAILED"
    dmesg | tail -20 | tee -a "$REPORT"
    exit 1
fi

sleep 1

# Capture dmesg
DMESG_OUT="$RESULTS_DIR/dmesg_load_$TIMESTAMP.txt"
dmesg | grep -i "tdfx\|3dfx\|drm\|sli\|vsa" > "$DMESG_OUT" 2>&1 || true

log "  dmesg output:"
cat "$DMESG_OUT" | tee -a "$REPORT"

# Check for dual chip detection
if grep -qi "dual vsa-100" "$DMESG_OUT"; then
    pass "Dual VSA-100 detected in dmesg"
elif grep -qi "single" "$DMESG_OUT"; then
    warn "Single chip detected (expected dual for Voodoo 5 5500)"
fi

# Check for SLI enabled
if grep -qi "sli enabled" "$DMESG_OUT"; then
    pass "SLI enabled in dmesg"
else
    warn "SLI enabled message not found in dmesg"
fi

# Check for errors
if grep -qi "error\|fail\|bug\|oops\|panic" "$DMESG_OUT"; then
    fail "Errors found in dmesg during load"
    grep -i "error\|fail\|bug\|oops\|panic" "$DMESG_OUT" | tee -a "$REPORT"
fi

log "================================================================"

# ---------------------------------------------------------------
# Step 4: Verify module is loaded
# ---------------------------------------------------------------
log ""
log "Step 4: Module Status"

if lsmod | grep -q "^tdfx"; then
    pass "tdfx module is loaded"
    lsmod | grep "^tdfx" | tee -a "$REPORT"
else
    fail "tdfx module not found in lsmod"
fi

# Check for DRM device
if [ -e /dev/dri/card0 ]; then
    pass "DRM device /dev/dri/card0 exists"
else
    warn "DRM device /dev/dri/card0 not found"
fi

log "================================================================"

# ---------------------------------------------------------------
# Step 5: Test module with SLI disabled (parameter test)
# ---------------------------------------------------------------
log ""
log "Step 5: Module Parameter Test (enable_sli=0)"

rmmod tdfx 2>/dev/null || true
sleep 1
dmesg -c > /dev/null 2>&1

if insmod "$SRC_DIR/tdfx.ko" enable_sli=0 2>&1 | tee -a "$REPORT"; then
    pass "Module loaded with enable_sli=0"
    sleep 1
    DMESG_NOSLI="$RESULTS_DIR/dmesg_nosli_$TIMESTAMP.txt"
    dmesg | grep -i "tdfx\|sli" > "$DMESG_NOSLI" 2>&1 || true
    if grep -qi "sli disabled by module parameter" "$DMESG_NOSLI"; then
        pass "SLI correctly disabled by parameter"
    fi
    cat "$DMESG_NOSLI" | tee -a "$REPORT"
else
    fail "Module loading with enable_sli=0 FAILED"
fi

log "================================================================"

# ---------------------------------------------------------------
# Step 6: Unload test
# ---------------------------------------------------------------
log ""
log "Step 6: Module Unload"

dmesg -c > /dev/null 2>&1

if rmmod tdfx 2>&1 | tee -a "$REPORT"; then
    pass "Module unloaded successfully"
    sleep 1
    DMESG_UNLOAD="$RESULTS_DIR/dmesg_unload_$TIMESTAMP.txt"
    dmesg | grep -i "tdfx\|sli" > "$DMESG_UNLOAD" 2>&1 || true

    if grep -qi "error\|bug\|oops\|panic" "$DMESG_UNLOAD" 2>/dev/null; then
        fail "Errors found during unload"
        cat "$DMESG_UNLOAD" | tee -a "$REPORT"
    else
        pass "Clean unload (no errors in dmesg)"
    fi
else
    fail "Module unload FAILED"
fi

if ! lsmod | grep -q "^tdfx"; then
    pass "Module confirmed removed from lsmod"
else
    fail "Module still present after rmmod"
fi

log "================================================================"

# ---------------------------------------------------------------
# Summary
# ---------------------------------------------------------------
log ""
log "SUMMARY"
log "  Passed:   $pass_count"
log "  Warnings: $warn_count"
log "  Failed:   $fail_count"
log ""
log "Full report: $REPORT"
log "lspci details: $RESULTS_DIR/lspci_detail_$TIMESTAMP.txt"

if [ "$fail_count" -eq 0 ]; then
    echo -e "${GREEN}All checks passed.${NC}"
else
    echo -e "${RED}$fail_count check(s) FAILED.${NC}"
fi
