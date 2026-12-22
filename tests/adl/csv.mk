# SPDX-License-Identifier: GPL-3.0-or-later
# Isolated comparison: same consumer, toolchain and addon; no SDK libraries.
.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
ADL_PREFIX ?= /opt/agondev-0.23
ADDON ?= ../agonruntime-addon
CONFIG ?= release
AGONVEC_MODULES ?= csv
include mk/agonvec.mk

ifeq ($(CONFIG),release)
profile := -DNDEBUG
else ifeq ($(CONFIG),development)
profile := -DAGONVEC_DEVELOPMENT=1
else
$(error Invalid CONFIG)
endif
OPT ?= -Oz
ifneq ($(filter-out csv csv_wide report_meta report_platform benchmark_csv benchmark cli decimal config mos_env,$(AGONVEC_SELECTED)),)
$(error Unexpected CSV test selection)
endif
prefix := $(ADL_PREFIX)/bin/ez80-none-elf-
CC := $(prefix)clang
ASM := $(prefix)as
AR := $(prefix)ar
space := $(subst ,, )
OBJDIR := build/adl/csv-links/$(CONFIG)/$(or $(subst $(space),-,$(AGONVEC_SELECTED)),none)$(if $(filter-out -Oz,$(OPT)),$(OPT))
include $(ADDON)/runtime.mk
ifeq ($(filter 0.1.2 0.1.5,$(AGONRUNTIME_ADDON_VERSION)),)
$(error Expected AGONRUNTIME-ADDON 0.1.2 or 0.1.5)
endif

programs := csv25 $(if $(filter csv,$(AGONVEC_SELECTED)),csvfull)
ifneq ($(filter csv_wide,$(AGONVEC_SELECTED)),)
programs += wide
$(OBJDIR)/wide_vectors.inc: tests/host/wide_vectors.py
	@mkdir -p $(@D)
	python3 $< > $@
$(OBJDIR)/tests/adl/wide.o: $(OBJDIR)/wide_vectors.inc
endif
ifneq ($(filter benchmark_csv,$(AGONVEC_SELECTED)),)
programs += ao az
endif
bins := $(addprefix $(OBJDIR)/,$(addsuffix .bin,$(programs)))
sources := $(patsubst $(AGONVEC_ROOT)/%,%,$(AGONVEC_SOURCES))
objects := $(addprefix $(OBJDIR)/,$(addsuffix .o,$(basename $(sources))))
csv_cflags := $(filter-out -Oz,$(RT_CCFLAGS)) $(OPT) -I$(OBJDIR) -std=c11 -Wall -Wextra -Werror \
              -MMD -MP -DAGONDEV $(profile) $(AGONVEC_CPPFLAGS)
csv_ldflags := -defsym=RAM_START=0x040000 -defsym=RAM_SIZE=0x070000 \
               -defsym=STACKTOP=0x0B0000 -defsym=_has_exit_handler=0 \
               -T $(ADDON)/linker.conf --oformat binary
.PHONY: all
all: $(bins)
ifeq ($(AGONVEC_MODULES),benchmark_csv)
# Keep the measurement code and marker storage out of every measured link.
probes := $(addprefix $(OBJDIR)/,aosp.bin azsp.bin)
.PHONY: probes
probes: $(probes)
$(probes): $(OBJDIR)/%sp.bin: tests/adl/%.c tests/adl/report_main.h $(OBJDIR)/tests/adl/watermark.o $(objects) $(RT_START) $(RT_ARCHIVE) $(ADDON)/linker.conf
	$(CC) $(csv_cflags) -DREPORT_PROBE -c $< -o $(@:.bin=.o)
	$(prefix)ld $(csv_ldflags) -Map=$(@:.bin=.map) -o $@ $(@:.bin=.o) $(filter %.o %.a,$^)
	$(ADL_PREFIX)/bin/agondev-setname $@ > /dev/null
endif
ifeq ($(filter benchmark_csv config mos_env,$(AGONVEC_SELECTED)),benchmark_csv config mos_env)
# Only the full consumer opts in to generated build data and real MOS reads.
game_flags := -DREPORT_ENV -DREPORT_GENERATED
games := ao az
.PHONY: FORCE artifacts
$(OBJDIR)/%/report_build.h: FORCE $(objects) $(RT_START) $(RT_ARCHIVE)
	python3 -B tests/adl/fixture_build.py $(@D) $(ADDON) $(ADL_PREFIX) \
	    '$(AGONVEC_SELECTED)' '$(csv_cflags)' '$(game_flags) -I$(@D)' \
	    '$(csv_ldflags)' '$*' '$(sources)' '$(RT_SOURCES)' '$(RT_HEADERS)' \
	    '$(RT_START) $(RT_ARCHIVE)'
$(foreach game,$(games),$(eval $(OBJDIR)/tests/adl/$(game).o: $(OBJDIR)/$(game)/report_build.h))
$(addprefix $(OBJDIR)/tests/adl/,$(addsuffix .o,$(games))): private extra_flags = $(game_flags) -I$(OBJDIR)/$(basename $(notdir $@))
all: artifacts
artifacts: $(addprefix $(OBJDIR)/,$(addsuffix .bin,$(games)))
	python3 -B tools/report_build.py $(OBJDIR)/ao --artifact $(OBJDIR)/ao.bin
	python3 -B tools/report_build.py $(OBJDIR)/az --artifact $(OBJDIR)/az.bin
endif
$(OBJDIR)/%.o: %.c tests/adl/csv.mk mk/agonvec.mk
	@mkdir -p $(@D)
	$(CC) $(csv_cflags) $(extra_flags) -c $< -o $@
$(OBJDIR)/%.o: %.asm tests/adl/csv.mk
	@mkdir -p $(@D)
	$(ASM) -march=ez80+full -I $(INCLUDEDIR) $< -o $@
$(bins): $(OBJDIR)/%.bin: $(OBJDIR)/tests/adl/%.o $(objects) $(RT_START) $(RT_ARCHIVE) $(ADDON)/linker.conf
	$(prefix)ld $(csv_ldflags) -Map=$(@:.bin=.map) \
	    -o $@ $(filter %.o %.a,$^)
	$(ADL_PREFIX)/bin/agondev-setname $@ > /dev/null
-include $(objects:.o=.d) $(addprefix $(OBJDIR)/tests/adl/,$(addsuffix .d,$(programs)))
