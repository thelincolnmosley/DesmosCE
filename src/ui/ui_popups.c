#include "ui_popups.h"
#include "ui_chrome.h"
#include "font.h"
#include "palette.h"
#include "../app.h"
#include "../math/eval.h"
#include "../math/poi.h"
#include <graphx.h>
#include <math.h>
#include <string.h>

__attribute__((noinline))
static void draw_box_shadow(int x, int y, int w, int h) {
    gfx_SetColor(COL_SHADOW);
    gfx_FillRectangle_NoClip(x + 2, y + 2, w, h);
    ui_fill_box(x, y, w, h, COL_BG, COL_BORDER);
}

__attribute__((noinline))
static void ui_btn_cell(int x, int y, int w, int h, const char *label, bool sel) {
    ui_fill_box(x, y, w, h, sel ? COL_SOFT_BLUE : COL_TOOLBAR_MID,
                sel ? COL_FOCUS_BLUE : COL_BORDER);
    int lw = font6_str_width(label);
    font6_draw_str(label, x + (w - lw) / 2, y + (h - 6) / 2,
                   sel ? COL_FOCUS_BLUE : COL_TEXT);
}

__attribute__((noinline))
static void draw_help_card(void) {
    const int w = 286, h = 180;
    const int x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2 + 4;
    draw_box_shadow(x, y, w, h);

    gfx_SetColor(COL_OHIO_GREEN);
    gfx_FillRectangle_NoClip(x + 1, y + 1, w - 2, 16);
    font_draw_str("DesmosCE Quick Controls (Ohio Version)", x + 8, y + 5, COL_PURE_WHITE, false);

    static const char *const keys[] = {
        "[y=]",        "[window]",    "[zoom]",      "[trace]",
        "[graph]",     "[sto->]",     "[math]",      "[vars]",
        "[2nd]+[del]", "[2nd]+[ent]", "[mode]",      "[2nd]+[mode]"
    };
    static const char *const desc[] = {
        "Focus Expression List (2nd: Color/Hide)",
        "Graph Settings Wrench (Deg/Rad, Grid)",
        "Zoom In / Out / Default Home",
        "Trace Curve & Snap Points of Interest",
        "Pan Graph (press again to hide list)",
        "Type = & cycle < > <= >= (2nd: a/b)",
        "Ohio Functions Drawer (trig, log, etc.)",
        "Symbol & Alphabetical ABC Picker",
        "Undo last edit",
        "Redo edit",
        "Toggle this Quick-Controls card",
        "Quit DesmosCE cleanly"
    };

    int ry = y + 23;
    for (int i = 0; i < 12; i++) {
        ui_fill_box(x + 8, ry - 1, 68, 9, COL_TOOLBAR_MID, COL_BORDER);
        font6_draw_str(keys[i], x + 11, ry + 1, COL_FOCUS_BLUE);
        font6_draw_str(desc[i], x + 81, ry + 1, COL_TEXT);
        ry += 11;
    }

    gfx_SetColor(COL_BORDER);
    gfx_HorizLine_NoClip(x + 8, y + h - 18, w - 16);
    const char *foot = "Press [mode] or [clear] to return to Desmos";
    font6_draw_str(foot, x + (w - font6_str_width(foot)) / 2, y + h - 12, COL_MUTED);
}

__attribute__((noinline))
static void draw_add_popup(void) {
    const int x = 4, y = LIST_Y0, w = 96, h = 42;
    draw_box_shadow(x, y, w, h);
    static const char *const labels[2] = { "f(x)  Expression", "#     Table" };
    for (int i = 0; i < 2; i++) {
        int iy = y + 3 + i * 18;
        if (g_app.popup_sel == i) {
            gfx_SetColor(COL_SOFT_BLUE);
            gfx_FillRectangle_NoClip(x + 2, iy, w - 4, 16);
        }
        font_draw_str(labels[i], x + 7, iy + 4, (g_app.popup_sel == i) ? COL_FOCUS_BLUE : COL_TEXT, false);
    }
}

