---
name: glide-api-testing
description: Testing and benchmarking methodology for 3DFX tdfx driver - Glide API, OpenGL, DirectX via Wine, performance comparison. Triggers on "glxinfo", "glxgears", "Glide test", "3DFX benchmark", "tdfx test", "performance comparison", "OpenGL test".
---

# 3DFX tdfx Driver Testing & Benchmarking

Comprehensive testing methodology for validating the dual VSA-100 tdfx driver modification.

## Test Levels

| Level     | Scope                                  | Tools                              |
|-----------|----------------------------------------|------------------------------------|
| Simple    | Basic validation                       | glxinfo, glxgears                  |
| Functional| All Glide primitives, one by one       | Custom Glide test suite            |
| Extended  | Glide + OpenGL + DirectX, Linux + Wine | Mesa tests, Wine + DX benchmarks   |
| Perf Linux| Linux native OpenGL benchmark          | glmark2, Unigine (if compatible)   |
| Perf Win  | Windows DirectX via Wine               | 3DMark 2000/2001                   |

## 1. Simple Tests (Baseline Validation)

### glxinfo

Verify the driver loads and reports correct capabilities:

```bash
#!/bin/bash
# test_glxinfo.sh — Validate OpenGL renderer

LOGFILE="results/glxinfo_$(date +%Y%m%d_%H%M%S).log"
mkdir -p results

glxinfo | tee "$LOGFILE"

# Key checks
echo "=== Validation ==="
grep -i "OpenGL renderer" "$LOGFILE"
grep -i "OpenGL version" "$LOGFILE"
grep -i "OpenGL vendor" "$LOGFILE"

# Expected output for tdfx:
# OpenGL vendor string: 3Dfx Interactive
# OpenGL renderer string: Mesa DRI Voodoo5 ...
# OpenGL version string: 1.3 Mesa ...

# Verify direct rendering is enabled
if grep -q "direct rendering: Yes" "$LOGFILE"; then
    echo "PASS: Direct rendering enabled"
else
    echo "FAIL: Direct rendering NOT enabled"
fi
```

### glxgears

Measure baseline FPS:

```bash
#!/bin/bash
# test_glxgears.sh — Basic rendering performance

LOGFILE="results/glxgears_$(date +%Y%m%d_%H%M%S).log"
DURATION=60  # seconds
mkdir -p results

echo "Running glxgears for ${DURATION}s..."
timeout "$DURATION" glxgears 2>&1 | tee "$LOGFILE"

# Extract FPS values
grep -oP '\d+ frames in \d+\.\d+ seconds = \K[\d.]+' "$LOGFILE" \
    > "results/glxgears_fps.txt"

# Calculate average FPS
awk '{ sum += $1; n++ } END { printf "Average FPS: %.1f\n", sum/n }' \
    "results/glxgears_fps.txt"
```

## 2. Glide API Functional Tests

### Test Each Primitive Individually

Each Glide primitive must be tested with a measurement of throughput (primitives/second):

