#include "ui_chrome.h"
#include "ui_expr.h"
#include "font.h"
#include "../app.h"
#include "../input.h"
#include "../gfx/gfx.h"
#include <graphx.h>

__attribute__((noinline))
void ui_fill_box(int x, int y, int w, int h, uint8_t fill, uint8_t border) {
    gfx_SetColor(fill);
    gfx_FillRectangle_NoClip(x, y, w, h);
    gfx_SetColor(border);
    gfx_Rectangle_NoClip(x, y, w, h);
}

void ui_chrome_draw_header(void) {
    gfx_SetClipRegion(0, 0, SCREEN_W, HEADER_H);
    gfx_SetColor(COL_OHIO_GREEN);
    gfx_FillRectangle_NoClip(0, 0, SCREEN_W, HEADER_H - 1);
    gfx_SetColor(COL_OHIO_DARK);
    gfx_HorizLine_NoClip(0, HEADER_H - 1, SCREEN_W);

    /* Official white Desmos lowercase wordmark */
    gfx_RLETSprite_NoClip(logo_desmos, 5, 3);

    /* Vertical divider 1 */
    gfx_SetColor(COL_HEADER_DIV);
    gfx_VertLine_NoClip(63, 4, 10);
    font_draw_str("Graphing Calculator", 69, 5, COL_PURE_WHITE, false);

    /* Vertical divider 2 */
    gfx_SetColor(COL_HEADER_DIV);
    gfx_VertLine_NoClip(175, 4, 10);
    font_draw_str("Ohio Version", 181, 5, COL_PURE_WHITE, false);

    /* Subtle modifier badge on far right only when 2nd/Alpha is active */
    if (g_input.second_lock || g_input.alpha_lock) {
        const char *tag = g_input.second_lock ? "2nd" : "A";
        int bw = font_str_width(tag, false) + 6;
        int bx = SCREEN_W - bw - 4;
        gfx_SetColor(g_input.second_lock ? COL_FOCUS_BLUE : COL_CURVE_ORANGE);
        gfx_FillRectangle_NoClip(bx, 3, bw, 11);
        font_draw_str(tag, bx + 3, 5, COL_PURE_WHITE, false);
    }

    gfx_SetClipRegion(0, 0, SCREEN_W, SCREEN_H);
}

static void draw_toolbar_btn(int x, int y, int w, int h, bool selected, bool enabled,
                             const gfx_rletsprite_t *icon) {
    if (selected) {
        gfx_SetColor(COL_SOFT_BLUE);
        gfx_FillRectangle_NoClip(x, y, w, h);
        gfx_SetColor(COL_FOCUS_BLUE);
        gfx_Rectangle_NoClip(x, y, w, h);
    }
    if (icon) {
        int ix = x + (w - icon->width) / 2;
        int iy = y + (h - icon->height) / 2;
        gfx_RLETSprite_NoClip(icon, ix, iy);
        if (!enabled) {
            /* Subtle checkerboard wash over disabled toolbar icon */
            gfx_SetColor(COL_TOOLBAR_LT);
            for (int py = 0; py < icon->height; py++) {
                for (int px = (py & 1); px < icon->width; px += 2) {
                    gfx_SetPixel(ix + px, iy + py);
                }
            }
        }
    }
}

