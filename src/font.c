/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Stroke geometry from AGONOIDS src/vectorfont.c (f522c674) and
 * AGONZONE src/vector_hud.inc (dce0d218). */
#include <agonvec/font.h>

/* One byte per event: row in the high nibble, dot flag and column below. */
#define P(x,y) (((y) << 4) | (x))
#define D(y) (P(2,y) | 8)
#define LIFT 0xfe
#define END 0xff

static const uint8_t symbols[] = {
    /* space */ END,
    /* ! */ P(2,0), P(2,4), LIFT, D(6), END,
    /* & */ P(4,6), P(0,1), P(1,0), P(3,0), P(4,1), P(1,3), P(0,4), P(0,5), P(1,6), P(2,6), P(4,4), END,
    /* * */ P(2,1), P(2,5), LIFT, P(0,2), P(4,4), LIFT, P(4,2), P(0,4), END,
    /* , */ D(5), LIFT, P(2,5), P(1,6), END,
    /* - */ P(1,3), P(3,3), END,
    /* . */ D(6), END,
    /* / */ P(0,6), P(4,0), END,
    /* 0 */ P(1,0), P(3,0), P(4,1), P(4,5), P(3,6), P(1,6), P(0,5), P(0,1), P(1,0), LIFT, P(0,5), P(4,1), END,
    /* 1 */ P(0,1), P(2,0), P(2,6), LIFT, P(0,6), P(4,6), END,
    /* 2 */ P(0,1), P(1,0), P(3,0), P(4,1), P(4,2), P(0,6), P(4,6), END,
    /* 3 */ P(0,0), P(4,0), P(2,3), P(3,3), P(4,4), P(4,5), P(3,6), P(0,6), END,
    /* 4 */ P(3,0), P(0,4), P(4,4), LIFT, P(3,0), P(3,6), END,
    /* 5 */ P(4,0), P(0,0), P(0,3), P(3,3), P(4,4), P(4,5), P(3,6), P(0,6), END,
    /* 6 */ P(4,0), P(1,0), P(0,1), P(0,5), P(1,6), P(3,6), P(4,5), P(4,4), P(3,3), P(0,3), END,
    /* 7 */ P(0,0), P(4,0), P(1,6), END,
    /* 8 */ P(1,0), P(3,0), P(4,1), P(4,2), P(3,3), P(1,3), P(0,4), P(0,5), P(1,6),
            P(3,6), P(4,5), P(4,4), P(3,3), LIFT, P(1,3), P(0,2), P(0,1), P(1,0), END,
    /* 9 */ P(4,3), P(1,3), P(0,2), P(0,1), P(1,0), P(3,0), P(4,1), P(4,5), P(3,6), P(0,6), END,
    /* : */ D(2), LIFT, D(5), END,
    /* ; */ D(2), LIFT, D(5), LIFT, P(2,5), P(1,6), END,
    /* ? */ P(0,1), P(1,0), P(3,0), P(4,1), P(4,2), P(2,4), LIFT, D(6), END
};

