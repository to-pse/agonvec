/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEXT_INTERNAL_H
#define AGONVEC_TEXT_INTERNAL_H

#include <agonvec/text.h>

static inline bool av_text_fits(const av_text_size *size, int x, int y)
{
    return (unsigned)(x - INT16_MIN) < (UINT16_MAX + 1u) - size->x[AV_FONT_GRID_WIDTH] &&
           (unsigned)(y - INT16_MIN) < (UINT16_MAX + 1u) - size->metrics.height;
}

#ifdef AGONVEC_TEXT_RESIDENT
#include <agonvec/text_fields.h>
av_text_result av_text_resident_write(av_plot_writer *w, const av_text_field *field,
                                      const av_text_layout *layout, const char *text, size_t length);
#endif

#endif
