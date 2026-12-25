# SPDX-License-Identifier: GPL-3.0-or-later
# Isolated store15 consumer. Use the addon's headers, startup and archive.
.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
ADDON ?= ../agonruntime-addon
ADL_PREFIX ?= /opt/agondev-0.23
CONFIG := release
AGONVEC_MODULES := scorestore
include mk/agonvec.mk

prefix := $(ADL_PREFIX)/bin/ez80-none-elf-
CC := $(prefix)clang
ASM := $(prefix)as
AR := $(prefix)ar
OBJDIR := build/adl/store-links
include $(ADDON)/runtime.mk
ifeq ($(filter 0.1.4 0.1.5,$(AGONRUNTIME_ADDON_VERSION)),)
$(error Expected AGONRUNTIME-ADDON 0.1.4 or 0.1.5)
endif

sources := tests/adl/store15.c $(patsubst $(AGONVEC_ROOT)/%,%,$(AGONVEC_SOURCES))
objects := $(addprefix $(OBJDIR)/,$(sources:.c=.o))
.PHONY: all
all: $(OBJDIR)/store15.bin
$(OBJDIR)/%.o: %.c tests/adl/store.mk mk/agonvec.mk
	@mkdir -p $(@D)
	$(CC) $(RT_CCFLAGS) -std=c11 -Wall -Wextra -Werror -MMD -MP -DAGONDEV -DNDEBUG \
	    $(AGONVEC_CPPFLAGS) -c $< -o $@
$(OBJDIR)/store15.bin: $(objects) $(RT_START) $(RT_ARCHIVE) $(ADDON)/linker.conf
	$(prefix)ld -defsym=RAM_START=0x040000 -defsym=RAM_SIZE=0x070000 \
	    -defsym=STACKTOP=0x0B0000 -defsym=_has_exit_handler=0 \
	    -T $(ADDON)/linker.conf --oformat binary -Map=$(@:.bin=.map) \
	    -o $@ $(filter %.o %.a,$^)
	$(ADL_PREFIX)/bin/agondev-setname $@ > /dev/null
-include $(objects:.o=.d)
