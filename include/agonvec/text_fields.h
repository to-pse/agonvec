/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEXT_FIELDS_H
#define AGONVEC_TEXT_FIELDS_H

#include <agonvec/text.h>
#ifdef AGONVEC_TEXT_RESIDENT
#include <agonvec/resident.h>
#endif

/* Zero-initialize and share one field across lines of the same size. */
typedef struct {
    av_text_size size;
#ifdef AGONVEC_TEXT_RESIDENT
    av_resident bank;
#endif
} av_text_field;

/* Direct initialization. Release any resident bank first. The writer
 * follows av_text_write's span, alignment and rollback contract. */
#ifdef AGONVEC_TEXT_RESIDENT
bool av_text_field_init(av_text_field *field, const av_display *display, unsigned height);
av_text_result av_text_field_write(av_plot_writer *w, const av_text_field *field,
                                   const av_text_layout *layout, const char *text, size_t length);
#else
static inline bool av_text_field_init(av_text_field *field, const av_display *display,
                                      unsigned height)
{
    return av_text_prepare(&field->size, display, height);
}

static inline av_text_result av_text_field_write(av_plot_writer *w, const av_text_field *field,
                                                const av_text_layout *layout,
                                                const char *text, size_t length)
{
    return av_text_write(w, &field->size, layout, text, length);
}
#endif

/* Decimal, padded with leading zeroes to at least minimum (0..10) digits.
 * The complete value is always shown. */
av_text_result av_text_field_number(av_plot_writer *w, const av_text_field *field,
                                    const av_text_layout *layout, uint32_t value, unsigned minimum);

#endif
