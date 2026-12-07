#include "ui_expr.h"
#include "font.h"
#include "pretty_print.h"
#include "../math/eval.h"
#include "../gfx/gfx.h"
#include <graphx.h>
#include <math.h>
#include <string.h>

static bool has_bottom_strip(const Expr *e) {
    if (e->type == EXPR_EVAL && e->eval_valid) return true;
    if (e->type == EXPR_ERROR && e->len > 0) return true;
    if (e->undefined_var) return true;
    return false;
}

int ui_expr_row_height(const Expr *e) {
    if (e->is_table) {
        int rows = e->table_count;
        if (rows < 1) rows = 1;
        if (rows > 5) rows = 5;
        return 17 + rows * 12;
    }
    if (e->type == EXPR_SLIDER) {
        return 35;
    }
    int frac_pad = (strchr(e->text, '/') != NULL) ? 4 : 0;
    if (has_bottom_strip(e)) {
        return 32 + frac_pad;
    }
    return 24 + frac_pad;
}

void ui_expr_keep_visible(void) {
    /* Horizontal scroll for active expression cursor */
    if (g_app.active_expr < g_app.expr_count) {
        Expr *ae = &g_app.exprs[g_app.active_expr];
        int cpx = pretty_measure_cursor(ae->text, ae->len, ae->cursor);
        const int field_w = 91;
        if (cpx - ae->scroll_x > field_w - 6) {
            ae->scroll_x = cpx - (field_w - 6);
        }
        if (cpx - ae->scroll_x < 4) {
            ae->scroll_x = cpx - 4;
        }
        if (ae->scroll_x < 0) ae->scroll_x = 0;
    }

    /* Vertical scroll for expression list */
    int top = 0;
    for (int i = 0; i < g_app.active_expr && i < g_app.expr_count; i++) {
        top += ui_expr_row_height(&g_app.exprs[i]);
    }
    int rh = ui_expr_row_height(&g_app.exprs[g_app.active_expr]);
    if (top < g_app.list_scroll_y) {
        g_app.list_scroll_y = top;
    }
    if (top + rh > g_app.list_scroll_y + LIST_H) {
        g_app.list_scroll_y = top + rh - LIST_H;
    }
    if (g_app.list_scroll_y < 0) g_app.list_scroll_y = 0;
}

__attribute__((noinline))
static void draw_gutter(int y, int row_h, int idx, const Expr *e, bool active) {
    gfx_SetColor(active ? COL_FOCUS_BLUE : COL_TOOLBAR_MID);
    gfx_FillRectangle(0, y, GUTTER_W, row_h - 1);
    gfx_SetColor(COL_BORDER);
    gfx_VertLine(GUTTER_W, y, row_h - 1);

    char nbuf[4];
    fmt_int(idx + 1, nbuf, sizeof(nbuf));
    font6_draw_str(nbuf, 2, y + 2, active ? COL_PURE_WHITE : COL_MUTED);

    if (e->type == EXPR_ERROR && e->len > 0) {
        gfx_RLETSprite(ic_warn, 3, y + 10);
        return;
    }

    if (e->is_table || e->type == EXPR_EXPLICIT_Y || e->type == EXPR_INEQ_Y ||
        e->type == EXPR_VERTICAL_X || e->type == EXPR_INEQ_X || e->type == EXPR_POINT) {
        uint8_t c = curve_color_at(e->color_idx);
        if (e->visible) {
            gfx_SetColor(c);
            gfx_FillCircle(9, y + 15, 5);
            gfx_RLETSprite(e->is_table ? ic_table : ic_curve, 5, y + 11);
        } else {
            gfx_SetColor(c);
            gfx_Circle(9, y + 15, 5);
        }
    } else if (e->type == EXPR_SLIDER) {
        /* Play/Pause icon in gutter */
        font_draw_glyph(e->slider_playing ? GLYPH_PAUSE : GLYPH_PLAY, 5, y + 12,
                        active ? COL_PURE_WHITE : COL_MUTED, false);
    }
}