__attribute__((noinline))
static void draw_color_popup(void) {
    if (g_app.active_expr >= g_app.expr_count) return;
    const Expr *e = &g_app.exprs[g_app.active_expr];
    const int x = 22, y = 52, w = 96, h = 58;
    draw_box_shadow(x, y, w, h);

    font6_draw_str("Curve Color & Show", x + 6, y + 5, COL_MUTED);
    for (int c = 0; c < 6; c++) {
        int cx = x + 13 + c * 14, cy = y + 21;
        gfx_SetColor(curve_color_at((uint8_t)c));
        gfx_FillCircle(cx, cy, 5);
        if (e->color_idx == c) {
            gfx_SetColor(COL_PURE_WHITE);
            gfx_Circle(cx, cy, 3);
        }
        if (g_app.popup_sel == c) {
            gfx_SetColor(COL_FOCUS_BLUE);
            gfx_Rectangle_NoClip(cx - 6, cy - 6, 13, 13);
        }
    }

    int vy = y + 35;
    if (g_app.popup_sel == 6) {
        gfx_SetColor(COL_SOFT_BLUE);
        gfx_FillRectangle_NoClip(x + 4, vy, w - 8, 16);
    }
    font6_draw_str(e->visible ? "Hide Graph (Enter)" : "Show Graph (Enter)",
                   x + 10, vy + 5, (g_app.popup_sel == 6) ? COL_FOCUS_BLUE : COL_TEXT);
}

static float *wrench_field_ptr(uint8_t sel) {
    switch (sel) {
    case 5:  return &g_app.cfg.x_min;
    case 6:  return &g_app.cfg.x_max;
    case 7:  return &g_app.cfg.x_step;
    case 8:  return &g_app.cfg.y_min;
    case 9:  return &g_app.cfg.y_max;
    case 10: return &g_app.cfg.y_step;
    default: return NULL;
    }
}

__attribute__((noinline))
static void draw_wrench_popup(void) {
    const int x = 148, y = 21, w = 152, h = 194;
    draw_box_shadow(x, y, w, h);

    font_draw_str("Graph Settings", x + 8, y + 5, COL_TEXT, false);
    gfx_SetColor(COL_BORDER);
    gfx_HorizLine_NoClip(x + 4, y + 16, w - 8);

    static const char *const chk_names[5] = {
        "Grid", "Minor Gridlines", "Axis Numbers", "Arrows", "Reverse Contrast"
    };
    const bool chk_vals[5] = {
        g_app.cfg.show_grid, g_app.cfg.show_minor, g_app.cfg.show_axis_nums,
        g_app.cfg.show_arrows, g_app.cfg.reverse_contrast
    };

    int ry = y + 20;
    for (int i = 0; i < 5; i++) {
        bool sel = (g_app.popup_sel == i);
        if (sel) {
            gfx_SetColor(COL_SOFT_BLUE);
            gfx_FillRectangle_NoClip(x + 4, ry - 1, w - 8, 12);
        }
        ui_fill_box(x + 8, ry + 1, 8, 8, chk_vals[i] ? COL_FOCUS_BLUE : COL_BG,
                    chk_vals[i] ? COL_FOCUS_BLUE : COL_BORDER);
        if (chk_vals[i]) {
            gfx_SetColor(COL_PURE_WHITE);
            gfx_Line(x + 10, ry + 5, x + 11, ry + 6);
            gfx_Line(x + 11, ry + 6, x + 14, ry + 3);
        }
        font6_draw_str(chk_names[i], x + 21, ry + 2, sel ? COL_FOCUS_BLUE : COL_TEXT);
        ry += 13;
    }

    gfx_SetColor(COL_BORDER);
    gfx_HorizLine_NoClip(x + 4, ry + 1, w - 8);
    ry += 5;

    static const char *const num_names[6] = {
        "X-Min", "X-Max", "X-Step", "Y-Min", "Y-Max", "Y-Step"
    };
    for (int i = 0; i < 6; i++) {
        uint8_t idx = (uint8_t)(5 + i);
        bool sel = (g_app.popup_sel == idx);
        if (sel) {
            gfx_SetColor(COL_SOFT_BLUE);
            gfx_FillRectangle_NoClip(x + 4, ry - 1, w - 8, 13);
        }
        font6_draw_str(num_names[i], x + 8, ry + 2, sel ? COL_FOCUS_BLUE : COL_TEXT);

        const int bx = x + 58, bw = 84;
        ui_fill_box(bx, ry, bw, 11, COL_BG, (sel && g_app.wrench_editing) ? COL_FOCUS_BLUE : COL_BORDER);

        char nbuf[16];
        if (sel && g_app.wrench_editing) {
            fmt_str2(g_app.wrench_buf, "_", nbuf, sizeof(nbuf));
        } else {
            float v = *wrench_field_ptr(idx);
            if ((i == 2 || i == 5) && v <= 0.0f) fmt_str2("auto", "", nbuf, sizeof(nbuf));
            else eval_format_num(v, nbuf, sizeof(nbuf), 3);
        }
        font6_draw_str(nbuf, bx + 4, ry + 3, COL_TEXT);
        ry += 14;
    }

    ry += 3;
    if (g_app.popup_sel == 11) {
        gfx_SetColor(COL_SOFT_BLUE);
        gfx_FillRectangle_NoClip(x + 4, ry - 2, w - 8, 17);
    }
    const int sw = 68, sx = x + 8;
    bool deg = g_app.cfg.angle_degrees;
    ui_fill_box(sx, ry, sw, 13, !deg ? COL_FOCUS_BLUE : COL_TOOLBAR_MID, COL_BORDER);
    ui_fill_box(sx + sw, ry, sw, 13, deg ? COL_FOCUS_BLUE : COL_TOOLBAR_MID, COL_BORDER);
    font6_draw_str("Radians", sx + 16, ry + 4, !deg ? COL_PURE_WHITE : COL_TEXT);
    font6_draw_str("Degrees", sx + sw + 16, ry + 4, deg ? COL_PURE_WHITE : COL_TEXT);
}

