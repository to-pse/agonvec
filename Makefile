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
ADDON ?= ../agonruntime-addon
adl_cc := $(ADL_PREFIX)/bin/ez80-none-elf-clang
adl_ld := $(ADL_PREFIX)/bin/ez80-none-elf-ld
adl_script := $(ADL_PREFIX)/config/linker.conf
common := -std=c11 -Wall -Wextra -Werror -MMD -MP $(profile) $(AGONVEC_CPPFLAGS)
adl_flags := -target ez80-none-elf -DAGONDEV -nostdinc -isystem $(ADL_PREFIX)/include \
             -mllvm -z80-gas-style -mllvm -z80-print-zero-offset -Wa,-march=ez80+full -Oz

# Different selections must never reuse a previously linked smoke program.
modules := $(AGONVEC_SELECTED)
space := $(subst ,, )
selection := $(if $(modules),/$(subst $(space),-,$(modules)),/none)
ifeq ($(modules),config)
selection :=
endif
host_dir := build/host/$(CONFIG)$(selection)
adl_dir := build/adl/$(CONFIG)$(selection)
sources := $(patsubst $(AGONVEC_ROOT)/%,%,$(AGONVEC_SOURCES))
host_sources := $(filter-out $(AGONVEC_audio_SOURCES) $(AGONVEC_mos_env_SOURCES) $(AGONVEC_scorestore_SOURCES) \
                            $(AGONVEC_audio_external_SOURCES) \
                            $(AGONVEC_input_SOURCES) $(AGONVEC_vdp_SOURCES) \
                            $(AGONVEC_rng_SOURCES) $(AGONVEC_rng16_SOURCES) \
                            $(AGONVEC_resident_SOURCES) $(AGONVEC_resident_group_SOURCES) \
                            $(AGONVEC_csv_SOURCES) $(AGONVEC_csv_wide_SOURCES) \
                            $(AGONVEC_report_meta_SOURCES) $(AGONVEC_report_platform_SOURCES) \
                            $(AGONVEC_benchmark_csv_SOURCES),$(sources))
ifneq ($(filter text_resident,$(modules)),)
# These objects need the MOS fixture in test-text21, like resident itself.
host_sources := $(filter-out src/text_resident.c src/text_fields.c src/scores_view.c,$(host_sources))
endif
ifneq ($(filter input,$(modules)),)
host_sources += $(AGONVEC_input_HOST_SOURCES)
endif
ifneq ($(filter rng,$(modules)),)
host_sources += $(AGONVEC_rng_HOST_SOURCES)
endif
ifneq ($(filter rng16,$(modules)),)
host_sources += $(AGONVEC_rng16_HOST_SOURCES)
endif
host_objs := $(addprefix $(host_dir)/,$(host_sources:.c=.o) tests/host/smoke.o)
adl_objs := $(addprefix $(adl_dir)/,$(addsuffix .o,$(basename $(sources))))
adl_programs := smoke
ifneq ($(filter csv,$(modules)),)
adl_programs += csv25 csvfull
# The standalone SDK has no status-preserving write. Use the addon bridge.
adl_objs += $(adl_dir)/rt_ffs_write.o
$(adl_dir)/src/csv.o: common += -I$(ADDON)/include
$(adl_dir)/rt_ffs_write.o: $(ADDON)/src/rt_ffs_write.src $(ADDON)/include/agon/mos.inc
	@mkdir -p $(@D)
	$(ADL_PREFIX)/bin/ez80-none-elf-as -march=ez80+full -I $(ADDON)/include $< -o $@

csv_test_objs := $(addprefix $(host_dir)/,tests/host/csv.o src/csv.o)
$(csv_test_objs): common += -Itests/host/csv
ifneq ($(filter csv,$(AGONVEC_MODULES)),)
test: test-csv
endif
.PHONY: test-csv
test-csv: $(host_dir)/test-csv
	$<
$(host_dir)/test-csv: $(csv_test_objs)
	$(HOST_CC) $^ -o $@
-include $(csv_test_objs:.o=.d)
report_host := $(host_dir)/tests/host/report_io.o $(host_dir)/src/csv.o
$(host_dir)/tests/host/report_io.o: common += -Itests/host/csv
-include $(host_dir)/tests/host/report_io.d
endif
ifneq ($(filter csv_wide,$(modules)),)
adl_programs += wide
wide_objs := $(addprefix $(host_dir)/,tests/adl/wide.o src/csv_wide.o src/csv_ratio.o)
$(host_dir)/wide_vectors.inc: tests/host/wide_vectors.py
	@mkdir -p $(@D)
	python3 $< > $@
