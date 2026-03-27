# SPDX-License-Identifier: GPL-2.0-only
#
# Out-of-tree Makefile for the tdfx DRM driver module.
#
# Usage:
#   make              - build the module
#   make clean        - remove build artifacts
#   make install      - install the module via modules_install
#   make check        - run checkpatch.pl on source files
#   make sparse       - run sparse static analysis
#

KVER   ?= $(shell uname -r)
KDIR   ?= /lib/modules/$(KVER)/build
PWD    := $(shell pwd)

# Module name
obj-m  := tdfx.o

# Object files that compose the module
tdfx-y := tdfx_drv.o tdfx_sli.o

# Extra include paths (local UAPI headers)
ccflags-y += -I$(src)/include/uapi/drm
ccflags-y += -I$(src)/include

.PHONY: all clean install check sparse

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install:
	$(MAKE) -C $(KDIR) M=$(PWD) modules_install

check:
	@if [ -x $(KDIR)/scripts/checkpatch.pl ]; then \
		$(KDIR)/scripts/checkpatch.pl --no-tree -f tdfx_drv.c tdfx_drv.h tdfx_regs.h tdfx_sli.c; \
	elif command -v checkpatch.pl >/dev/null 2>&1; then \
		checkpatch.pl --no-tree -f tdfx_drv.c tdfx_drv.h tdfx_regs.h tdfx_sli.c; \
	else \
		echo "checkpatch.pl not found"; \
	fi

sparse:
	$(MAKE) -C $(KDIR) M=$(PWD) C=2 modules