__attribute__((noinline))
static void draw_zoom_popup(void) {
    const int x = 186, y = 41, w = 112, h = 68;
    draw_box_shadow(x, y, w, h);
    static const char *const items[4] = {
        "Zoom In (+)", "Zoom Out (-)", "Default Home", "Square 1:1"
    };
    for (int i = 0; i < 4; i++) {
        int iy = y + 4 + i * 15;
        if (g_app.popup_sel == i) {
            gfx_SetColor(COL_SOFT_BLUE);
            gfx_FillRectangle_NoClip(x + 3, iy, w - 6, 14);
        }
        font6_draw_str(items[i], x + 8, iy + 4, (g_app.popup_sel == i) ? COL_FOCUS_BLUE : COL_TEXT);
    }
}

typedef struct { const char *label; const char *ins; } FuncItem;
static const char *const k_func_tabs[4] = { "Trig", "Hyperb", "Log/Rt", "NumTh" };
static const uint8_t k_func_counts[4] = { 6, 3, 6, 9 };
static const FuncItem k_func_items[4][9] = {
    { {"sin","sin("}, {"cos","cos("}, {"tan","tan("}, {"asin","asin("}, {"acos","acos("}, {"atan","atan("} },
    { {"sinh","sinh("}, {"cosh","cosh("}, {"tanh","tanh("} },
    { {"exp","exp("}, {"ln","ln("}, {"log","log("}, {"sqrt","sqrt("}, {"nthRoot","nthRoot("}, {"abs","abs("} },
    { {"lcm","lcm("}, {"gcd","gcd("}, {"mod","mod("}, {"ceil","ceil("}, {"floor","floor("}, {"round","round("}, {"sign","sign("}, {"nPr","nPr("}, {"nCr","nCr("} }
};

__attribute__((noinline))
static void draw_funcs_popup(void) {
    const int x = 12, y = 78, w = 216, h = 122;
    draw_box_shadow(x, y, w, h);
    ui_fill_box(x + 1, y + 1, w - 2, 17, COL_TOOLBAR_LT, COL_BORDER);

    for (int t = 0; t < 4; t++) {
        int tx = x + 4 + t * 52;
        bool active = (g_app.popup_tab == t);
        if (active) {
            gfx_SetColor(COL_FOCUS_BLUE);
            gfx_FillRectangle_NoClip(tx, y + 3, 50, 13);
        }
        font6_draw_str(k_func_tabs[t], tx + 6, y + 7, active ? COL_PURE_WHITE : COL_TEXT);
    }

    uint8_t cnt = k_func_counts[g_app.popup_tab];
    for (uint8_t i = 0; i < cnt; i++) {
        ui_btn_cell(x + 8 + (i % 3) * 68, y + 25 + (i / 3) * 24, 62, 19,
                    k_func_items[g_app.popup_tab][i].label, g_app.popup_sel == i);
    }
    font6_draw_str("D-pad pick  [enter] insert  [math] tab", x + 10, y + h - 12, COL_MUTED);
}