```c
/*
 * glide_test_suite.c — Functional test for Glide primitives
 *
 * Build: gcc -o glide_test glide_test_suite.c -lglide3x
 * Run:   ./glide_test [primitive_name]
 */
#include <glide.h>
#include <stdio.h>
#include <time.h>

#define TEST_DURATION_SEC	10
#define SCREEN_W		800
#define SCREEN_H		600

struct test_result {
	const char *name;
	unsigned long count;
	double elapsed_sec;
	double ops_per_sec;
};

static void report(struct test_result *r)
{
	r->ops_per_sec = (double)r->count / r->elapsed_sec;
	printf("%-30s  %10lu ops  %8.2f sec  %10.1f ops/s\n",
	       r->name, r->count, r->elapsed_sec, r->ops_per_sec);
}

/* Test: triangle rendering throughput */
static struct test_result test_draw_triangle(void)
{
	struct test_result r = { .name = "grDrawTriangle" };
	GrVertex a = { .x = 100, .y = 100 };
	GrVertex b = { .x = 200, .y = 300 };
	GrVertex c = { .x = 300, .y = 100 };
	clock_t start = clock();

	while ((clock() - start) / CLOCKS_PER_SEC < TEST_DURATION_SEC) {
		grDrawTriangle(&a, &b, &c);
		r.count++;
	}
	r.elapsed_sec = (double)(clock() - start) / CLOCKS_PER_SEC;
	return r;
}

/* Test: texture download throughput */
static struct test_result test_texture_download(void)
{
	struct test_result r = { .name = "grTexDownloadMipMap" };
	/* ... setup texture data ... */
	clock_t start = clock();

	while ((clock() - start) / CLOCKS_PER_SEC < TEST_DURATION_SEC) {
		grTexDownloadMipMap(GR_TMU0, 0, GR_MIPMAPLEVELMASK_BOTH,
				    &tex_info);
		r.count++;
	}
	r.elapsed_sec = (double)(clock() - start) / CLOCKS_PER_SEC;
	return r;
}
```

### Glide Primitives Checklist

| Primitive                  | Function                    | Category     |
|----------------------------|-----------------------------|--------------|
| Triangle                   | `grDrawTriangle()`          | Geometry     |
| Line                       | `grDrawLine()`              | Geometry     |
| Point                      | `grDrawPoint()`             | Geometry     |
| Triangle strip             | `grDrawVertexArray()`       | Geometry     |
| Texture download           | `grTexDownloadMipMap()`     | Texture      |
| Texture source             | `grTexSource()`             | Texture      |
| Multitexture               | `grTexCombine()` (TMU0+1)   | Texture      |
| Alpha blend                | `grAlphaBlendFunction()`    | Blending     |
| Alpha test                 | `grAlphaTestFunction()`     | Blending     |
| Depth buffer               | `grDepthBufferFunction()`   | Z-buffer     |
| Depth mask                 | `grDepthMask()`             | Z-buffer     |
| Fog                        | `grFogMode()`               | Effects      |
| Chromakey                  | `grChromakeyMode()`         | Effects      |
| Clipping                   | `grClipWindow()`            | Rasterizer   |
| Buffer swap                | `grBufferSwap()`            | Display      |
| Buffer clear               | `grBufferClear()`           | Display      |
| Color mask                 | `grColorMask()`             | State        |
| Dither                     | `grDitherMode()`            | State        |
| Gamma                      | `grGammaCorrectionValue()`  | Display      |

## 3. OpenGL Testing via Mesa

### Mesa/OpenGL Test Suite

```bash
#!/bin/bash
# test_opengl.sh — OpenGL primitive testing via Mesa

LOGDIR="results/opengl_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$LOGDIR"

# Basic OpenGL conformance
echo "=== Mesa demos ==="
for demo in gears morph reflect teapot; do
    echo "Running $demo..."
    timeout 30 "$demo" 2>&1 | tail -5 >> "$LOGDIR/$demo.log"
done

# glmark2 benchmark (if available)
echo "=== glmark2 ==="
glmark2 --run-forever --duration 60 2>&1 | tee "$LOGDIR/glmark2.log"

# Extract score
grep "glmark2 Score:" "$LOGDIR/glmark2.log"
```

### OpenGL Features to Validate

| Feature              | Test Method           | Expected on VSA-100 |
|----------------------|-----------------------|---------------------|
| GL_TRIANGLES         | Draw triangles        | Works               |
| GL_TEXTURE_2D        | Textured quads        | Works               |
| GL_BLEND             | Alpha blending        | Works               |
| GL_DEPTH_TEST        | Z-buffer              | Works               |
| GL_FOG               | Fog rendering         | Works               |
| GL_STENCIL_TEST      | Stencil ops           | Works (24/8 mode)   |
| GL_LIGHTING          | Per-vertex lighting   | Software (Mesa)     |
| GL_VERTEX_PROGRAM    | Vertex shaders        | **Not supported**   |
| GL_FRAGMENT_PROGRAM  | Fragment shaders      | **Not supported**   |

