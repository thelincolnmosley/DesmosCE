#include "poi.h"
#include "eval.h"
#include "grapher.h"
#include "../app.h"
#include "../ui/font.h"
#include "../ui/ui_chrome.h"
#include <graphx.h>
#include <math.h>
#include <stdlib.h>

#define POI_SAMPLES 48

__attribute__((noinline))
static void add_poi(float x, float y, PoiKind kind) {
    if (g_app.poi_count >= MAX_POIS) return;
    if (!isfinite(x) || !isfinite(y)) return;

    if (fabsf(x) < 1e-4f) x = 0.0f;
    if (fabsf(y) < 1e-4f) y = 0.0f;

    if (x < g_app.cfg.x_min || x > g_app.cfg.x_max ||
        y < g_app.cfg.y_min || y > g_app.cfg.y_max) {
        return;
    }

    int16_t px = (int16_t)graph_x_to_px(x);
    int16_t py = (int16_t)graph_y_to_py(y);

    for (uint8_t i = 0; i < g_app.poi_count; i++) {
        if (abs(g_app.pois[i].px - px) <= 4 && abs(g_app.pois[i].py - py) <= 4) {
            return;
        }
    }

    PoiPoint *p = &g_app.pois[g_app.poi_count++];
    p->x = x;
    p->y = y;
    p->px = px;
    p->py = py;
    p->kind = kind;
}

static float diff_at(const Expr *a, const Expr *b, float x) {
    float v = eval_expr_at(a, x);
    return b ? (v - eval_expr_at(b, x)) : v;
}

__attribute__((noinline))
static float bisect_root(const Expr *a, const Expr *b, float lo, float hi) {
    float flo = diff_at(a, b, lo);
    for (int it = 0; it < 10; it++) {
        float mid = 0.5f * (lo + hi);
        float fmid = diff_at(a, b, mid);
        if (!isfinite(fmid)) break;
        if ((flo <= 0.0f && fmid <= 0.0f) || (flo >= 0.0f && fmid >= 0.0f)) {
            lo = mid;
            flo = fmid;
        } else {
            hi = mid;
        }
    }
    return 0.5f * (lo + hi);
}

/* mode: 0 = min(f), 1 = max(f), 2 = min|f - other| */
__attribute__((noinline))
static float golden_search(const Expr *e, const Expr *other, float a, float b, uint8_t mode) {
    const float gr = 0.61803399f;
    float c = b - gr * (b - a);
    float d = a + gr * (b - a);
    float fc = diff_at(e, other, c);
    float fd = diff_at(e, other, d);
    if (mode == 2) { fc = fabsf(fc); fd = fabsf(fd); }
    for (int it = 0; it < 10; it++) {
        bool pick_left = (mode == 1) ? (fc > fd) : (fc < fd);
        if (pick_left) {
            b = d; d = c; fd = fc;
            c = b - gr * (b - a);
            fc = diff_at(e, other, c);
            if (mode == 2) fc = fabsf(fc);
        } else {
            a = c; c = d; fc = fd;
            d = a + gr * (b - a);
            fd = diff_at(e, other, d);
            if (mode == 2) fd = fabsf(fd);
        }
    }
    return 0.5f * (a + b);
}

__attribute__((noinline))
static void scan_zeros(const Expr *e, const Expr *other, const float *xs,
                       const float *vals, float yr, PoiKind kind) {
    for (int i = 0; i < POI_SAMPLES; i++) {
        if (!isfinite(vals[i]) || !isfinite(vals[i + 1])) continue;
        if ((vals[i] <= 0.0f && vals[i + 1] >= 0.0f) || (vals[i] >= 0.0f && vals[i + 1] <= 0.0f)) {
            if (fabsf(vals[i + 1] - vals[i]) < yr * 1.5f) {
                float xr = bisect_root(e, other, xs[i], xs[i + 1]);
                if (fabsf(diff_at(e, other, xr)) < yr * 0.05f) {
                    add_poi(xr, other ? eval_expr_at(e, xr) : 0.0f, kind);
                }
            }
        } else if (i > 0 && isfinite(vals[i - 1]) &&
                   fabsf(vals[i]) <= fabsf(vals[i - 1]) && fabsf(vals[i]) <= fabsf(vals[i + 1]) &&
                   fabsf(vals[i]) < yr * 0.06f) {
            float xr = golden_search(e, other, xs[i - 1], xs[i + 1], 2);
            if (fabsf(diff_at(e, other, xr)) < yr * 2e-3f) {
                add_poi(xr, other ? eval_expr_at(e, xr) : 0.0f, kind);
            }
        }
    }
}