static const FuncItem k_sym_items[15] = {
    {"y","y"}, {"=","="}, {"<","<"}, {">",">"}, {"<=","<="},
    {">=",">="}, {"|a|","|"}, {"a^b","^"}, {"sqrt","sqrt("}, {"pi","pi"},
    {"(","("}, {")",")"}, {",",","}, {"Table","@TBL"}, {"Funcs","@FNS"}
};
static const char k_abc_chars[27] = "abcdefghijklmnopqrstuvwxyz";

__attribute__((noinline))
static void draw_keypad_popup(void) {
    const int x = 4, y = 104, w = 228, h = 112;
    draw_box_shadow(x, y, w, h);
    ui_fill_box(x + 1, y + 1, w - 2, 16, COL_TOOLBAR_LT, COL_BORDER);

    static const char *const tabs[2] = { "Symbols", "A B C (Ohio)" };
    for (int t = 0; t < 2; t++) {
        int tx = x + 6 + t * 76;
        bool act = (g_app.popup_tab == t);
        if (act) {
            gfx_SetColor(COL_FOCUS_BLUE);
            gfx_FillRectangle_NoClip(tx, y + 3, 70, 12);
        }
        font6_draw_str(tabs[t], tx + 6, y + 6, act ? COL_PURE_WHITE : COL_TEXT);
    }

    if (g_app.popup_tab == 0) {
        for (int i = 0; i < 15; i++) {
            ui_btn_cell(x + 7 + (i % 5) * 43, y + 23 + (i / 5) * 24, 39, 19,
                        k_sym_items[i].label, g_app.popup_sel == i);
        }
    } else {
        char s[3] = { 0, 0, 0 };
        for (int i = 0; i < 27; i++) {
            if (i < 26) { s[0] = k_abc_chars[i]; s[1] = '\0'; }
            else { s[0] = 'p'; s[1] = 'i'; }
            ui_btn_cell(x + 6 + (i % 9) * 24, y + 23 + (i / 9) * 24, 21, 19,
                        s, g_app.popup_sel == i);
        }
    }
    font6_draw_str("[vars] switch tab   [enter] insert", x + 10, y + h - 11, COL_MUTED);
}

void ui_popups_draw(void) {
    switch (g_app.focus) {
    case FOCUS_POPUP_HELP:   draw_help_card(); break;
    case FOCUS_POPUP_ADD:    draw_add_popup(); break;
    case FOCUS_POPUP_COLOR:  draw_color_popup(); break;
    case FOCUS_POPUP_WRENCH: draw_wrench_popup(); break;
    case FOCUS_POPUP_ZOOM:   draw_zoom_popup(); break;
    case FOCUS_POPUP_FUNCS:  draw_funcs_popup(); break;
    case FOCUS_POPUP_KEYPAD: draw_keypad_popup(); break;
    default: break;
    }
}

