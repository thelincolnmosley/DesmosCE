#ifndef FAST_PLOT_H
#define FAST_PLOT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Draw a horizontal dashed line directly into 320x240 8bpp VRAM buffer.
 * dash_mask is an 8-bit pattern tested against (x & 7) (e.g. 0xF0 = 4px on, 4px off).
 */
void asm_hline_dashed(uint8_t *vbuf, int x1, int x2, int y, uint8_t color, uint8_t dash_mask);

/**
 * Draw a vertical dashed line directly into 320x240 8bpp VRAM buffer.
 * dash_mask is an 8-bit pattern tested against (y & 7).
 */
void asm_vline_dashed(uint8_t *vbuf, int x, int y1, int y2, uint8_t color, uint8_t dash_mask);

/**
 * Draw a 2x2 ordered checkerboard stipple vertical span for translucent inequality shading.
 * Assumes 0 <= x < 320 and 0 <= y1 <= y2 < 240.
 */
void asm_stipple_vspan(uint8_t *vbuf, int x, int y1, int y2, uint8_t color);

/**
 * Draw a clipped 2px-wide vertical curve segment from y1 to y2 at column x (and x+1).
 */
void asm_thick_vseg(uint8_t *vbuf, int x, int y1, int y2, uint8_t color,
                    int clip_x1, int clip_x2, int clip_y1, int clip_y2);

#ifdef __cplusplus
}
#endif

#endif /* FAST_PLOT_H */
