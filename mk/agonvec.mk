# SPDX-License-Identifier: GPL-3.0-or-later
# Consumer sets AGONVEC_MODULES before including this file.
AGONVEC_ROOT := $(dir $(lastword $(MAKEFILE_LIST)))..
AGONVEC_CPPFLAGS := -I$(AGONVEC_ROOT)/include

# Register each module with an explicit, root-relative source list.
AGONVEC_AVAILABLE := config mos_env
AGONVEC_config_SOURCES := src/config.c
AGONVEC_mos_env_SOURCES := src/mos_env.c src/mos_lookup.asm

AGONVEC_UNKNOWN := $(filter-out $(AGONVEC_AVAILABLE),$(AGONVEC_MODULES))
ifneq ($(strip $(AGONVEC_UNKNOWN)),)
$(error Unknown agonvec module(s): $(AGONVEC_UNKNOWN))
endif

AGONVEC_SOURCES := $(foreach m,$(sort $(AGONVEC_MODULES)),\
    $(addprefix $(AGONVEC_ROOT)/,$(AGONVEC_$(m)_SOURCES)))