## 4. DirectX Testing via Wine

### Setup

```bash
#!/bin/bash
# setup_wine_dx.sh — Configure Wine for DirectX testing

# Install Wine
sudo apt install wine wine32

# Configure Wine prefix
export WINEPREFIX="$HOME/.wine-tdfx-test"
WINEARCH=win32 wineboot --init

# Install DirectX runtime
winetricks directx9 d3dx9
```

### Running DirectX Benchmarks

```bash
#!/bin/bash
# test_directx.sh — DirectX benchmark via Wine

LOGDIR="results/directx_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$LOGDIR"

export WINEPREFIX="$HOME/.wine-tdfx-test"

# 3DMark 2000 (DX7 — compatible with VSA-100)
echo "=== 3DMark 2000 ==="
wine "C:/Program Files/3DMark2000/3DMark2000.exe" 2>&1 \
    | tee "$LOGDIR/3dmark2000.log"

# 3DMark 2001 SE (DX8 — partial support)
echo "=== 3DMark 2001 ==="
wine "C:/Program Files/3DMark2001SE/3DMark2001SE.exe" 2>&1 \
    | tee "$LOGDIR/3dmark2001.log"
```

## 5. Error Handling Validation

### Test Unsupported Features

```bash
#!/bin/bash
# test_error_handling.sh — Verify graceful handling of unsupported ops

LOGFILE="results/error_handling_$(date +%Y%m%d_%H%M%S).log"
mkdir -p results

# Test programs that use features beyond VSA-100 capabilities
# The driver/library must NOT crash — must return clear errors

TESTS=(
    "glsl_simple"       # Uses GLSL shaders (not supported)
    "vbo_test"          # Uses VBO (may not be supported)
    "fbo_test"          # Uses FBO (not supported)
)

for test in "${TESTS[@]}"; do
    echo "=== Testing: $test ===" | tee -a "$LOGFILE"
    timeout 10 "./$test" 2>&1 | tee -a "$LOGFILE"
    EXIT_CODE=$?
    if [ $EXIT_CODE -eq 139 ]; then
        echo "FAIL: $test CRASHED (segfault)" | tee -a "$LOGFILE"
    elif [ $EXIT_CODE -eq 134 ]; then
        echo "FAIL: $test ABORTED" | tee -a "$LOGFILE"
    elif [ $EXIT_CODE -ne 0 ]; then
        echo "PASS: $test returned error $EXIT_CODE (expected)" \
            | tee -a "$LOGFILE"
    else
        echo "PASS: $test completed normally" | tee -a "$LOGFILE"
    fi
done
```

## 6. Performance Comparison Methodology

### Before/After Comparison Script

```bash
#!/bin/bash
# compare_performance.sh — Compare single vs dual VSA-100 performance
#
# Usage:
#   1. Run with original tdfx driver: ./compare_performance.sh baseline
#   2. Load modified tdfx driver
#   3. Run again: ./compare_performance.sh dual
#   4. Generate report: ./compare_performance.sh report

MODE="${1:-baseline}"
RUNS=5
RESULTS_DIR="results/perf_${MODE}_$(date +%Y%m%d)"
mkdir -p "$RESULTS_DIR"

run_benchmarks() {
    local run_id=$1

    # glxgears
    timeout 30 glxgears 2>&1 | \
        grep -oP '[\d.]+ frames' | head -5 \
        > "$RESULTS_DIR/glxgears_run${run_id}.txt"

    # glmark2
    glmark2 --run-forever --duration 30 2>&1 | \
        grep "glmark2 Score:" \
        > "$RESULTS_DIR/glmark2_run${run_id}.txt"
}

# Run multiple times for statistical significance
for i in $(seq 1 $RUNS); do
    echo "Run $i/$RUNS..."
    run_benchmarks "$i"
    sleep 2
done

# Generate statistics
echo "=== Results for $MODE ===" | tee "$RESULTS_DIR/summary.txt"
echo "glxgears FPS:" | tee -a "$RESULTS_DIR/summary.txt"
cat "$RESULTS_DIR"/glxgears_run*.txt | \
    awk '{ sum += $1; sumsq += $1*$1; n++ }
    END {
        mean = sum/n;
        stddev = sqrt(sumsq/n - mean*mean);
        printf "  Mean: %.1f  StdDev: %.1f  N: %d\n", mean, stddev, n
    }' | tee -a "$RESULTS_DIR/summary.txt"
```

