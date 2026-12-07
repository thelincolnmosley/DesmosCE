#include "grapher.h"
#include "eval.h"
#include "../input.h"
#include "../asm/fast_plot.h"
#include <graphx.h>
#include <math.h>

int graph_x_to_px(float x) {
    float xr = g_app.cfg.x_max - g_app.cfg.x_min;
    if (xr <= 0.0f) return graph_x0();
    return graph_x0() + (int)roundf((x - g_app.cfg.x_min) * (float)graph_w() / xr);
}

int graph_y_to_py(float y) {
    float yr = g_app.cfg.y_max - g_app.cfg.y_min;
    if (yr <= 0.0f) return graph_y0();
    return graph_y0() + graph_h() - 1 - (int)roundf((y - g_app.cfg.y_min) * (float)graph_h() / yr);
}

float graph_px_to_x(int px) {
    float xr = g_app.cfg.x_max - g_app.cfg.x_min;
    return g_app.cfg.x_min + ((float)(px - graph_x0()) + 0.5f) * xr / (float)graph_w();
}

float graph_px_to_y(int py) {
    float yr = g_app.cfg.y_max - g_app.cfg.y_min;
    return g_app.cfg.y_min + ((float)(graph_y0() + graph_h() - 1 - py) + 0.5f) * yr / (float)graph_h();
}

static void draw_point_marker(int px, int py, uint8_t col, int gx, int gy, int gw, int gh) {
    if (px < gx - 3 || px >= gx + gw + 3 || py < gy - 3 || py >= gy + gh + 3) return;
    gfx_SetColor(COL_BG);
    gfx_FillCircle(px, py, 3);
    gfx_SetColor(col);
    gfx_FillCircle(px, py, 2);
}

static inline int16_t fast_round_i16(float f) {
    return (int16_t)(f >= 0.0f ? (f + 0.5f) : (f - 0.5f));
}

static void draw_explicit_or_ineq_y(const Expr *e, uint8_t *vbuf,
                                     int gx, int gy, int gw, int gh) {
    static float y_vals[320];
    static int16_t py_vals[320];
    static bool valid[320];

    const int step = g_app.pan_fast ? 4 : 1;
    const float xmin = g_app.cfg.x_min;
    const float xmax = g_app.cfg.x_max;
    const float ymin = g_app.cfg.y_min;
    const float ymax = g_app.cfg.y_max;
    const float dx_per_px = (xmax - xmin) / (float)gw;
    const float y_scale = (float)gh / (ymax - ymin);
    const float jump_thresh = (ymax - ymin) * 1.25f;
    const float x_step_w = dx_per_px * (float)step;
    float x = xmin + 0.5f * dx_per_px;

    for (int c = 0; c < gw; c += step) {
        if ((c & 63) == 0) input_pump();
        float y = eval_expr_at(e, x);
        if (isfinite(y)) {
            y_vals[c] = y;
            float pyf = (float)(gy + gh - 1) - (y - ymin) * y_scale;
            if (pyf < -1000.0f) pyf = -1000.0f;
            if (pyf > 1200.0f)  pyf = 1200.0f;
            py_vals[c] = fast_round_i16(pyf);
            valid[c] = true;
        } else {
            valid[c] = false;
        }
        x += x_step_w;
    }

    /* Inequality shading pass using eZ80 ASM 2x2 ordered checkerboard stipple */
    if (e->type == EXPR_INEQ_Y) {
        uint8_t tint = tint_color_at(e->color_idx);
        bool shade_below = (e->ineq == INEQ_LT || e->ineq == INEQ_LE);
        int shade_step = g_app.pan_fast ? 2 : 1;
        for (int c = 0; c < gw; c += shade_step) {
            int sc = (step == 4) ? (c & ~3) : c;
            if (!valid[sc]) continue;
            int py = py_vals[sc];
            int y1, y2;
            if (shade_below) {
                y1 = (py + 1 > gy) ? (py + 1) : gy;
                y2 = gy + gh - 1;
            } else {
                y1 = gy;
                y2 = (py - 1 < gy + gh - 1) ? (py - 1) : (gy + gh - 1);
            }
            if (y1 <= y2) {
                asm_stipple_vspan(vbuf, gx + c, y1, y2, tint);
            }
        }
    }

    /* Boundary curve pass */
    uint8_t col = curve_color_at(e->color_idx);
    bool dashed = (e->type == EXPR_INEQ_Y) && (e->ineq == INEQ_LT || e->ineq == INEQ_GT);

    int prev_c = -1;
    for (int c = 0; c < gw; c += step) {
        if (!valid[c]) {
            prev_c = -1;
            continue;
        }
        int py = py_vals[c];
        if (prev_c >= 0) {
            float dy_world = fabsf(y_vals[c] - y_vals[prev_c]);
            bool sign_flip = ((y_vals[c] > 0.0f) != (y_vals[prev_c] > 0.0f));
            if (sign_flip && dy_world > jump_thresh) {
                prev_c = c;
                continue;
            }
            int py0 = py_vals[prev_c];
            if (dashed) {
                if ((c & 7) < 4) {
                    int y_a = py0, y_b = py;
                    if (y_a > y_b) { int t = y_a; y_a = y_b; y_b = t; }
                    if (y_b - y_a > 12) {
                        asm_vline_dashed(vbuf, gx + c,
                                         (y_a < gy) ? gy : y_a,
                                         (y_b > gy + gh - 1) ? (gy + gh - 1) : y_b,
                                         col, 0xF0);
                    } else {
                        asm_thick_vseg(vbuf, gx + c, y_a, y_b + 1, col,
                                       gx, gx + gw - 1, gy, gy + gh - 1);
                    }
                }
            } else if (step > 1) {
                gfx_SetColor(col);
                gfx_Line(gx + prev_c, py0, gx + c, py);
                gfx_Line(gx + prev_c, py0 + 1, gx + c, py + 1);
            } else {
                int y_a = py0, y_b = py;
                if (y_a > y_b) { int t = y_a; y_a = y_b; y_b = t; }
                if (y_b - y_a < 1) y_b = y_a + 1;
                asm_thick_vseg(vbuf, gx + c, y_a, y_b, col,
                               gx, gx + gw - 1, gy, gy + gh - 1);
            }
        } else if (!dashed || (c & 7) < 4) {
            asm_thick_vseg(vbuf, gx + c, py, py + 1, col,
                           gx, gx + gw - 1, gy, gy + gh - 1);
        }
        prev_c = c;
    }
}