$(host_dir)/tests/adl/wide.o $(adl_dir)/tests/adl/wide.o: common += -I$(host_dir)
$(host_dir)/tests/adl/wide.o $(adl_dir)/tests/adl/wide.o: $(host_dir)/wide_vectors.inc
$(host_dir)/test-wide: $(wide_objs) $(report_host)
	$(HOST_CC) $^ -o $@
.PHONY: test-wide
test: test-wide
test-wide: $(host_dir)/test-wide
	$<
-include $(wide_objs:.o=.d)
endif
ifneq ($(filter report_platform,$(modules)),)
meta_objs := $(report_host) $(host_dir)/src/report_platform.o
ifneq ($(filter report_meta,$(modules)),)
meta_objs += $(host_dir)/src/report_meta.o
$(host_dir)/tests/host/report_meta.o: common += -DTEST_META
endif
$(host_dir)/test-meta: $(host_dir)/tests/host/report_meta.o $(meta_objs)
	$(HOST_CC) $^ -o $@
.PHONY: test-meta
test: test-meta
test-meta: $(host_dir)/test-meta
	$<
-include $(meta_objs:.o=.d) $(host_dir)/tests/host/report_meta.d
endif
ifneq ($(filter benchmark_csv,$(modules)),)
adl_programs += ao az
bcsv_objs := $(meta_objs) $(addprefix $(host_dir)/src/,benchmark_csv.o csv_wide.o csv_ratio.o)
bcsv_bins := $(addprefix $(host_dir)/,ao az)
$(bcsv_bins): $(host_dir)/%: $(host_dir)/tests/adl/%.o $(bcsv_objs)
	$(HOST_CC) $^ -o $@
.PHONY: test-bcsv
test: test-bcsv test-report-build
test-bcsv: $(bcsv_bins)
	python3 -B tests/host/check_bcsv.py $^
-include $(host_dir)/src/benchmark_csv.d $(host_dir)/tests/adl/ao.d $(host_dir)/tests/adl/az.d
endif
.PHONY: test-report-build
test-report-build:
	python3 -B tests/host/report_build.py
ifeq ($(modules),config mos_env)
adl_programs += env04
endif
ifeq ($(modules),cli config decimal mos_env)
adl_programs += cli05
endif
ifneq ($(filter benchmark,$(modules)),)
adl_programs += bench06 bench07
endif
ifneq ($(filter clock stats,$(modules)),)
adl_programs += clock16
endif
ifneq ($(filter clock,$(modules)),)
$(adl_dir)/tests/adl/clock16.o: common += -DTEST_CLOCK
endif
ifneq ($(filter stats,$(modules)),)
$(adl_dir)/tests/adl/clock16.o: common += -DTEST_STATS
endif
ifneq ($(filter input,$(modules)),)
adl_programs += input17
endif
ifneq ($(filter input_auto,$(modules)),)
$(adl_dir)/tests/adl/input17.o $(host_dir)/tests/host/input.o: common += -DTEST_INPUT_AUTO
endif
ifneq ($(filter plot,$(modules)),)
adl_programs += plot09
endif
ifneq ($(filter display,$(modules)),)
adl_programs += display10
endif
ifneq ($(filter font,$(modules)),)
adl_programs += font11
endif
ifneq ($(filter text,$(modules)),)
adl_programs += text12
endif
ifneq ($(filter scores,$(modules)),)
adl_programs += scores13
endif
ifneq ($(filter scorecodec,$(modules)),)
adl_programs += codec14
endif
ifneq ($(filter scorestore,$(modules)),)
adl_programs += store15
endif
ifneq ($(filter scoreedit,$(modules)),)
adl_programs += edit18
endif
ifneq ($(filter scoreedit_view,$(modules)),)
$(adl_dir)/tests/adl/edit18.o $(host_dir)/tests/host/scoreedit.o: common += -DTEST_SCOREEDIT_VIEW
endif
ifneq ($(filter vdp,$(modules)),)
adl_programs += vdp19
$(adl_dir)/vdp19.bin: test_wrap := --wrap=_mos_puts
endif
ifneq ($(filter audio,$(modules)),)
adl_programs += audio22
$(adl_dir)/audio22.bin: test_wrap := --wrap=_mos_puts
endif
ifneq ($(filter audio_external,$(modules)),)
adl_programs += audio30
$(adl_dir)/audio30.bin: test_wrap := --wrap=_mos_puts --wrap=_av_vdp_now
external_test_objs := $(addprefix $(host_dir)/,tests/host/audio_external.o src/audio_external.o src/vdp.o)
$(host_dir)/src/audio_external.o $(host_dir)/tests/host/audio_external.o: common += -Itests/host/vdp
test: test-audio-external
.PHONY: test-audio-external
test-audio-external: $(host_dir)/test-audio-external
	$<
