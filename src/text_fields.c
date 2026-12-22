/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/text_fields.h>
#include "text_internal.h"

#ifdef AGONVEC_TEXT_RESIDENT
bool av_text_field_init(av_text_field *field, const av_display *display, unsigned height)
{
    if (field->bank.status != AV_RESIDENT_EMPTY) return false;
    if (!av_text_prepare(&field->size, display, height)) return false;
    field->bank.count = 0;
    return true;
}

av_text_result av_text_field_write(av_plot_writer *w, const av_text_field *field,
                                   const av_text_layout *layout, const char *text, size_t length)
{
    if (field->bank.count) return av_text_resident_write(w, field, layout, text, length);
    return av_text_write(w, &field->size, layout, text, length);
}
#endif

av_text_result av_text_field_number(av_plot_writer *w, const av_text_field *field,
                                    const av_text_layout *layout, uint32_t value, unsigned minimum)
{
    if (minimum > 10) return AV_TEXT_RANGE;
    char digits[10];
    unsigned first = sizeof digits;
    do {
        digits[--first] = '0' + value % 10;
        value /= 10;
    } while (value);
    while (first > sizeof digits - minimum) digits[--first] = '0';
    return av_text_field_write(w, field, layout, digits + first, sizeof digits - first);
}