__attribute__((noinline))
static void draw_table_row(int y, int row_h, int idx, const Expr *e, bool active) {
    draw_gutter(y, row_h, idx, e, active);

    const int x0 = GUTTER_W + 1;
    const int w = (SIDEBAR_W - 1) - x0;
    const int mid_x = x0 + (w - 10) / 2;

    /* Table header: x1 | y1 */
    gfx_SetColor(COL_TOOLBAR_LT);
    gfx_FillRectangle(x0, y, w, 12);
    gfx_SetColor(COL_BORDER);
    gfx_HorizLine(x0, y + 12, w);
    gfx_VertLine(mid_x, y, row_h - 1);

    font6_draw_str("x1", x0 + 16, y + 3, COL_TEXT);
    font6_draw_str((e->table_src_expr >= 0) ? "f(x)" : "y1", mid_x + 14, y + 3, COL_TEXT);

    if (!g_app.edit_mode) {
        font6_draw_str("x", 116, y + 3, COL_MUTED);
    }

    int vis_rows = e->table_count;
    if (vis_rows > 5) vis_rows = 5;
    int start_r = 0;
    if (e->table_row >= 5) start_r = e->table_row - 4;

    for (int r = 0; r < vis_rows; r++) {
        int rr = start_r + r;
        int ry = y + 13 + r * 12;
        if (ry + 11 >= LIST_Y1) break;
        gfx_SetColor(COL_BORDER);
        gfx_HorizLine(x0, ry + 11, w);

        bool sel_x = active && (g_app.focus == FOCUS_TABLE) && (e->table_row == rr) && (e->table_col == 0);
        bool sel_y = active && (g_app.focus == FOCUS_TABLE) && (e->table_row == rr) && (e->table_col == 1);

        if (sel_x) {
            gfx_SetColor(COL_SOFT_BLUE);
            gfx_FillRectangle(x0 + 1, ry + 1, mid_x - x0 - 2, 10);
        }
        if (sel_y) {
            gfx_SetColor(COL_SOFT_BLUE);
            gfx_FillRectangle(mid_x + 1, ry + 1, (SIDEBAR_W - 1) - mid_x - 2, 10);
        }

        int xe = font6_draw_str(e->tx_str[rr], x0 + 3, ry + 3, COL_TEXT);
        int ye = font6_draw_str(e->ty_str[rr], mid_x + 3, ry + 3, COL_TEXT);
        if (sel_x || sel_y) {
            gfx_SetColor(COL_FOCUS_BLUE);
            gfx_VertLine(sel_x ? (xe + 1) : (ye + 1), ry + 2, 8);
        }
    }
}