static const uint8_t letters[] = {
    /* A */ P(0,6), P(2,0), P(4,6), LIFT, P(1,4), P(3,4), END,
    /* B */ P(0,6), P(0,0), P(3,0), P(4,1), P(4,2), P(3,3), P(0,3), LIFT, P(3,3), P(4,4), P(4,5), P(3,6), P(0,6), END,
    /* C */ P(4,0), P(1,0), P(0,1), P(0,5), P(1,6), P(4,6), END,
    /* D */ P(0,6), P(0,0), P(2,0), P(4,2), P(4,4), P(2,6), P(0,6), END,
    /* E */ P(4,0), P(0,0), P(0,6), P(4,6), LIFT, P(0,3), P(3,3), END,
    /* F */ P(0,6), P(0,0), P(4,0), LIFT, P(0,3), P(3,3), END,
    /* G */ P(4,0), P(1,0), P(0,1), P(0,5), P(1,6), P(4,6), P(4,3), P(2,3), END,
    /* H */ P(0,0), P(0,6), LIFT, P(4,0), P(4,6), LIFT, P(0,3), P(4,3), END,
    /* I */ P(0,0), P(4,0), LIFT, P(2,0), P(2,6), LIFT, P(0,6), P(4,6), END,
    /* J */ P(4,0), P(4,5), P(3,6), P(1,6), P(0,5), P(0,4), END,
    /* K */ P(0,0), P(0,6), LIFT, P(4,0), P(0,3), P(4,6), END,
    /* L */ P(0,0), P(0,6), P(4,6), END,
    /* M */ P(0,6), P(0,0), P(2,3), P(4,0), P(4,6), END,
    /* N */ P(0,6), P(0,0), P(4,6), P(4,0), END,
    /* O */ P(1,0), P(3,0), P(4,1), P(4,5), P(3,6), P(1,6), P(0,5), P(0,1), P(1,0), END,
    /* P */ P(0,6), P(0,0), P(3,0), P(4,1), P(4,2), P(3,3), P(0,3), END,
    /* Q */ P(1,0), P(3,0), P(4,1), P(4,5), P(3,6), P(1,6), P(0,5), P(0,1), P(1,0), LIFT, P(2,4), P(4,6), END,
    /* R */ P(0,6), P(0,0), P(3,0), P(4,1), P(4,2), P(3,3), P(0,3), LIFT, P(2,3), P(4,6), END,
    /* S */ P(4,0), P(1,0), P(0,1), P(0,2), P(1,3), P(3,3), P(4,4), P(4,5), P(3,6), P(0,6), END,
    /* T */ P(0,0), P(4,0), LIFT, P(2,0), P(2,6), END,
    /* U */ P(0,0), P(0,5), P(1,6), P(3,6), P(4,5), P(4,0), END,
    /* V */ P(0,0), P(2,6), P(4,0), END,
    /* W */ P(0,0), P(1,6), P(2,3), P(3,6), P(4,0), END,
    /* X */ P(0,0), P(4,6), LIFT, P(4,0), P(0,6), END,
    /* Y */ P(0,0), P(2,3), P(4,0), LIFT, P(2,3), P(2,6), END,
    /* Z */ P(0,0), P(4,0), P(0,6), P(4,6), END,
    /* ^ */ P(0,4), P(2,0), P(4,4), END
};

/* One-based starts in the two streams. Unassigned ASCII slots stay zero. */
static const uint8_t offsets[] = {
    [' '-' '] = 1, ['!'-' '] = 2, ['&'-' '] = 7, ['*'-' '] = 19,
    [','-' '] = 28, ['-'-' '] = 33, ['.'-' '] = 36, ['/'-' '] = 38,
    ['0'-' '] = 41, 54, 61, 69, 78, 85, 94, 105, 109, 128,
    [':'-' '] = 139, [';'-' '] = 143, ['?'-' '] = 150,
    ['A'-' '] = 1, 8, 22, 29, 37, 45, 52, 61, 70, 79, 86, 93, 97,
                103, 108, 118, 126, 139, 150, 161, 167, 174, 178, 184, 190, 197,
    ['^'-' '] = 202
};

_Static_assert(sizeof symbols <= UINT8_MAX && sizeof letters <= UINT8_MAX, "Font offset overflow");

av_glyph av_font_lookup(char character)
{
    uint8_t i = (uint8_t)(character - ' ');
    if (i >= sizeof offsets) return NULL;
    uint8_t offset = offsets[i];
    if (!offset) return NULL;
    return (i >= 'A' - ' ' ? letters : symbols) + (offset - 1);
}

bool av_font_init(av_font_metrics *metrics, unsigned height)
{
    if (height < AV_FONT_MIN_HEIGHT || height > AV_FONT_MAX_HEIGHT) return false;
    /* h - ceil(h/3) and h - ceil(h/6) share one small division. */
    uint8_t third = (height + 2) / 3;
    metrics->height = height;
    metrics->width = height - third;
    metrics->advance = height + 2 - ((third + 1) >> 1);
    return true;
}

bool av_font_measure(const av_font_metrics *metrics, size_t length, av_font_extent *out)
{
    if (length > AV_FONT_MAX_LENGTH) return false;
    /* Maximum: 254 * 62 + 48 = 15796. Narrow only after the length check. */
    out->width = length ? (uint16_t)(length - 1) * metrics->advance + metrics->width : 0;
    out->height = length ? metrics->height : 0;
    return true;
}
