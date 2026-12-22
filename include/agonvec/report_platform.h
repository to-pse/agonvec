/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_REPORT_PLATFORM_H
#define AGONVEC_REPORT_PLATFORM_H

#include <agonvec/config.h>
#include <agonvec/csv.h>

/* platform, emulator, host_os, host_arch; unknown values stay empty. */
bool av_report_platform_emit(av_csv_writer *w, const av_config *config);
const char *av_report_platform_token(av_platform value);
const char *av_report_emulator_token(av_emulator value);
const char *av_report_os_token(av_host_os value);
const char *av_report_arch_token(av_host_arch value);

#endif