__attribute__((noinline))
static void wrench_handle_event(InputEvent ev) {
    if (g_app.wrench_editing) {
        if (ev.kind == ACT_CHAR && ((ev.ch >= '0' && ev.ch <= '9') || ev.ch == '.' || ev.ch == '-')) {
            size_t l = strlen(g_app.wrench_buf);
            if (l + 1 < sizeof(g_app.wrench_buf)) {
                g_app.wrench_buf[l] = ev.ch;
                g_app.wrench_buf[l + 1] = '\0';
            }
        } else if (ev.kind == ACT_KEY_DEL) {
            size_t l = strlen(g_app.wrench_buf);
            if (l > 0) g_app.wrench_buf[l - 1] = '\0';
        } else if (ev.kind == ACT_KEY_CLEAR) {
            g_app.wrench_editing = false;
        } else if (ev.kind == ACT_KEY_ENTER) {
            float *fp = wrench_field_ptr(g_app.popup_sel);
            if (fp) {
                if (g_app.wrench_buf[0] == '\0' && (g_app.popup_sel == 7 || g_app.popup_sel == 10)) {
                    *fp = 0.0f;
                } else {
                    const char *ep = NULL;
                    float nv = eval_parse_float(g_app.wrench_buf, &ep);
                    if (ep != g_app.wrench_buf && isfinite(nv)) {
                        *fp = nv;
                        if (g_app.cfg.x_max <= g_app.cfg.x_min) g_app.cfg.x_max = g_app.cfg.x_min + 1.0f;
                        if (g_app.cfg.y_max <= g_app.cfg.y_min) g_app.cfg.y_max = g_app.cfg.y_min + 1.0f;
                        if (g_app.cfg.x_step < 0.0f) g_app.cfg.x_step = 0.0f;
                        if (g_app.cfg.y_step < 0.0f) g_app.cfg.y_step = 0.0f;
                    }
                }
                g_app.dirty_graph = true;
                poi_compute_for_active();
            }
            g_app.wrench_editing = false;
        }
        return;
    }

    if (ev.kind == ACT_UP) g_app.popup_sel = (g_app.popup_sel == 0) ? 11 : g_app.popup_sel - 1;
    else if (ev.kind == ACT_DOWN) g_app.popup_sel = (g_app.popup_sel + 1) % 12;
    else if ((ev.kind == ACT_LEFT || ev.kind == ACT_RIGHT) && g_app.popup_sel == 11) {
        g_app.cfg.angle_degrees = !g_app.cfg.angle_degrees;
        app_compile_all();
    } else if (ev.kind == ACT_KEY_ENTER) {
        if (g_app.popup_sel == 0) { g_app.cfg.show_grid = !g_app.cfg.show_grid; g_app.dirty_graph = true; }
        else if (g_app.popup_sel == 1) { g_app.cfg.show_minor = !g_app.cfg.show_minor; g_app.dirty_graph = true; }
        else if (g_app.popup_sel == 2) { g_app.cfg.show_axis_nums = !g_app.cfg.show_axis_nums; g_app.dirty_graph = true; }
        else if (g_app.popup_sel == 3) { g_app.cfg.show_arrows = !g_app.cfg.show_arrows; g_app.dirty_graph = true; }
        else if (g_app.popup_sel == 4) {
            g_app.cfg.reverse_contrast = !g_app.cfg.reverse_contrast;
            palette_apply(g_app.cfg.reverse_contrast);
            g_app.dirty_graph = true;
        } else if (g_app.popup_sel == 11) {
            g_app.cfg.angle_degrees = !g_app.cfg.angle_degrees;
            app_compile_all();
        } else {
            float *fp = wrench_field_ptr(g_app.popup_sel);
            if (fp) {
                if ((g_app.popup_sel == 7 || g_app.popup_sel == 10) && *fp <= 0.0f) {
                    g_app.wrench_buf[0] = '\0';
                } else {
                    eval_format_num(*fp, g_app.wrench_buf, sizeof(g_app.wrench_buf), 3);
                }
                g_app.wrench_editing = true;
            }
        }
    } else if (ev.kind == ACT_KEY_WINDOW || ev.kind == ACT_KEY_CLEAR || ev.kind == ACT_KEY_YEQ) {
        g_app.focus = g_app.prev_focus;
    }
}