$(host_dir)/test-audio-external: $(external_test_objs)
	$(HOST_CC) $^ -Wl,--wrap=av_vdp_now -o $@
-include $(external_test_objs:.o=.d)
endif
ifneq ($(filter rng rng16,$(modules)),)
adl_programs += rng23
endif
ifneq ($(filter rng,$(modules)),)
$(adl_dir)/tests/adl/rng23.o: common += -DTEST_RNG
rng_test_objs := $(addprefix $(host_dir)/,tests/host/rng.o src/rng.o)
test: test-rng
.PHONY: test-rng
test-rng: $(host_dir)/test-rng
	$<
$(host_dir)/test-rng: $(rng_test_objs)
	$(HOST_CC) $^ -o $@
-include $(rng_test_objs:.o=.d)
endif
ifneq ($(filter rng16,$(modules)),)
$(adl_dir)/tests/adl/rng23.o: common += -DTEST_RNG16
rng16_test_objs := $(addprefix $(host_dir)/,tests/host/rng16.o src/rng16.o)
test: test-rng16
.PHONY: test-rng16
test-rng16: $(host_dir)/test-rng16
	$<
$(host_dir)/test-rng16: $(rng16_test_objs)
	$(HOST_CC) $^ -o $@
-include $(rng16_test_objs:.o=.d)
endif
ifneq ($(filter resident,$(modules)),)
adl_programs += res20
$(adl_dir)/res20.bin: test_wrap := --wrap=_mos_puts --wrap=_av_vdp_cursor
endif
ifneq ($(filter resident_group,$(modules)),)
adl_programs += res28
$(adl_dir)/res28.bin: test_wrap := --wrap=_mos_puts
group_test_objs := $(addprefix $(host_dir)/,tests/host/resident_group.o src/resident_group.o src/resident_io.o src/vdp.o)
$(host_dir)/src/resident_group.o $(host_dir)/tests/host/resident_group.o: common += -Itests/host/vdp
test: test-resident-group
.PHONY: test-resident-group
test-resident-group: $(host_dir)/test-resident-group
	$<
$(host_dir)/test-resident-group: $(group_test_objs)
	$(HOST_CC) $^ -o $@
-include $(group_test_objs:.o=.d)
endif
ifneq ($(filter text_fields,$(modules)),)
adl_programs += text21
text21_objs := $(addprefix $(host_dir)/,tests/host/text21.o src/text_fields.o src/text.o \
                           src/display.o src/font.o src/plot.o)
ifneq ($(filter scores_view,$(modules)),)
text21_objs += $(host_dir)/src/scores_view.o $(host_dir)/src/scores.o
$(adl_dir)/tests/adl/text21.o $(host_dir)/tests/host/text21.o: common += -DTEST_SCORES_VIEW
endif
ifneq ($(filter text_resident,$(modules)),)
text21_objs += $(addprefix $(host_dir)/src/,text_resident.o resident.o resident_io.o vdp.o)
$(host_dir)/tests/host/text21.o: common += -Itests/host/vdp
$(adl_dir)/text21.bin: test_wrap := --wrap=_mos_puts --wrap=_av_vdp_cursor
endif
test: test-text21
.PHONY: test-text21
test-text21: $(host_dir)/test-text21
	$<
$(host_dir)/test-text21: $(text21_objs)
	$(HOST_CC) $^ -o $@
-include $(text21_objs:.o=.d)
endif
adl_bins := $(addprefix $(adl_dir)/,$(addsuffix .bin,$(adl_programs)))

.PHONY: all host adl test clean inputtest residenttest texttest audiotest
all: host adl
host: $(host_dir)/smoke
adl: $(adl_bins)
test: host
	$(host_dir)/smoke

# Resolve the interactive program's own modules without changing other goals.
inputtest:
	$(MAKE) AGONVEC_MODULES="input_auto input_cli" build/adl/$(CONFIG)/inputtest.bin

