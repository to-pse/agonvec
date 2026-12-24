# SPDX-License-Identifier: GPL-3.0-or-later
# Consumer sets AGONVEC_MODULES before including this file.
AGONVEC_ROOT := $(dir $(lastword $(MAKEFILE_LIST)))..
AGONVEC_CPPFLAGS := -I$(AGONVEC_ROOT)/include

# Register each module with an explicit, root-relative source list.
AGONVEC_AVAILABLE := audio audio_external audio_diagnostics benchmark benchmark_csv cli clock config csv csv_wide decimal display font input input_auto input_cli mos_env plot report_meta report_platform resident resident_group rng rng16 scorecodec scoreedit scoreedit_view scores scores_view scorestore stats text text_fields text_relative text_resident vdp
AGONVEC_audio_SOURCES := src/audio.c
AGONVEC_audio_external_SOURCES := src/audio_external.c
AGONVEC_audio_diagnostics_SOURCES :=
AGONVEC_benchmark_SOURCES := src/benchmark.c
AGONVEC_benchmark_csv_SOURCES := src/benchmark_csv.c
AGONVEC_cli_SOURCES := src/cli.c
AGONVEC_clock_SOURCES := src/clock.c
AGONVEC_decimal_SOURCES := src/decimal.c
AGONVEC_config_SOURCES := src/config.c
AGONVEC_csv_SOURCES := src/csv.c
AGONVEC_csv_wide_SOURCES := src/csv_wide.c src/csv_ratio.c
AGONVEC_report_platform_SOURCES := src/report_platform.c
AGONVEC_report_meta_SOURCES := src/report_meta.c
AGONVEC_display_SOURCES := src/display.c
AGONVEC_font_SOURCES := src/font.c
AGONVEC_input_SOURCES := src/input_adl.asm
AGONVEC_input_HOST_SOURCES := src/input.c
AGONVEC_input_auto_SOURCES := src/input_auto.c
AGONVEC_input_cli_SOURCES := src/input_cli.c
AGONVEC_mos_env_SOURCES := src/mos_env.c src/mos_lookup.asm
AGONVEC_plot_SOURCES := src/plot.c
AGONVEC_resident_SOURCES := src/resident.c src/resident_io.c
AGONVEC_resident_group_SOURCES := src/resident_group.c
AGONVEC_rng_SOURCES := src/rng_adl.asm
AGONVEC_rng_HOST_SOURCES := src/rng.c
AGONVEC_rng16_SOURCES := src/rng16_adl.asm
AGONVEC_rng16_HOST_SOURCES := src/rng16.c
AGONVEC_scorecodec_SOURCES := src/scorecodec.c
AGONVEC_scoreedit_SOURCES := src/scoreedit.c
AGONVEC_scoreedit_view_SOURCES := src/scoreedit_view.c
AGONVEC_scores_SOURCES := src/scores.c
AGONVEC_scores_view_SOURCES := src/scores_view.c
AGONVEC_scorestore_SOURCES := src/scorestore.c
AGONVEC_stats_SOURCES := src/stats.c
AGONVEC_text_SOURCES := src/text.c
AGONVEC_text_fields_SOURCES := src/text_fields.c
AGONVEC_text_relative_SOURCES := src/text_relative.c
AGONVEC_text_resident_SOURCES := src/text_resident.c
AGONVEC_vdp_SOURCES := src/vdp.c

AGONVEC_UNKNOWN := $(filter-out $(AGONVEC_AVAILABLE),$(AGONVEC_MODULES))
ifneq ($(strip $(AGONVEC_UNKNOWN)),)
$(error Unknown agonvec module(s): $(AGONVEC_UNKNOWN))
endif

AGONVEC_SELECTED := $(sort $(AGONVEC_MODULES))
ifneq ($(filter benchmark_csv,$(AGONVEC_SELECTED)),)
ifneq ($(CONFIG),development)
$(error agonvec benchmark_csv requires CONFIG=development)
endif
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) benchmark csv_wide report_meta)
AGONVEC_CPPFLAGS += -DAGONVEC_BENCHMARK_CSV=1
endif
ifneq ($(filter report_meta,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) report_platform)
endif
ifneq ($(filter csv_wide report_platform,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) csv)
endif
ifneq ($(filter csv,$(AGONVEC_SELECTED)),)
AGONVEC_CPPFLAGS += -DAGONVEC_CSV=1
endif
ifneq ($(filter audio_diagnostics,$(AGONVEC_SELECTED)),)
ifneq ($(CONFIG),development)
$(error agonvec audio_diagnostics requires CONFIG=development)
endif
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) audio_external)
AGONVEC_CPPFLAGS += -DAGONVEC_AUDIO_DIAGNOSTICS=1
endif
ifneq ($(filter audio audio_external,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) vdp)
endif
ifneq ($(filter audio,$(AGONVEC_SELECTED)),)
AGONVEC_CPPFLAGS += -DAGONVEC_AUDIO=1
endif
ifneq ($(filter scores_view,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) scores text_fields)
endif
ifneq ($(filter text_resident,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) resident text_fields)
AGONVEC_CPPFLAGS += -DAGONVEC_TEXT_RESIDENT=1
endif
ifneq ($(filter text_relative,$(AGONVEC_SELECTED)),)
AGONVEC_CPPFLAGS += -DAGONVEC_TEXT_RELATIVE=1
endif
ifneq ($(filter text_fields text_relative,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) text)
endif
ifneq ($(filter resident,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) plot)
else
AGONVEC_resident_group_SOURCES += src/resident_io.c
endif
ifneq ($(filter resident resident_group,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) vdp)
AGONVEC_CPPFLAGS += -DAGONVEC_RESIDENT=1
endif
ifneq ($(filter scoreedit_view,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) scoreedit text)
endif
ifneq ($(filter scoreedit,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) scores)
endif
ifneq ($(filter input_cli,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) cli input)
AGONVEC_CPPFLAGS += -DAGONVEC_INPUT_CLI=1
endif
ifneq ($(filter input_auto,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) input)
endif
ifneq ($(filter scorestore,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) scorecodec)
AGONVEC_CPPFLAGS += -DAGONVEC_SCORESTORE=1
endif
ifneq ($(filter scorecodec,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) decimal scores)
endif
ifneq ($(filter text,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) display font plot)
endif
ifneq ($(filter benchmark,$(AGONVEC_SELECTED)),)
ifneq ($(CONFIG),development)
$(error agonvec benchmark requires CONFIG=development)
endif
AGONVEC_CPPFLAGS += -DAGONVEC_BENCHMARK=1 -DAGONVEC_CLI_OPTIONAL_VALUES=1
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) cli)
endif
# The common seed option uses the bounded decimal parser.
ifneq ($(filter cli,$(AGONVEC_SELECTED)),)
AGONVEC_SELECTED := $(sort $(AGONVEC_SELECTED) decimal)
endif
AGONVEC_SOURCES := $(foreach m,$(AGONVEC_SELECTED),\
    $(addprefix $(AGONVEC_ROOT)/,$(AGONVEC_$(m)_SOURCES)))
