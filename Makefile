# SPDX-License-Identifier: GPL-3.0-or-later
.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

CONFIG ?= release
ifeq ($(CONFIG),release)
profile := -DNDEBUG
else ifeq ($(CONFIG),development)
profile := -DAGONVEC_DEVELOPMENT=1
else
$(error CONFIG must be release or development)
endif

AGONVEC_MODULES ?= config
include mk/agonvec.mk

HOST_CC ?= cc
ADL_PREFIX ?= /opt/agondev-0.23
adl_cc := $(ADL_PREFIX)/bin/ez80-none-elf-clang
adl_ld := $(ADL_PREFIX)/bin/ez80-none-elf-ld
adl_script := $(ADL_PREFIX)/config/linker.conf
common := -std=c11 -Wall -Wextra -Werror -MMD -MP $(profile) $(AGONVEC_CPPFLAGS)
adl_flags := -target ez80-none-elf -DAGONDEV -nostdinc -isystem $(ADL_PREFIX)/include \
             -mllvm -z80-gas-style -mllvm -z80-print-zero-offset -Wa,-march=ez80+full -Oz

# Different selections must never reuse a previously linked smoke program.
selection := $(if $(strip $(AGONVEC_MODULES)),,/none)
host_dir := build/host/$(CONFIG)$(selection)
adl_dir := build/adl/$(CONFIG)$(selection)
sources := $(patsubst $(AGONVEC_ROOT)/%,%,$(AGONVEC_SOURCES))
host_objs := $(addprefix $(host_dir)/,$(sources:.c=.o) tests/host/smoke.o)
adl_objs := $(addprefix $(adl_dir)/,$(sources:.c=.o) tests/adl/smoke.o)

.PHONY: all host adl test clean
all: host adl
host: $(host_dir)/smoke
adl: $(adl_dir)/smoke.bin
test: host
	$(host_dir)/smoke

ifneq ($(filter config,$(AGONVEC_MODULES)),)
config_test_objs := $(host_dir)/tests/host/config.o $(host_dir)/src/config.o
test: test-config
.PHONY: test-config
test-config: $(host_dir)/test-config
	$<

$(host_dir)/test-config: $(config_test_objs)
	$(HOST_CC) $^ -o $@
-include $(config_test_objs:.o=.d)
endif

$(host_dir)/%.o: %.c Makefile mk/agonvec.mk
	@mkdir -p $(@D)
	$(HOST_CC) $(common) -O2 -c $< -o $@

$(adl_dir)/%.o: %.c Makefile mk/agonvec.mk
	@mkdir -p $(@D)
	$(adl_cc) $(common) $(adl_flags) -c $< -o $@

$(host_dir)/smoke: $(host_objs)
	$(HOST_CC) $^ -o $@

# Only the standalone ADL smoke program needs the SDK startup and runtime.
$(adl_dir)/smoke.bin: $(adl_objs) $(adl_script) $(ADL_PREFIX)/lib/libagon.a
	$(adl_ld) -defsym=RAM_START=0x040000 -defsym=RAM_SIZE=0x070000 \
	    -defsym=STACKTOP=0x0B0000 -defsym=_has_exit_handler=0 \
	    -T $(adl_script) --oformat binary -Map=$(adl_dir)/smoke.map \
	    -o $@ $(adl_objs) -L$(ADL_PREFIX)/lib -lagon
	$(ADL_PREFIX)/bin/agondev-setname $@ > /dev/null

clean:
	rm -rf build/host build/adl

-include $(host_objs:.o=.d) $(adl_objs:.o=.d)