### Report Generation

```bash
#!/bin/bash
# generate_report.sh — Compare baseline vs dual results

BASELINE_DIR="results/perf_baseline_*"
DUAL_DIR="results/perf_dual_*"

echo "╔══════════════════════════════════════════════╗"
echo "║  tdfx Driver Performance Comparison Report   ║"
echo "╠══════════════════════════════════════════════╣"
echo "║  Baseline: Single VSA-100 (original driver)  ║"
echo "║  Modified: Dual VSA-100 (SLI enabled)        ║"
echo "║  Max theoretical improvement: 100%            ║"
echo "╚══════════════════════════════════════════════╝"
echo ""

# Compare summaries
echo "Baseline:"
cat $BASELINE_DIR/summary.txt 2>/dev/null
echo ""
echo "Dual VSA-100:"
cat $DUAL_DIR/summary.txt 2>/dev/null
```

## 7. Test Environment Setup

### Debian Stable Requirements

```bash
#!/bin/bash
# setup_test_env.sh — Prepare Debian stable for tdfx testing

# System requirements
sudo apt update && sudo apt upgrade -y

# Kernel headers (for building external module)
sudo apt install -y linux-headers-$(uname -r)

# Build tools
sudo apt install -y build-essential gcc make

# Xorg and DRI
sudo apt install -y xorg xserver-xorg-dev libdrm-dev

# Mesa (OpenGL)
sudo apt install -y mesa-utils libgl1-mesa-dev libglu1-mesa-dev

# Benchmarks
sudo apt install -y glmark2

# Wine (for DirectX testing)
sudo dpkg --add-architecture i386
sudo apt install -y wine wine32 winetricks

# Glide development
# (May need to be built from source — check availability)
# Source: https://github.com/voyageur/openglide

# Documentation
echo "Test environment ready."
echo "Hardware required: 32-bit PC with 3DFX Voodoo 5 5500 AGP"
echo "Kernel: $(uname -r)"
echo "Xorg: $(Xorg -version 2>&1 | head -2)"
```

## 8. MAME Emulation (Alternative)

Testing on MAME is possible but complex:
- MAME emulates Voodoo hardware (voodoo_pci)
- Useful for development without physical hardware
- Performance numbers are NOT representative
- Focus on functional correctness, not speed
- Configuration requires custom MAME build with PCI passthrough

## Test Result File Structure

```
results/
├── glxinfo_YYYYMMDD_HHMMSS.log
├── glxgears_YYYYMMDD_HHMMSS.log
├── glxgears_fps.txt
├── opengl_YYYYMMDD_HHMMSS/
│   ├── gears.log
│   ├── glmark2.log
│   └── ...
├── directx_YYYYMMDD_HHMMSS/
│   ├── 3dmark2000.log
│   └── 3dmark2001.log
├── error_handling_YYYYMMDD_HHMMSS.log
├── perf_baseline_YYYYMMDD/
│   ├── glxgears_run1..N.txt
│   ├── glmark2_run1..N.txt
│   └── summary.txt
├── perf_dual_YYYYMMDD/
│   ├── glxgears_run1..N.txt
│   ├── glmark2_run1..N.txt
│   └── summary.txt
└── comparison_report.txt
```
