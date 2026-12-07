#include "font.h"
#include "font_data.h"
#include <graphx.h>

static int glyph_index(uint8_t code, bool italic) {
    if (italic && code >= 'a' && code <= 'z') return 112 + (code - 'a');
    if (code >= 32 && code < 128) return code - 32;
    if (code >= 0x80 && code <= 0x8F) return 96 + (code - 0x80);
    return 0;
}

__attribute__((noinline))
static void draw_glyph_bits(const uint8_t *bits, int w, int h, int x, int y, uint8_t color) {
    gfx_SetColor(color);
    for (int row = 0; row < h; row++) {
        uint8_t row_bits = bits[row];
        if (!row_bits) continue;
        int col = 0;
        while (col < w) {
            if (row_bits & (0x80 >> col)) {
                int start = col;
                while (col < w && (row_bits & (0x80 >> col))) col++;
                gfx_FillRectangle(x + start, y + row, col - start, 1);
            } else {
                col++;
            }
        }
    }
}

int font_draw_glyph(uint8_t code, int x, int y, uint8_t color, bool italic) {
    int idx = glyph_index(code, italic);
    int w = font8_widths[idx];
    draw_glyph_bits(&font8_bits[idx * 8], w, 8, x, y, color);
    return w + 1;
}

int font_str_width(const char *s, bool italic) {
    int w = 0;
    while (*s) {
        int idx = glyph_index((uint8_t)*s, italic);
        w += font8_widths[idx] + 1;
        s++;
    }
    return w > 0 ? w - 1 : 0;
}

int font_draw_str(const char *s, int x, int y, uint8_t color, bool italic) {
    while (*s) {
        x += font_draw_glyph((uint8_t)*s, x, y, color, italic);
        s++;
    }
    return x;
}

int font6_draw_char(char ch, int x, int y, uint8_t color) {
    uint8_t c = (uint8_t)ch;
    int idx = (c >= 32 && c < 128) ? (c - 32) : 0;
    int w = font6_widths[idx];
    draw_glyph_bits(&font6_bits[idx * 6], w, 6, x, y, color);
    return w + 1;
}

int font6_str_width(const char *s) {
    int w = 0;
    while (*s) {
        uint8_t c = (uint8_t)*s;
        int idx = (c >= 32 && c < 128) ? (c - 32) : 0;
        w += font6_widths[idx] + 1;
        s++;
    }
    return w > 0 ? w - 1 : 0;
}

int font6_draw_str(const char *s, int x, int y, uint8_t color) {
    while (*s) {
        x += font6_draw_char(*s, x, y, color);
        s++;
    }
    return x;
}
