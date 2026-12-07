#ifndef PRETTY_PRINT_H
#define PRETTY_PRINT_H

#include <stdbool.h>
#include <stdint.h>

/**
 * Draw expression text with Smart Compact Pretty-Print (superscripts, sqrt overbar,
 * pi, <=, >=, italic variables, upright function names) clipped to [clip_x, clip_x+clip_w].
 * Returns total rendered width in pixels and optionally writes cursor x position.
 */
int pretty_draw_expr(const char *text, uint8_t len, uint8_t cursor,
                     bool draw_cursor, int x, int y,
                     int clip_x, int clip_y, int clip_w, int clip_h,
                     uint8_t color, int *out_cursor_x);

/** Measure pixel X offset of cursor from start of expression text. */
int pretty_measure_cursor(const char *text, uint8_t len, uint8_t cursor);

#endif /* PRETTY_PRINT_H */
