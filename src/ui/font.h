#ifndef FONT_H
#define FONT_H

#include <stdbool.h>
#include <stdint.h>

/* Special math glyphs mapped into 8px font table */
#define GLYPH_PI      0x80
#define GLYPH_SQRT    0x81
#define GLYPH_LE      0x82
#define GLYPH_GE      0x83
#define GLYPH_MUL     0x84
#define GLYPH_DIV     0x85
#define GLYPH_MINUS   0x86
#define GLYPH_THETA   0x87
#define GLYPH_LEFT    0x88
#define GLYPH_RIGHT   0x89
#define GLYPH_SUP2    0x8A
#define GLYPH_SUP3    0x8B
#define GLYPH_DEG     0x8C
#define GLYPH_PLAY    0x8D
#define GLYPH_PAUSE   0x8E
#define GLYPH_CHECK   0x8F

/** Draw a single 8px glyph at (x, y) clipped to current gfx_SetClipRegion. Returns advance width. */
int font_draw_glyph(uint8_t code, int x, int y, uint8_t color, bool italic);

/** Measure width of a null-terminated string in pixels. */
int font_str_width(const char *s, bool italic);

/** Draw a null-terminated string at (x, y). Returns ending x position. */
int font_draw_str(const char *s, int x, int y, uint8_t color, bool italic);

/** Draw a compact 6px superscript/micro character at (x, y). Returns advance width. */
int font6_draw_char(char ch, int x, int y, uint8_t color);

/** Measure width of a compact 6px string. */
int font6_str_width(const char *s);

/** Draw a compact 6px string at (x, y). Returns ending x. */
int font6_draw_str(const char *s, int x, int y, uint8_t color);

#endif /* FONT_H */