audiotest:
	$(MAKE) AGONVEC_MODULES=audio build/adl/$(CONFIG)/audiotest.bin

ifneq ($(filter audio,$(modules)),)
audiotest_bin := build/adl/$(CONFIG)/audiotest.bin
$(audiotest_bin): $(adl_dir)/tests/interactive/audiotest.o
-include $(adl_dir)/tests/interactive/audiotest.d

audio_test_objs := $(addprefix $(host_dir)/,tests/host/audio.o src/audio.o src/vdp.o)
$(host_dir)/tests/host/audio.o: common += -Itests/host/vdp
test: test-audio
.PHONY: test-audio
test-audio: $(host_dir)/test-audio
	$<
$(host_dir)/test-audio: $(audio_test_objs)
	$(HOST_CC) $^ -o $@
-include $(audio_test_objs:.o=.d)
endif

residenttest:
	$(MAKE) AGONVEC_MODULES=resident build/adl/$(CONFIG)/residenttest.bin

texttest:
	$(MAKE) AGONVEC_MODULES="text_resident scores_view scoreedit_view" build/adl/$(CONFIG)/texttest.bin

ifeq ($(filter scoreedit_view scores_view text_resident,$(modules)),scoreedit_view scores_view text_resident)
texttest_bin := build/adl/$(CONFIG)/texttest.bin
$(texttest_bin): $(adl_dir)/tests/interactive/texttest.o
-include $(adl_dir)/tests/interactive/texttest.d
endif

ifneq ($(filter resident,$(modules)),)
residenttest_bin := build/adl/$(CONFIG)/residenttest.bin
$(residenttest_bin): $(adl_dir)/tests/interactive/residenttest.o
-include $(adl_dir)/tests/interactive/residenttest.d

resident_test_objs := $(addprefix $(host_dir)/,tests/host/resident.o src/resident.o src/resident_io.o src/vdp.o src/plot.o)
$(host_dir)/tests/host/resident.o: common += -Itests/host/vdp
test: test-resident
.PHONY: test-resident
test-resident: $(host_dir)/test-resident
	$<

$(host_dir)/test-resident: $(resident_test_objs)
	$(HOST_CC) $^ -o $@
-include $(resident_test_objs:.o=.d)
endif

ifeq ($(filter input_auto input_cli,$(modules)),input_auto input_cli)
inputtest_bin := build/adl/$(CONFIG)/inputtest.bin
$(inputtest_bin): $(adl_dir)/tests/interactive/inputtest.o
-include $(adl_dir)/tests/interactive/inputtest.d
endif

ifneq ($(filter vdp,$(modules)),)
vdp_test_objs := $(addprefix $(host_dir)/,tests/host/vdp.o src/vdp.o src/plot.o)
$(host_dir)/src/vdp.o $(host_dir)/tests/host/vdp.o: common += -Itests/host/vdp
test: test-vdp
.PHONY: test-vdp
test-vdp: $(host_dir)/test-vdp
	$<

$(host_dir)/test-vdp: $(vdp_test_objs)
	$(HOST_CC) $^ -o $@
-include $(vdp_test_objs:.o=.d)
endif

ifneq ($(filter scoreedit,$(modules)),)
edit_test_objs := $(host_dir)/tests/host/scoreedit.o $(host_dir)/src/scoreedit.o $(host_dir)/src/scores.o
ifneq ($(filter scoreedit_view,$(modules)),)
edit_test_objs += $(addprefix $(host_dir)/src/,scoreedit_view.o display.o font.o plot.o text.o)
endif
test: test-scoreedit
.PHONY: test-scoreedit
test-scoreedit: $(host_dir)/test-scoreedit
	$<

$(host_dir)/test-scoreedit: $(edit_test_objs)
	$(HOST_CC) $^ -o $@
-include $(edit_test_objs:.o=.d)
endif

ifneq ($(filter input,$(modules)),)
input_test_objs := $(host_dir)/tests/host/input.o \
                   $(filter %/src/input.o %/src/input_auto.o %/src/input_cli.o \
                            %/src/cli.o %/src/decimal.o %/src/benchmark.o,$(host_objs))
test: test-input
.PHONY: test-input
test-input: $(host_dir)/test-input
	$<

$(host_dir)/test-input: $(input_test_objs)
	$(HOST_CC) $^ -o $@
-include $(input_test_objs:.o=.d)
endif

ifneq ($(filter clock,$(modules)),)
clock_test_objs := $(host_dir)/tests/host/clock.o $(host_dir)/src/clock.o
test: test-clock
.PHONY: test-clock
test-clock: $(host_dir)/test-clock
	$<