void poi_compute_for_active(void) {
    g_app.poi_count = 0;
    if (g_app.pan_fast) return;

    uint8_t idx = (g_app.focus == FOCUS_TRACE) ? g_app.trace_expr : g_app.active_expr;
    if (idx >= g_app.expr_count) return;
    const Expr *e = &g_app.exprs[idx];
    if (!e->visible || (e->type != EXPR_EXPLICIT_Y && e->type != EXPR_INEQ_Y)) return;

    const float xmin = g_app.cfg.x_min;
    const float xmax = g_app.cfg.x_max;
    const float yr = g_app.cfg.y_max - g_app.cfg.y_min;
    if (xmax <= xmin || yr <= 0.0f) return;

    static float xs[POI_SAMPLES + 1];
    static float ys[POI_SAMPLES + 1];
    static float ds[POI_SAMPLES + 1];

    float dx = (xmax - xmin) / (float)POI_SAMPLES;
    for (int i = 0; i <= POI_SAMPLES; i++) {
        xs[i] = xmin + (float)i * dx;
        ys[i] = eval_expr_at(e, xs[i]);
    }

    /* 1. Y-intercept */
    if (xmin <= 0.0f && xmax >= 0.0f) {
        add_poi(0.0f, eval_expr_at(e, 0.0f), POI_YINT);
    }

    /* 2. Roots */
    scan_zeros(e, NULL, xs, ys, yr, POI_ROOT);

    /* 3. Local Extrema */
    for (int i = 1; i < POI_SAMPLES; i++) {
        if (!isfinite(ys[i - 1]) || !isfinite(ys[i]) || !isfinite(ys[i + 1])) continue;
        float d1 = ys[i] - ys[i - 1];
        float d2 = ys[i + 1] - ys[i];
        if ((d1 > 0.0f && d2 <= 0.0f) || (d1 < 0.0f && d2 >= 0.0f)) {
            if (fabsf(d1) + fabsf(d2) > yr * 1e-4f) {
                float xe = golden_search(e, NULL, xs[i - 1], xs[i + 1], d1 > 0.0f ? 1 : 0);
                add_poi(xe, eval_expr_at(e, xe), POI_EXTREMUM);
            }
        }
    }

    /* 4. Curve Intersections */
    for (uint8_t j = 0; j < g_app.expr_count; j++) {
        if (j == idx) continue;
        const Expr *o = &g_app.exprs[j];
        if (!o->visible) continue;
        if (o->type == EXPR_VERTICAL_X || o->type == EXPR_INEQ_X) {
            float xv = eval_expr_at(o, 0.0f);
            add_poi(xv, eval_expr_at(e, xv), POI_INTERSECT);
            continue;
        }
        if (o->type != EXPR_EXPLICIT_Y && o->type != EXPR_INEQ_Y) continue;
        for (int i = 0; i <= POI_SAMPLES; i++) {
            float oy = eval_expr_at(o, xs[i]);
            ds[i] = (isfinite(ys[i]) && isfinite(oy)) ? (ys[i] - oy) : NAN;
        }
        scan_zeros(e, o, xs, ds, yr, POI_INTERSECT);
    }
}

__attribute__((noinline))
void poi_draw(void) {
    const int gx = graph_x0();
    const int gy = graph_y0();
    const int gw = graph_w();
    const int gh = graph_h();
    gfx_SetClipRegion(gx, gy, gx + gw, gy + gh);

    gfx_SetColor(COL_POI_GRAY);
    for (uint8_t i = 0; i < g_app.poi_count; i++) {
        int px = graph_x_to_px(g_app.pois[i].x);
        int py = graph_y_to_py(g_app.pois[i].y);
        if (px >= gx - 2 && px < gx + gw + 2 && py >= gy - 2 && py < gy + gh + 2) {
            gfx_FillCircle(px, py, 2);
        }
    }

    if (g_app.focus == FOCUS_TRACE && g_app.trace_valid) {
        int tpx = graph_x_to_px(g_app.trace_x);
        int tpy = graph_y_to_py(g_app.trace_y);
        if (tpx >= gx && tpx < gx + gw && tpy >= gy && tpy < gy + gh) {
            gfx_SetColor(COL_TEXT);
            gfx_FillCircle(tpx, tpy, 3);
        }

        static char xb[14], yb[14], t1[20], t2[28], pill[32];
        eval_format_num(g_app.trace_x, xb, sizeof(xb), 4);
        eval_format_num(g_app.trace_y, yb, sizeof(yb), 4);
        fmt_str2("(", xb, t1, sizeof(t1));
        fmt_str2(t1, ", ", t2, sizeof(t2));
        fmt_str2(t2, yb, t1, sizeof(t1));
        fmt_str2(t1, ")", pill, sizeof(pill));

        int pw = font6_str_width(pill) + 8;
        int ph = 11;
        int px = tpx + 5;
        int py = tpy + 4;
        if (px + pw + 3 > gx + gw) px = tpx - pw - 5;
        if (px < gx + 2) px = gx + 2;
        if (py + ph + 3 > gy + gh) py = tpy - ph - 5;
        if (py < gy + 2) py = gy + 2;

        gfx_SetColor(COL_SHADOW);
        gfx_FillRectangle(px + 1, py + 1, pw, ph);
        ui_fill_box(px, py, pw, ph, COL_BG, COL_BORDER);
        font6_draw_str(pill, px + 4, py + 3, COL_TEXT);
    }

    gfx_SetClipRegion(0, 0, SCREEN_W, SCREEN_H);
}
