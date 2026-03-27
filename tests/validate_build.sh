#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
#
# validate_build.sh -- Phase 4 build validation for tdfx dual VSA-100 driver
#
# Run this script on the target Debian machine with kernel headers installed.
# It performs all build and static analysis checks.
#
# Usage:
#   ./tests/validate_build.sh
#
# Prerequisites:
#   sudo apt install build-essential linux-headers-$(uname -r) sparse cppcheck
#

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SRC_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
RESULTS_DIR="$SRC_DIR/results/build_validation"
KVER="${KVER:-$(uname -r)}"
KDIR="/lib/modules/$KVER/build"
TIMESTAMP="$(date +%Y%m%d_%H%M%S)"
REPORT="$RESULTS_DIR/report_$TIMESTAMP.txt"

# Colors for terminal output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

pass_count=0
fail_count=0
warn_count=0

log() {
    echo "$1" | tee -a "$REPORT"
}

pass() {
    echo -e "${GREEN}[PASS]${NC} $1" | tee -a "$REPORT"
    pass_count=$((pass_count + 1))
}

fail() {
    echo -e "${RED}[FAIL]${NC} $1" | tee -a "$REPORT"
    fail_count=$((fail_count + 1))
}

warn() {
    echo -e "${YELLOW}[WARN]${NC} $1" | tee -a "$REPORT"
    warn_count=$((warn_count + 1))
}

separator() {
    log "================================================================"
}

mkdir -p "$RESULTS_DIR"

log "tdfx Driver Build Validation Report"
log "Date: $(date)"
log "Kernel: $KVER"
log "Host: $(uname -a)"
separator

# ---------------------------------------------------------------
# Step 0: Prerequisites check
# ---------------------------------------------------------------
log ""
log "Step 0: Prerequisites"

if [ -d "$KDIR" ]; then
    pass "Kernel headers found at $KDIR"
else
    fail "Kernel headers NOT found at $KDIR"
    log "  Install with: sudo apt install linux-headers-$KVER"
    exit 1
fi

if command -v gcc >/dev/null 2>&1; then
    pass "gcc found: $(gcc --version | head -1)"
else
    fail "gcc not found"
    exit 1
fi

if command -v sparse >/dev/null 2>&1; then
    pass "sparse found: $(sparse --version 2>&1 || echo 'version unknown')"
else
    warn "sparse not found (install with: sudo apt install sparse)"
fi

if command -v cppcheck >/dev/null 2>&1; then
    pass "cppcheck found: $(cppcheck --version)"
else
    warn "cppcheck not found (install with: sudo apt install cppcheck)"
fi

CHECKPATCH=""
if [ -x "$KDIR/scripts/checkpatch.pl" ]; then
    CHECKPATCH="$KDIR/scripts/checkpatch.pl"
    pass "checkpatch.pl found at $CHECKPATCH"
elif command -v checkpatch.pl >/dev/null 2>&1; then
    CHECKPATCH="checkpatch.pl"
    pass "checkpatch.pl found in PATH"
else
    warn "checkpatch.pl not found"
fi

separator

# ---------------------------------------------------------------
# Step 1: Clean build
# ---------------------------------------------------------------
log ""
log "Step 1: Clean Build"

cd "$SRC_DIR"
make clean 2>"$RESULTS_DIR/clean.log" || true

BUILD_LOG="$RESULTS_DIR/build_$TIMESTAMP.log"
if make KVER="$KVER" 2>&1 | tee "$BUILD_LOG"; then
    if [ -f "$SRC_DIR/tdfx.ko" ]; then
        pass "Module tdfx.ko built successfully"
    else
        fail "Build succeeded but tdfx.ko not found"
    fi
else
    fail "Build FAILED (see $BUILD_LOG)"
fi

# Check for warnings in build log
BUILD_WARNINGS=$(grep -c -i "warning:" "$BUILD_LOG" 2>/dev/null || echo 0)
if [ "$BUILD_WARNINGS" -eq 0 ]; then
    pass "Zero build warnings"
else
    warn "$BUILD_WARNINGS build warning(s) found"
    grep -i "warning:" "$BUILD_LOG" | tee -a "$REPORT"
fi

# Check for errors in build log
BUILD_ERRORS=$(grep -c -i "error:" "$BUILD_LOG" 2>/dev/null || echo 0)
if [ "$BUILD_ERRORS" -eq 0 ]; then
    pass "Zero build errors"
else
    fail "$BUILD_ERRORS build error(s) found"
    grep -i "error:" "$BUILD_LOG" | tee -a "$REPORT"
fi

separator

# ---------------------------------------------------------------
# Step 2: Module info verification
# ---------------------------------------------------------------
log ""
log "Step 2: Module Info"