$(host_dir)/test-clock: $(clock_test_objs)
	$(HOST_CC) $^ -o $@
-include $(clock_test_objs:.o=.d)
endif

ifneq ($(filter stats,$(modules)),)
stats_test_objs := $(host_dir)/tests/host/stats.o $(host_dir)/src/stats.o
test: test-stats
.PHONY: test-stats
test-stats: $(host_dir)/test-stats
	$<

$(host_dir)/test-stats: $(stats_test_objs)
	$(HOST_CC) $^ -o $@
-include $(stats_test_objs:.o=.d)
endif

ifneq ($(filter scorestore,$(modules)),)
store_test_objs := $(addprefix $(host_dir)/,tests/host/scorestore.o src/scorestore.o src/scorecodec.o src/scores.o src/decimal.o)
$(host_dir)/src/scorestore.o $(host_dir)/tests/host/scorestore.o: common += -Itests/host/store
test: test-scorestore
.PHONY: test-scorestore
test-scorestore: $(host_dir)/test-scorestore
	$<

$(host_dir)/test-scorestore: $(store_test_objs)
	$(HOST_CC) $^ -o $@
-include $(store_test_objs:.o=.d)
endif

ifneq ($(filter scorecodec,$(modules)),)
codec_test_objs := $(addprefix $(host_dir)/,tests/host/scorecodec.o src/scorecodec.o src/scores.o src/decimal.o)
test: test-scorecodec
.PHONY: test-scorecodec
test-scorecodec: $(host_dir)/test-scorecodec
	$<

$(host_dir)/test-scorecodec: $(codec_test_objs)
	$(HOST_CC) $^ -o $@
-include $(codec_test_objs:.o=.d)
endif

ifneq ($(filter scores,$(modules)),)
scores_test_objs := $(host_dir)/tests/host/scores.o $(host_dir)/src/scores.o
test: test-scores
.PHONY: test-scores
test-scores: $(host_dir)/test-scores
	$<

$(host_dir)/test-scores: $(scores_test_objs)
	$(HOST_CC) $^ -o $@
-include $(scores_test_objs:.o=.d)
endif

ifneq ($(filter text,$(modules)),)
text_test_objs := $(addprefix $(host_dir)/,tests/host/text.o src/text.o src/display.o src/font.o src/plot.o)
ifneq ($(filter text_relative,$(modules)),)
text_test_objs += $(host_dir)/src/text_relative.o $(host_dir)/tests/host/text_relative.o
endif
test: test-text
.PHONY: test-text
test-text: $(host_dir)/test-text
	$<

$(host_dir)/test-text: $(text_test_objs)
	$(HOST_CC) $^ -o $@
-include $(text_test_objs:.o=.d)
endif

ifneq ($(filter font,$(modules)),)
font_test_objs := $(host_dir)/tests/host/font.o $(host_dir)/src/font.o
ifneq ($(filter display,$(modules)),)
font_test_objs += $(host_dir)/src/display.o
$(host_dir)/tests/host/font.o: common += -DTEST_DISPLAY
endif
test: test-font
.PHONY: test-font
test-font: $(host_dir)/test-font
	$<

$(host_dir)/test-font: $(font_test_objs)
	$(HOST_CC) $^ -o $@
-include $(font_test_objs:.o=.d)
endif

ifneq ($(filter display,$(modules)),)
display_test_objs := $(host_dir)/tests/host/display.o $(host_dir)/src/display.o
ifneq ($(filter plot,$(modules)),)
display_test_objs += $(host_dir)/src/plot.o
$(host_dir)/tests/host/display.o $(adl_dir)/tests/adl/display10.o: common += -DTEST_PLOT
endif
test: test-display
.PHONY: test-display
test-display: $(host_dir)/test-display
	$<

$(host_dir)/test-display: $(display_test_objs)
	$(HOST_CC) $^ -o $@
-include $(display_test_objs:.o=.d)
endif

ifneq ($(filter plot,$(modules)),)
plot_test_objs := $(host_dir)/tests/host/plot.o $(host_dir)/src/plot.o
test: test-plot
.PHONY: test-plot
test-plot: $(host_dir)/test-plot
	$<

$(host_dir)/test-plot: $(plot_test_objs)
	$(HOST_CC) $^ -o $@
-include $(plot_test_objs:.o=.d)
endif