bool ui_popups_handle_event(InputEvent ev) {
    if (g_app.focus == FOCUS_POPUP_HELP) {
        if (ev.kind == ACT_KEY_MODE || ev.kind == ACT_KEY_CLEAR || ev.kind == ACT_KEY_ENTER) {
            g_app.focus = g_app.prev_focus;
        }
        return true;
    }

    if (g_app.focus == FOCUS_POPUP_ADD) {
        if (ev.kind == ACT_UP || ev.kind == ACT_DOWN) g_app.popup_sel ^= 1;
        else if (ev.kind == ACT_KEY_ENTER) {
            if (g_app.popup_sel == 0) app_add_expr();
            else app_add_table();
        } else if (ev.kind == ACT_KEY_CLEAR || ev.kind == ACT_KEY_YEQ) {
            g_app.focus = FOCUS_LIST;
        }
        return true;
    }

    if (g_app.focus == FOCUS_POPUP_COLOR) {
        Expr *e = &g_app.exprs[g_app.active_expr];
        if (ev.kind == ACT_LEFT) g_app.popup_sel = (g_app.popup_sel == 0) ? 6 : g_app.popup_sel - 1;
        else if (ev.kind == ACT_RIGHT) g_app.popup_sel = (g_app.popup_sel + 1) % 7;
        else if (ev.kind == ACT_UP && g_app.popup_sel == 6) g_app.popup_sel = e->color_idx;
        else if (ev.kind == ACT_DOWN) g_app.popup_sel = 6;
        else if (ev.kind == ACT_KEY_ENTER) {
            if (g_app.popup_sel < 6) { e->color_idx = g_app.popup_sel; e->visible = true; }
            else e->visible = !e->visible;
            g_app.dirty_graph = true;
            poi_compute_for_active();
            g_app.focus = FOCUS_LIST;
        } else if (ev.kind == ACT_KEY_CLEAR || ev.kind == ACT_KEY_YEQ || ev.kind == ACT_COLOR_MENU) {
            g_app.focus = FOCUS_LIST;
        }
        return true;
    }

    if (g_app.focus == FOCUS_POPUP_WRENCH) {
        wrench_handle_event(ev);
        return true;
    }

    if (g_app.focus == FOCUS_POPUP_ZOOM) {
        if (ev.kind == ACT_UP) g_app.popup_sel = (g_app.popup_sel == 0) ? 3 : g_app.popup_sel - 1;
        else if (ev.kind == ACT_DOWN) g_app.popup_sel = (g_app.popup_sel + 1) % 4;
        else if (ev.kind == ACT_KEY_ENTER) {
            if (g_app.popup_sel == 0) app_zoom_scale(0.65f);
            else if (g_app.popup_sel == 1) app_zoom_scale(1.5f);
            else if (g_app.popup_sel == 2) { app_reset_viewport(); poi_compute_for_active(); }
            else {
                float cy = 0.5f * (g_app.cfg.y_min + g_app.cfg.y_max);
                float hy = 0.5f * (g_app.cfg.x_max - g_app.cfg.x_min) * ((float)graph_h() / (float)graph_w());
                g_app.cfg.y_min = cy - hy;
                g_app.cfg.y_max = cy + hy;
                g_app.dirty_graph = true;
                poi_compute_for_active();
            }
            g_app.focus = g_app.prev_focus;
        } else if (ev.kind == ACT_KEY_ZOOM || ev.kind == ACT_KEY_CLEAR || ev.kind == ACT_KEY_YEQ) {
            g_app.focus = g_app.prev_focus;
        }
        return true;
    }

    if (g_app.focus == FOCUS_POPUP_FUNCS || g_app.focus == FOCUS_POPUP_KEYPAD) {
        bool is_fn = (g_app.focus == FOCUS_POPUP_FUNCS);
        uint8_t cnt = is_fn ? k_func_counts[g_app.popup_tab] : ((g_app.popup_tab == 0) ? 15 : 27);
        uint8_t cols = is_fn ? 3 : ((g_app.popup_tab == 0) ? 5 : 9);

        if ((is_fn && ev.kind == ACT_KEY_MATH) || (!is_fn && ev.kind == ACT_KEY_VARS)) {
            g_app.popup_tab = is_fn ? ((g_app.popup_tab + 1) % 4) : (g_app.popup_tab ^ 1);
            g_app.popup_sel = 0;
        } else if (ev.kind == ACT_LEFT) {
            g_app.popup_sel = (g_app.popup_sel == 0) ? (cnt - 1) : (g_app.popup_sel - 1);
        } else if (ev.kind == ACT_RIGHT) {
            g_app.popup_sel = (g_app.popup_sel + 1) % cnt;
        } else if (ev.kind == ACT_UP) {
            if (g_app.popup_sel >= cols) g_app.popup_sel -= cols;
        } else if (ev.kind == ACT_DOWN) {
            if (g_app.popup_sel + cols < cnt) g_app.popup_sel += cols;
        } else if (ev.kind == ACT_KEY_ENTER) {
            if (is_fn) {
                const char *ins = k_func_items[g_app.popup_tab][g_app.popup_sel].ins;
                g_app.sidebar_collapsed = false;
                g_app.focus = FOCUS_LIST;
                app_insert_str(ins);
            } else if (g_app.popup_tab == 0) {
                const char *ins = k_sym_items[g_app.popup_sel].ins;
                if (strcmp(ins, "@TBL") == 0) {
                    g_app.sidebar_collapsed = false;
                    app_add_table();
                } else if (strcmp(ins, "@FNS") == 0) {
                    g_app.popup_tab = 0; g_app.popup_sel = 0;
                    g_app.focus = FOCUS_POPUP_FUNCS;
                } else {
                    g_app.sidebar_collapsed = false;
                    g_app.focus = FOCUS_LIST;
                    app_insert_str(ins);
                }
            } else {
                g_app.sidebar_collapsed = false;
                g_app.focus = FOCUS_LIST;
                if (g_app.popup_sel < 26) {
                    char s[2] = { k_abc_chars[g_app.popup_sel], '\0' };
                    app_insert_str(s);
                } else {
                    app_insert_str("pi");
                }
            }
        } else if (ev.kind == ACT_KEY_CLEAR || ev.kind == ACT_KEY_YEQ) {
            g_app.focus = g_app.prev_focus;
        }
        return true;
    }

    return false;
}