if [ -f "$SRC_DIR/tdfx.ko" ]; then
    MODINFO_OUT="$RESULTS_DIR/modinfo_$TIMESTAMP.txt"
    modinfo "$SRC_DIR/tdfx.ko" > "$MODINFO_OUT" 2>&1

    # Check license
    MOD_LICENSE=$(grep "^license:" "$MODINFO_OUT" | awk '{print $2}')
    if echo "$MOD_LICENSE" | grep -qi "gpl"; then
        pass "License: $MOD_LICENSE"
    else
        fail "License not GPL: $MOD_LICENSE"
    fi

    # Check description
    MOD_DESC=$(grep "^description:" "$MODINFO_OUT" | cut -d: -f2-)
    log "  Description:$MOD_DESC"

    # Check version
    MOD_VERMAGIC=$(grep "^vermagic:" "$MODINFO_OUT" | cut -d: -f2-)
    log "  Vermagic:$MOD_VERMAGIC"

    # Check for enable_sli parameter
    if grep -q "enable_sli" "$MODINFO_OUT"; then
        pass "Module parameter 'enable_sli' present"
    else
        fail "Module parameter 'enable_sli' missing"
    fi

    # Check PCI aliases
    PCI_ALIAS_COUNT=$(grep -c "^alias:" "$MODINFO_OUT" || echo 0)
    log "  PCI aliases: $PCI_ALIAS_COUNT"
    if [ "$PCI_ALIAS_COUNT" -ge 6 ]; then
        pass "Expected PCI aliases present (>= 6)"
    else
        warn "Fewer PCI aliases than expected ($PCI_ALIAS_COUNT < 6)"
    fi

    cat "$MODINFO_OUT" >> "$REPORT"
else
    warn "tdfx.ko not found, skipping modinfo checks"
fi

separator

# ---------------------------------------------------------------
# Step 3: Symbol verification
# ---------------------------------------------------------------
log ""
log "Step 3: Symbol Verification"

if [ -f "$SRC_DIR/tdfx.ko" ]; then
    SYMBOLS_OUT="$RESULTS_DIR/symbols_$TIMESTAMP.txt"
    nm "$SRC_DIR/tdfx.ko" > "$SYMBOLS_OUT" 2>&1

    # Check for SLI-related symbols
    SLI_SYMS=$(grep -i "sli" "$SYMBOLS_OUT" | wc -l)
    log "  SLI-related symbols: $SLI_SYMS"
    if [ "$SLI_SYMS" -gt 0 ]; then
        pass "SLI symbols found in module"
        grep -i "sli" "$SYMBOLS_OUT" | head -20 | tee -a "$REPORT"
    else
        fail "No SLI symbols found"
    fi

    # Check for unexpected global (T) symbols that might conflict
    GLOBAL_SYMS=$(grep " T " "$SYMBOLS_OUT" 2>/dev/null || true)
    GLOBAL_COUNT=$(echo "$GLOBAL_SYMS" | grep -c "." 2>/dev/null || echo 0)
    log "  Global text symbols: $GLOBAL_COUNT"
    if [ "$GLOBAL_COUNT" -le 5 ]; then
        pass "Reasonable number of global symbols ($GLOBAL_COUNT)"
    else
        warn "Many global symbols ($GLOBAL_COUNT) -- check if some should be static"
    fi

    # Check that internal SLI functions are not global
    if echo "$GLOBAL_SYMS" | grep -q "tdfx_map_chip"; then
        warn "tdfx_map_chip is global (should be static)"
    fi
    if echo "$GLOBAL_SYMS" | grep -q "tdfx_detect_chip_type"; then
        warn "tdfx_detect_chip_type is global (should be static)"
    fi
else
    warn "tdfx.ko not found, skipping symbol checks"
fi

separator

# ---------------------------------------------------------------
# Step 4: checkpatch.pl
# ---------------------------------------------------------------
log ""
log "Step 4: checkpatch.pl"

if [ -n "$CHECKPATCH" ]; then
    CHECKPATCH_OUT="$RESULTS_DIR/checkpatch_$TIMESTAMP.txt"

    for f in tdfx_drv.c tdfx_drv.h tdfx_regs.h tdfx_sli.c; do
        if [ -f "$SRC_DIR/$f" ]; then
            log "  Checking $f..."
            if $CHECKPATCH --no-tree -f "$SRC_DIR/$f" >> "$CHECKPATCH_OUT" 2>&1; then
                pass "checkpatch: $f clean"
            else
                CP_ERRORS=$(grep -c "^ERROR:" "$CHECKPATCH_OUT" 2>/dev/null || echo 0)
                CP_WARNINGS=$(grep -c "^WARNING:" "$CHECKPATCH_OUT" 2>/dev/null || echo 0)
                if [ "$CP_ERRORS" -gt 0 ]; then
                    fail "checkpatch: $f has $CP_ERRORS error(s)"
                else
                    warn "checkpatch: $f has $CP_WARNINGS warning(s)"
                fi
            fi
        fi
    done

    log "  Full checkpatch output saved to $CHECKPATCH_OUT"
else
    warn "checkpatch.pl not available, skipping"
fi

separator

