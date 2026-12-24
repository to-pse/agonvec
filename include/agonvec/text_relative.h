/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEXT_RELATIVE_H
#define AGONVEC_TEXT_RELATIVE_H

#include <agonvec/text.h>

/* Append a reusable program from local (0,0), without a cell MOVE.
 * A known pen supplies the raster origin; an unknown pen stays unknown.
 * Reset the writer between independent programs. NULL and space emit nothing. */
av_text_result av_text_glyph_relative(av_plot_writer *w, const av_text_size *size,
                                      av_glyph glyph);

/* Same layout, bounds and atomic append contract as av_text_write.
 * Each visible cell starts with an absolute MOVE, then its relative program.
 * Allow up to 6 + AV_TEXT_MAX_GLYPH_BYTES bytes per cell. */
av_text_result av_text_write_relative(av_plot_writer *w, const av_text_size *size,
                                      const av_text_layout *layout, const char *text, size_t length);

#endif