static void draw_vertical_or_ineq_x(const Expr *e, uint8_t *vbuf,
                                      int gx, int gy, int gw, int gh) {
    float xv = eval_expr_at(e, 0.0f);
    if (!isfinite(xv)) return;
    int px = graph_x_to_px(xv);

    if (e->type == EXPR_INEQ_X) {
        uint8_t tint = tint_color_at(e->color_idx);
        bool shade_left = (e->ineq == INEQ_LT || e->ineq == INEQ_LE);
        int x1 = shade_left ? gx : (px + 1 > gx ? px + 1 : gx);
        int x2 = shade_left ? (px - 1 < gx + gw - 1 ? px - 1 : gx + gw - 1) : (gx + gw - 1);
        int shade_step = g_app.pan_fast ? 2 : 1;
        for (int x = x1; x <= x2; x += shade_step) {
            asm_stipple_vspan(vbuf, x, gy, gy + gh - 1, tint);
        }
    }

    uint8_t col = curve_color_at(e->color_idx);
    bool dashed = (e->type == EXPR_INEQ_X) && (e->ineq == INEQ_LT || e->ineq == INEQ_GT);
    if (px >= gx && px < gx + gw) {
        if (dashed) {
            asm_vline_dashed(vbuf, px, gy, gy + gh - 1, col, 0xF0);
            if (px + 1 < gx + gw) {
                asm_vline_dashed(vbuf, px + 1, gy, gy + gh - 1, col, 0xF0);
            }
        } else {
            asm_thick_vseg(vbuf, px, gy, gy + gh - 1, col,
                           gx, gx + gw - 1, gy, gy + gh - 1);
        }
    }
}

void grapher_draw_all(void) {
    const int gx = graph_x0();
    const int gy = graph_y0();
    const int gw = graph_w();
    const int gh = graph_h();
    if (gw <= 0 || gh <= 0) return;

    gfx_SetClipRegion(gx, gy, gx + gw, gy + gh);
    gfx_Wait();
    uint8_t *vbuf = &gfx_vbuffer[0][0];

    /* Pass 1: Inequalities first so curves draw cleanly on top of shading */
    for (int i = 0; i < g_app.expr_count; i++) {
        const Expr *e = &g_app.exprs[i];
        if (!e->visible) continue;
        if (e->type == EXPR_INEQ_Y) {
            draw_explicit_or_ineq_y(e, vbuf, gx, gy, gw, gh);
        } else if (e->type == EXPR_INEQ_X) {
            draw_vertical_or_ineq_x(e, vbuf, gx, gy, gw, gh);
        }
    }

    /* Pass 2: Explicit curves & vertical lines */
    for (int i = 0; i < g_app.expr_count; i++) {
        const Expr *e = &g_app.exprs[i];
        if (!e->visible) continue;
        if (e->type == EXPR_EXPLICIT_Y) {
            draw_explicit_or_ineq_y(e, vbuf, gx, gy, gw, gh);
        } else if (e->type == EXPR_VERTICAL_X) {
            draw_vertical_or_ineq_x(e, vbuf, gx, gy, gw, gh);
        }
    }

    /* Pass 3: Points and Tables */
    for (int i = 0; i < g_app.expr_count; i++) {
        const Expr *e = &g_app.exprs[i];
        if (!e->visible) continue;
        uint8_t col = curve_color_at(e->color_idx);
        if (e->type == EXPR_POINT && e->eval_valid) {
            draw_point_marker(graph_x_to_px(e->eval_val), graph_y_to_py(e->eval_val2),
                              col, gx, gy, gw, gh);
        } else if (e->is_table) {
            for (int r = 0; r < e->table_count; r++) {
                if (e->tx_ok[r] && e->ty_ok[r]) {
                    draw_point_marker(graph_x_to_px(e->tx[r]), graph_y_to_py(e->ty[r]),
                                      col, gx, gy, gw, gh);
                }
            }
        }
    }

    gfx_SetClipRegion(0, 0, SCREEN_W, SCREEN_H);
}