# ---------------------------------------------------------------
# Step 5: sparse static analysis
# ---------------------------------------------------------------
log ""
log "Step 5: Sparse Analysis"

if command -v sparse >/dev/null 2>&1; then
    SPARSE_OUT="$RESULTS_DIR/sparse_$TIMESTAMP.txt"
    cd "$SRC_DIR"
    make clean 2>/dev/null || true
    make KVER="$KVER" C=2 2>&1 | tee "$SPARSE_OUT"

    SPARSE_WARNS=$(grep -c "warning:" "$SPARSE_OUT" 2>/dev/null || echo 0)
    SPARSE_ERRORS=$(grep -c "error:" "$SPARSE_OUT" 2>/dev/null || echo 0)

    if [ "$SPARSE_ERRORS" -eq 0 ]; then
        pass "sparse: zero errors"
    else
        fail "sparse: $SPARSE_ERRORS error(s)"
    fi
    if [ "$SPARSE_WARNS" -eq 0 ]; then
        pass "sparse: zero warnings"
    else
        warn "sparse: $SPARSE_WARNS warning(s)"
        grep "warning:" "$SPARSE_OUT" | tee -a "$REPORT"
    fi
else
    warn "sparse not available, skipping"
fi

separator

# ---------------------------------------------------------------
# Step 6: cppcheck
# ---------------------------------------------------------------
log ""
log "Step 6: cppcheck"

if command -v cppcheck >/dev/null 2>&1; then
    CPPCHECK_OUT="$RESULTS_DIR/cppcheck_$TIMESTAMP.txt"
    cppcheck --enable=warning,style,performance \
             --suppress=missingIncludeSystem \
             --quiet \
             "$SRC_DIR/tdfx_drv.c" \
             "$SRC_DIR/tdfx_sli.c" \
             "$SRC_DIR/tdfx_drv.h" \
             "$SRC_DIR/tdfx_regs.h" \
             2>"$CPPCHECK_OUT"

    CPPCHECK_ISSUES=$(wc -l < "$CPPCHECK_OUT")
    if [ "$CPPCHECK_ISSUES" -eq 0 ]; then
        pass "cppcheck: zero issues"
    else
        warn "cppcheck: $CPPCHECK_ISSUES issue(s)"
        cat "$CPPCHECK_OUT" | tee -a "$REPORT"
    fi
else
    warn "cppcheck not available, skipping"
fi

separator

# ---------------------------------------------------------------
# Step 7: Kernel version compatibility check
# ---------------------------------------------------------------
log ""
log "Step 7: Kernel Compatibility"

KVER_MAJOR=$(echo "$KVER" | cut -d. -f1)
KVER_MINOR=$(echo "$KVER" | cut -d. -f2)

log "  Kernel version: $KVER_MAJOR.$KVER_MINOR"

if [ "$KVER_MAJOR" -lt 5 ]; then
    warn "Kernel < 5.0 -- drm_legacy API may differ"
elif [ "$KVER_MAJOR" -eq 5 ] && [ "$KVER_MINOR" -le 18 ]; then
    pass "Kernel $KVER_MAJOR.$KVER_MINOR supports DRIVER_LEGACY"
elif [ "$KVER_MAJOR" -eq 5 ] && [ "$KVER_MINOR" -gt 18 ]; then
    warn "Kernel 5.$KVER_MINOR -- DRIVER_LEGACY may be removed"
elif [ "$KVER_MAJOR" -ge 6 ]; then
    fail "Kernel $KVER_MAJOR.x -- drm_legacy_* APIs removed in 6.2"
fi

# Check for CONFIG_DRM_LEGACY
if [ -f "/boot/config-$KVER" ]; then
    if grep -q "CONFIG_DRM_LEGACY=y" "/boot/config-$KVER"; then
        pass "CONFIG_DRM_LEGACY=y in kernel config"
    else
        fail "CONFIG_DRM_LEGACY not enabled in /boot/config-$KVER"
        log "  The kernel must be built with CONFIG_DRM_LEGACY=y"
    fi
elif [ -f "/proc/config.gz" ]; then
    if zcat /proc/config.gz | grep -q "CONFIG_DRM_LEGACY=y"; then
        pass "CONFIG_DRM_LEGACY=y in running kernel"
    else
        fail "CONFIG_DRM_LEGACY not enabled"
    fi
else
    warn "Cannot determine CONFIG_DRM_LEGACY status"
fi

separator

# ---------------------------------------------------------------
# Summary
# ---------------------------------------------------------------
log ""
log "SUMMARY"
log "  Passed:   $pass_count"
log "  Warnings: $warn_count"
log "  Failed:   $fail_count"
log ""
log "Full report saved to: $REPORT"

if [ "$fail_count" -eq 0 ]; then
    echo -e "${GREEN}All critical checks passed.${NC}"
    exit 0
else
    echo -e "${RED}$fail_count check(s) FAILED. Review the report.${NC}"
    exit 1
fi
