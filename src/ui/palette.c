#include "palette.h"
#include "../app.h"
#include <graphx.h>
#include <stdint.h>

static const uint16_t pal_normal[29] = {
    [COL_TRANSPARENT]  = gfx_RGBTo1555(255, 0,   128),
    [COL_BG]           = gfx_RGBTo1555(255, 255, 255),
    [COL_TEXT]         = gfx_RGBTo1555(0,   0,   0),
    [COL_OHIO_GREEN]   = gfx_RGBTo1555(18,  122, 61),
    [COL_HEADER_DIV]   = gfx_RGBTo1555(137, 189, 158),
    [COL_FOCUS_BLUE]   = gfx_RGBTo1555(47,  114, 220),
    [COL_TOOLBAR_LT]   = gfx_RGBTo1555(247, 247, 247),
    [COL_TOOLBAR_MID]  = gfx_RGBTo1555(237, 237, 237),
    [COL_BORDER]       = gfx_RGBTo1555(204, 204, 204),
    [COL_MUTED]        = gfx_RGBTo1555(102, 102, 102),
    [COL_MINOR_GRID]   = gfx_RGBTo1555(232, 232, 232),
    [COL_MAJOR_GRID]   = gfx_RGBTo1555(189, 189, 189),
    [COL_POI_GRAY]     = gfx_RGBTo1555(136, 136, 136),
    [COL_SHADOW]       = gfx_RGBTo1555(220, 220, 220),
    [COL_CURVE_RED]    = gfx_RGBTo1555(199, 68,  64),
    [COL_CURVE_BLUE]   = gfx_RGBTo1555(45,  112, 179),
    [COL_CURVE_GREEN]  = gfx_RGBTo1555(52,  133, 67),
    [COL_CURVE_ORANGE] = gfx_RGBTo1555(250, 126, 25),
    [COL_CURVE_PURPLE] = gfx_RGBTo1555(96,  66,  166),
    [COL_TINT_RED]     = gfx_RGBTo1555(238, 184, 182),
    [COL_TINT_BLUE]    = gfx_RGBTo1555(179, 205, 230),
    [COL_TINT_GREEN]   = gfx_RGBTo1555(181, 215, 188),
    [COL_TINT_ORANGE]  = gfx_RGBTo1555(253, 209, 171),
    [COL_TINT_PURPLE]  = gfx_RGBTo1555(200, 188, 227),
    [COL_TINT_GRAY]    = gfx_RGBTo1555(200, 200, 200),
    [COL_SOFT_BLUE]    = gfx_RGBTo1555(220, 232, 250),
    [COL_ERROR_RED]    = gfx_RGBTo1555(217, 48,  37),
    [COL_OHIO_DARK]    = gfx_RGBTo1555(14,  97,  48),
    [COL_PURE_WHITE]   = gfx_RGBTo1555(255, 255, 255),
};

static const uint16_t pal_reverse[29] = {
    [COL_TRANSPARENT]  = gfx_RGBTo1555(255, 0,   128),
    [COL_BG]           = gfx_RGBTo1555(17,  17,  17),
    [COL_TEXT]         = gfx_RGBTo1555(255, 255, 255),
    [COL_OHIO_GREEN]   = gfx_RGBTo1555(18,  122, 61),
    [COL_HEADER_DIV]   = gfx_RGBTo1555(137, 189, 158),
    [COL_FOCUS_BLUE]   = gfx_RGBTo1555(68,  138, 255),
    [COL_TOOLBAR_LT]   = gfx_RGBTo1555(30,  30,  30),
    [COL_TOOLBAR_MID]  = gfx_RGBTo1555(43,  43,  43),
    [COL_BORDER]       = gfx_RGBTo1555(74,  74,  74),
    [COL_MUTED]        = gfx_RGBTo1555(176, 176, 176),
    [COL_MINOR_GRID]   = gfx_RGBTo1555(40,  40,  40),
    [COL_MAJOR_GRID]   = gfx_RGBTo1555(90,  90,  90),
    [COL_POI_GRAY]     = gfx_RGBTo1555(170, 170, 170),
    [COL_SHADOW]       = gfx_RGBTo1555(8,   8,   8),
    [COL_CURVE_RED]    = gfx_RGBTo1555(255, 107, 102),
    [COL_CURVE_BLUE]   = gfx_RGBTo1555(92,  164, 240),
    [COL_CURVE_GREEN]  = gfx_RGBTo1555(88,  199, 108),
    [COL_CURVE_ORANGE] = gfx_RGBTo1555(255, 160, 77),
    [COL_CURVE_PURPLE] = gfx_RGBTo1555(163, 132, 235),
    [COL_TINT_RED]     = gfx_RGBTo1555(110, 42,  40),
    [COL_TINT_BLUE]    = gfx_RGBTo1555(36,  72,  108),
    [COL_TINT_GREEN]   = gfx_RGBTo1555(36,  86,  48),
    [COL_TINT_ORANGE]  = gfx_RGBTo1555(116, 68,  28),
    [COL_TINT_PURPLE]  = gfx_RGBTo1555(68,  52,  104),
    [COL_TINT_GRAY]    = gfx_RGBTo1555(85,  85,  85),
    [COL_SOFT_BLUE]    = gfx_RGBTo1555(34,  58,  96),
    [COL_ERROR_RED]    = gfx_RGBTo1555(255, 92,  82),
    [COL_OHIO_DARK]    = gfx_RGBTo1555(14,  97,  48),
    [COL_PURE_WHITE]   = gfx_RGBTo1555(255, 255, 255),
};

void palette_apply(bool reverse_contrast) {
    gfx_SetPalette(reverse_contrast ? pal_reverse : pal_normal, sizeof(pal_normal), 0);
}
