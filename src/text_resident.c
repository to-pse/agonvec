/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Relative glyphs and MOVE/CALL from AGONOIDS src/vectorfont.c. */
#include <agonvec/text_resident.h>
#include "plot_internal.h"
#include "text_internal.h"

/* One-based bank slots, not paths. Space never occupies an ID. */
static const uint8_t slots[] = {
    ['0'-'!'] = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
    ['A'-'!'] = 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,
                24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36,
    ['.'-'!'] = 37, ['-'-'!'] = 38, ['!'-'!'] = 39, ['?'-'!'] = 40,
    ['*'-'!'] = 41, ['/'-'!'] = 42, [':'-'!'] = 43, ['^'-'!'] = 44,
    ['&'-'!'] = 45, [','-'!'] = 46, [';'-'!'] = 47
};

/* Compile the direct geometry at the origin, then convert in place.
 * All local endpoints are nonnegative and fit one byte. DOT_FILL is
 * already relative and leaves the pen at the bottom right. */
static void relative(uint8_t *p, const uint8_t *end)
{
    int x = 0, y = 0;
    for (; p < end; p += 6) {
        if (p[1] == AV_PLOT_DOT_FILL) {
            x += p[2];
            y += p[4];
        } else {
            int nx = p[2], ny = p[4];
            av_plot_pack(p, p[1] - 4, nx - x, ny - y);
            x = nx;
            y = ny;
        }
    }
}

static bool init(av_text_field *field, av_vdp *vdp, unsigned first,
                 const av_display *display, unsigned height, unsigned count, bool exclusive)
{
    if (!field || !display ||
        (count != AV_TEXT_DIGITS && count != AV_TEXT_CORE && count != AV_TEXT_ALL) ||
        height < AV_FONT_MIN_HEIGHT || height > AV_FONT_MAX_HEIGHT) return false;
    bool planned = exclusive ? av_resident_init_exclusive(&field->bank, vdp, first, count)
                             : av_resident_init(&field->bank, vdp, first, count);
    if (!planned || !av_text_prepare(&field->size, display, height)) return false;
    uint8_t data[AV_TEXT_MAX_GLYPH_BYTES];
    av_plot_writer w;
    av_plot_init(&w, data, sizeof data);
    for (unsigned i = 1; i <= count; ++i) {
        unsigned j = 0;
        while (j < sizeof slots && slots[j] != i) ++j;
        if (j == sizeof slots) return false;
        av_plot_reset(&w);
        /* The bounded writer emits only complete six-byte PLOTs. */
        if (av_text_glyph(&w, &field->size, av_font_lookup('!' + j), 0, 0) != AV_TEXT_OK ||
            !av_plot_size(&w))
            return false;
        relative(data, w.next);
        if (!av_resident_upload(&field->bank, data, av_plot_size(&w))) return false;
    }
    return true;
}

bool av_text_resident_init(av_text_field *field, av_vdp *vdp, unsigned first,
                           const av_display *display, unsigned height, unsigned count)
{
    return init(field, vdp, first, display, height, count, false);
}

bool av_text_resident_init_exclusive(av_text_field *field, av_vdp *vdp, unsigned first,
                                     const av_display *display, unsigned height, unsigned count)
{
    return init(field, vdp, first, display, height, count, true);
}

/* Inclusive PLOT endpoints of a cell or a whole row, extent < 65536. */
static inline bool axis_fits(int origin, unsigned extent)
{
    return (unsigned)(origin - INT16_MIN) < (UINT16_MAX + 1u) - extent;
}

av_text_result av_text_resident_write(av_plot_writer *w, const av_text_field *field,
                                      const av_text_layout *layout, const char *text, size_t length)
{
    const av_text_size *size = &field->size;
    const av_resident *bank = &field->bank;
    if (bank->status != AV_RESIDENT_READY || length > AV_FONT_MAX_LENGTH) return AV_TEXT_RANGE;
    if (!length) return AV_TEXT_OK;

    uint8_t advance = size->metrics.advance;
    /* At most 254 * 62. The same span gives both the nonempty text
     * extent for alignment and the last logical cell origin. */
    unsigned span = av_font_cell_x(&size->metrics, length - 1);
    int dx = layout->dx + av_font_offset(span + size->metrics.width, layout->horizontal);
    int y = av_display_y(layout->y, av_font_offset(size->metrics.height, layout->vertical));
    /* A bad row rejects the first visible cell, never a skipped one. */
    uint8_t limit = axis_fits(y, size->metrics.height) ? bank->count : 0;
    int origin = layout->x;
    /* With unit X scale the first and last cells bound every offset and
     * endpoint. Outside that proof, check only the cells actually drawn. */
    bool linear = !size->display.wide && axis_fits(dx, span) &&
                  axis_fits(origin + dx, span + size->x[AV_FONT_GRID_WIDTH]);
    unsigned base = bank->first;
    uint8_t *p = w->next;
    for (uint8_t left = length; left; --left, dx += advance) {
        char c = *text++;
        if (c == ' ') continue;
        uint8_t index = (uint8_t)(c - '!');
        uint8_t slot = index < sizeof slots ? slots[index] : 0;
        if (!slot) {
            if (layout->policy != AV_TEXT_QUESTION) continue;
            slot = slots['?'-'!'];
        }
        if (slot > AV_TEXT_CORE && layout->policy == AV_TEXT_SKIP_EXTRA) continue;
        /* Slots are one-based. READY and slot <= count prove ID membership. */
        if (slot > limit) return AV_TEXT_RANGE;
        int x;
        if (linear) x = origin + dx;
        else {
            if ((unsigned)(dx - INT16_MIN) > UINT16_MAX) return AV_TEXT_RANGE;
            x = av_display_x(&size->display, origin, dx);
            if (!axis_fits(x, size->x[AV_FONT_GRID_WIDTH])) return AV_TEXT_RANGE;
        }
        if ((size_t)(w->end - p) < 12) return AV_TEXT_FULL;
        p = av_plot_pack(p, 4, x, y);
        p = av_plot_pack_call(p, base + slot - 1);
    }
    /* Only the cursor and pen validity change, and only on commit. */
    if (p != w->next) {
        w->next = p;
        av_plot_invalidate(w);
    }
    return AV_TEXT_OK;
}