void ui_chrome_draw_sidebar(void) {
    if (g_app.sidebar_collapsed) return;

    /* Sidebar background */
    gfx_SetColor(COL_BG);
    gfx_FillRectangle_NoClip(0, HEADER_H, SIDEBAR_W - 1, SCREEN_H - HEADER_H);
    gfx_SetColor(COL_BORDER);
    gfx_VertLine_NoClip(SIDEBAR_W - 1, HEADER_H, SCREEN_H - HEADER_H);

    /* Top toolbar (y = 18..35) */
    gfx_SetColor(COL_TOOLBAR_LT);
    gfx_FillRectangle_NoClip(0, HEADER_H, SIDEBAR_W - 1, 9);
    gfx_SetColor(COL_TOOLBAR_MID);
    gfx_FillRectangle_NoClip(0, HEADER_H + 9, SIDEBAR_W - 1, 8);
    gfx_SetColor(COL_BORDER);
    gfx_HorizLine_NoClip(0, LIST_Y0 - 1, SIDEBAR_W);

    bool tb_focus = (g_app.focus == FOCUS_TOOLBAR);

    if (!g_app.edit_mode) {
        draw_toolbar_btn(3,   HEADER_H + 2, 16, 14, tb_focus && g_app.toolbar_idx == 0, true, ic_plus);
        draw_toolbar_btn(34,  HEADER_H + 2, 16, 14, tb_focus && g_app.toolbar_idx == 1, g_app.undo_count > 0, ic_undo);
        draw_toolbar_btn(52,  HEADER_H + 2, 16, 14, tb_focus && g_app.toolbar_idx == 2, g_app.redo_count > 0, ic_redo);
        draw_toolbar_btn(85,  HEADER_H + 2, 16, 14, tb_focus && g_app.toolbar_idx == 3, true, ic_gear);
        draw_toolbar_btn(104, HEADER_H + 2, 16, 14, tb_focus && g_app.toolbar_idx == 4, true, ic_hide);
    } else {
        /* Edit Mode: Red Delete All, Undo, Redo, Blue Done */
        gfx_SetColor(COL_CURVE_RED);
        gfx_FillRectangle_NoClip(3, HEADER_H + 2, 42, 13);
        if (tb_focus && g_app.toolbar_idx == 0) {
            gfx_SetColor(COL_TEXT);
            gfx_Rectangle_NoClip(2, HEADER_H + 1, 44, 15);
        }
        font6_draw_str("Delete All", 5, HEADER_H + 6, COL_PURE_WHITE);

        draw_toolbar_btn(48, HEADER_H + 2, 14, 14, tb_focus && g_app.toolbar_idx == 1, g_app.undo_count > 0, ic_undo);
        draw_toolbar_btn(64, HEADER_H + 2, 14, 14, tb_focus && g_app.toolbar_idx == 2, g_app.redo_count > 0, ic_redo);

        gfx_SetColor(COL_FOCUS_BLUE);
        gfx_FillRectangle_NoClip(88, HEADER_H + 2, 32, 13);
        if (tb_focus && g_app.toolbar_idx == 3) {
            gfx_SetColor(COL_TEXT);
            gfx_Rectangle_NoClip(87, HEADER_H + 1, 34, 15);
        }
        font6_draw_str("Done", 95, HEADER_H + 6, COL_PURE_WHITE);
    }

    /* Expression rows */
    ui_expr_draw_list();

    /* Footer (y = 219..239) */
    gfx_SetColor(COL_BG);
    gfx_FillRectangle_NoClip(0, LIST_Y1, SIDEBAR_W - 1, FOOTER_H);

    /* Bottom-left Keypad toggle button */
    ui_fill_box(3, LIST_Y1 + 3, 24, 15, COL_TOOLBAR_MID, COL_BORDER);
    gfx_RLETSprite_NoClip(ic_kbd, 6, LIST_Y1 + 6);
    /* Up caret */
    gfx_SetColor(COL_MUTED);
    gfx_SetPixel(23, LIST_Y1 + 9);
    gfx_HorizLine_NoClip(22, LIST_Y1 + 10, 3);

    /* "powered by desmos" watermark */
    gfx_RLETSprite_NoClip(powered_desmos, 37, LIST_Y1 + 3);
}

void ui_chrome_draw_graph_buttons(void) {
    /* Subtle blue border when Graph Pan or Trace mode is active */
    if (g_app.focus == FOCUS_GRAPH || g_app.focus == FOCUS_TRACE) {
        gfx_SetColor(COL_FOCUS_BLUE);
        gfx_Rectangle_NoClip(graph_x0(), graph_y0(), graph_w(), graph_h());
    }

    /* Expand >> button on top-left when sidebar is collapsed */
    if (g_app.sidebar_collapsed) {
        ui_fill_box(4, HEADER_H + 4, 15, 15, COL_TOOLBAR_MID, COL_BORDER);
        gfx_RLETSprite_NoClip(ic_show, 6, HEADER_H + 6);
    }

    /* Top-right floating buttons: Wrench, Zoom +/-, and optional Home */
    const int bx = SCREEN_W - 19;
    int by = HEADER_H + 4;

    /* Wrench */
    ui_fill_box(bx, by, 15, 15, COL_TOOLBAR_MID, COL_BORDER);
    gfx_RLETSprite_NoClip(ic_wrench, bx + 2, by + 2);

    /* Joined Zoom + / - */
    by += 19;
    ui_fill_box(bx, by, 15, 30, COL_TOOLBAR_MID, COL_BORDER);
    gfx_HorizLine_NoClip(bx, by + 15, 15);
    gfx_RLETSprite_NoClip(ic_zoom_in, bx + 2, by + 2);
    gfx_RLETSprite_NoClip(ic_zoom_out, bx + 2, by + 17);

    /* Home button (only when panned or zoomed away from default) */
    if (!app_viewport_is_default()) {
        by += 34;
        ui_fill_box(bx, by, 15, 15, COL_TOOLBAR_MID, COL_BORDER);
        gfx_RLETSprite_NoClip(ic_home, bx + 2, by + 2);
    }
}
