/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEXT_RESIDENT_H
#define AGONVEC_TEXT_RESIDENT_H

#include <agonvec/text_fields.h>

enum { AV_TEXT_DIGITS = 10, AV_TEXT_CORE = 45, AV_TEXT_ALL = 47 };

/* Select one of the counts above. CORE excludes comma and semicolon.
 * Release field->bank after use, including partial setup. */
bool av_text_resident_init(av_text_field *field, av_vdp *vdp, unsigned first,
                           const av_display *display, unsigned height, unsigned count);

/* As above, but overwrites caller-reserved IDs without ownership or
 * length checks. See av_resident_init_exclusive. */
bool av_text_resident_init_exclusive(av_text_field *field, av_vdp *vdp, unsigned first,
                                     const av_display *display, unsigned height, unsigned count);

#endif