void ui_expr_draw_list(void) {
    gfx_SetClipRegion(0, LIST_Y0, SIDEBAR_W - 1, LIST_Y1);

    int y = LIST_Y0 - g_app.list_scroll_y;
    for (int i = 0; i < g_app.expr_count; i++) {
        const Expr *e = &g_app.exprs[i];
        int row_h = ui_expr_row_height(e);

        if (y + row_h <= LIST_Y0) {
            y += row_h;
            continue;
        }
        if (y >= LIST_Y1) break;

        bool is_cur_row = (i == g_app.active_expr) &&
                          (g_app.focus == FOCUS_LIST || g_app.focus == FOCUS_SLIDER || g_app.focus == FOCUS_TABLE);

        /* Row bottom divider */
        gfx_SetColor(COL_BORDER);
        gfx_HorizLine(0, y + row_h - 1, SIDEBAR_W - 1);

        if (e->is_table) {
            draw_table_row(y, row_h, i, e, is_cur_row);
        } else {
            draw_gutter(y, row_h, i, e, is_cur_row);

            /* Math expression text */
            int text_w = g_app.edit_mode ? 61 : 91;
            int text_x = GUTTER_W + 3 - e->scroll_x;
            bool show_cur = is_cur_row && (g_app.focus == FOCUS_LIST) && !g_app.edit_mode;
            pretty_draw_expr(e->text, e->len, e->cursor, show_cur,
                             text_x, y + 6,
                             GUTTER_W + 1, LIST_Y0, text_w, LIST_H,
                             COL_TEXT, NULL);
            /* Restore list clip */
            gfx_SetClipRegion(0, LIST_Y0, SIDEBAR_W - 1, LIST_Y1);

            /* Right-side action icons */
            if (g_app.edit_mode) {
                /* Edit mode: C(olor), D(up), T(able), X(Del) */
                static const char *const tags[4] = { "C", "D", "T", "X" };
                static const uint8_t tcols[4] = { COL_CURVE_BLUE, COL_FOCUS_BLUE, COL_CURVE_GREEN, COL_CURVE_RED };
                for (int b = 0; b < 4; b++) {
                    int bx = 81 + b * 10;
                    bool sel = is_cur_row && (g_app.edit_row_sel == b);
                    gfx_SetColor(sel ? tcols[b] : COL_TOOLBAR_MID);
                    gfx_FillRectangle(bx, y + 4, 9, 10);
                    font6_draw_str(tags[b], bx + 3, y + 6, sel ? COL_PURE_WHITE : tcols[b]);
                }
            } else {
                font6_draw_str("x", 115, y + 6, COL_MUTED);
            }

            int strip_y = y + ((strchr(e->text, '/') != NULL) ? 23 : 19);

            /* Inline evaluation / rational fraction / slider / add-slider / error strip */
            if (e->type == EXPR_EVAL && e->eval_valid) {
                char rbuf[24];
                if (e->show_fraction && e->frac_valid) {
                    char fb[20];
                    fmt_frac(e->frac_num, e->frac_den, fb, sizeof(fb));
                    fmt_str2("= ", fb, rbuf, sizeof(rbuf));
                } else {
                    char nbuf[18];
                    eval_format_num(e->eval_val, nbuf, sizeof(nbuf), 5);
                    fmt_str2("= ", nbuf, rbuf, sizeof(rbuf));
                }
                int rw = font6_str_width(rbuf);
                int rx = SIDEBAR_W - rw - 5;
                if (e->frac_valid) {
                    /* Subtle clickable/toggleable badge */
                    gfx_SetColor(e->show_fraction ? COL_SOFT_BLUE : COL_TOOLBAR_LT);
                    gfx_FillRectangle(rx - 3, strip_y, rw + 5, 9);
                    gfx_SetColor(e->show_fraction ? COL_FOCUS_BLUE : COL_BORDER);
                    gfx_Rectangle(rx - 3, strip_y, rw + 5, 9);
                }
                font6_draw_str(rbuf, rx, strip_y + 2, e->show_fraction ? COL_FOCUS_BLUE : COL_TEXT);
            } else if (e->type == EXPR_SLIDER) {
                /* Slider track */
                const int tx0 = GUTTER_W + 6;
                const int tx1 = SIDEBAR_W - 8;
                const int ty = y + 25;
                gfx_SetColor(COL_BORDER);
                gfx_HorizLine(tx0, ty, tx1 - tx0);
                gfx_HorizLine(tx0, ty + 1, tx1 - tx0);

                float frac = 0.5f;
                if (e->slider_max > e->slider_min) {
                    frac = (e->slider_val - e->slider_min) / (e->slider_max - e->slider_min);
                }
                if (frac < 0.0f) frac = 0.0f;
                if (frac > 1.0f) frac = 1.0f;
                int kx = tx0 + (int)(frac * (float)(tx1 - tx0));
                gfx_SetColor(COL_FOCUS_BLUE);
                gfx_HorizLine(tx0, ty, kx - tx0);
                gfx_HorizLine(tx0, ty + 1, kx - tx0);
                gfx_FillCircle(kx, ty, (is_cur_row && g_app.focus == FOCUS_SLIDER) ? 4 : 3);
                if (is_cur_row && g_app.focus == FOCUS_SLIDER) {
                    gfx_SetColor(COL_PURE_WHITE);
                    gfx_SetPixel(kx, ty);
                }
            } else if (e->undefined_var && e->undef_name) {
                char pbuf[20];
                char chs[2] = { e->undef_name, '\0' };
                fmt_str2("add slider: ", chs, pbuf, sizeof(pbuf));
                int pw = font6_str_width(pbuf);
                gfx_SetColor(COL_SOFT_BLUE);
                gfx_FillRectangle(GUTTER_W + 4, strip_y, pw + 6, 9);
                gfx_SetColor(COL_FOCUS_BLUE);
                gfx_Rectangle(GUTTER_W + 4, strip_y, pw + 6, 9);
                font6_draw_str(pbuf, GUTTER_W + 7, strip_y + 2, COL_FOCUS_BLUE);
            } else if (e->type == EXPR_ERROR && e->len > 0) {
                font6_draw_str(e->error_msg, GUTTER_W + 4, strip_y + 2, COL_ERROR_RED);
            }
        }

        if (is_cur_row) {
            gfx_SetColor(COL_FOCUS_BLUE);
            gfx_Rectangle(0, y, SIDEBAR_W - 1, row_h);
        }

        y += row_h;
    }

    gfx_SetClipRegion(0, 0, SCREEN_W, SCREEN_H);
}