ifneq ($(filter decimal,$(modules)),)
decimal_test_objs := $(host_dir)/tests/host/decimal.o $(host_dir)/src/decimal.o
test: test-decimal
.PHONY: test-decimal
test-decimal: $(host_dir)/test-decimal
	$<

$(host_dir)/test-decimal: $(decimal_test_objs)
	$(HOST_CC) $^ -o $@
-include $(decimal_test_objs:.o=.d)
endif

ifneq ($(filter cli,$(modules)),)
cli_test_objs := $(host_dir)/tests/host/cli.o $(host_dir)/src/cli.o $(host_dir)/src/decimal.o
ifneq ($(filter config,$(modules)),)
cli_test_objs += $(host_dir)/src/config.o
$(host_dir)/tests/host/cli.o: common += -DTEST_CONFIG
endif
test: test-cli
.PHONY: test-cli
test-cli: $(host_dir)/test-cli
	$<

$(host_dir)/test-cli: $(cli_test_objs)
	$(HOST_CC) $^ -o $@
-include $(cli_test_objs:.o=.d)
endif

ifneq ($(filter benchmark,$(modules)),)
benchmark_test_objs := $(addprefix $(host_dir)/,tests/host/benchmark.o src/benchmark.o src/cli.o src/decimal.o)
ifneq ($(filter config,$(modules)),)
benchmark_test_objs += $(host_dir)/src/config.o
$(host_dir)/tests/host/benchmark.o: common += -DTEST_CONFIG
endif
test: test-benchmark
.PHONY: test-benchmark
test-benchmark: $(host_dir)/test-benchmark $(host_dir)/test-benchmark-run
	$(host_dir)/test-benchmark
	$(host_dir)/test-benchmark-run

$(host_dir)/test-benchmark: $(benchmark_test_objs)
	$(HOST_CC) $^ -o $@
$(host_dir)/test-benchmark-run: $(host_dir)/tests/host/benchmark_run.o $(host_dir)/src/benchmark.o $(host_dir)/src/decimal.o
	$(HOST_CC) $^ -o $@
-include $(benchmark_test_objs:.o=.d) $(host_dir)/tests/host/benchmark_run.d
endif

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

ifneq ($(filter mos_env,$(modules)),)
mos_test_objs := $(host_dir)/tests/host/mos_env.o $(host_dir)/src/mos_env.o
test: test-mos-env
.PHONY: test-mos-env
test-mos-env: $(host_dir)/test-mos-env
	$<

$(host_dir)/test-mos-env: $(mos_test_objs)
	$(HOST_CC) $^ -o $@
-include $(mos_test_objs:.o=.d)
endif

$(host_dir)/%.o: %.c Makefile mk/agonvec.mk
	@mkdir -p $(@D)
	$(HOST_CC) $(common) -O2 -c $< -o $@

$(adl_dir)/%.o: %.c Makefile mk/agonvec.mk
	@mkdir -p $(@D)
	$(adl_cc) $(common) $(adl_flags) -c $< -o $@

$(adl_dir)/%.o: %.asm Makefile mk/agonvec.mk
	@mkdir -p $(@D)
	$(ADL_PREFIX)/bin/ez80-none-elf-as -march=ez80+full -I $(ADL_PREFIX)/include $< -o $@

$(host_dir)/smoke: $(host_objs)
	$(HOST_CC) $^ -o $@

# Only standalone ADL test programs link the SDK startup and runtime.
$(adl_bins): $(adl_dir)/%.bin: $(adl_dir)/tests/adl/%.o
$(adl_bins) $(inputtest_bin) $(residenttest_bin) $(texttest_bin) $(audiotest_bin): $(adl_objs) $(adl_script) $(ADL_PREFIX)/lib/libagon.a
	$(adl_ld) -defsym=RAM_START=0x040000 -defsym=RAM_SIZE=0x070000 \
	    -defsym=STACKTOP=0x0B0000 -defsym=_has_exit_handler=0 \
	    -T $(adl_script) --oformat binary -Map=$(@:.bin=.map) \
	    -o $@ $(test_wrap) $(filter %.o,$^) -L$(ADL_PREFIX)/lib -lagon
	$(ADL_PREFIX)/bin/agondev-setname $@ > /dev/null

clean:
	rm -rf build/host build/adl

-include $(host_objs:.o=.d) $(adl_objs:.o=.d)
-include $(addprefix $(adl_dir)/tests/adl/,$(addsuffix .d,$(adl_programs)))
