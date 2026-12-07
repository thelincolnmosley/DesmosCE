#include "ui_graph.h"
#include "font.h"
#include "../app.h"
#include "../math/eval.h"
#include "../math/grapher.h"
#include "../math/poi.h"
#include <graphx.h>
#include <math.h>

static float nice_step_cached(float range, int max_ticks, float *last_range, float *last_step) {
    if (range <= 0.0f || max_ticks < 2) return 1.0f;
    if (fabsf(range - *last_range) <= range * 1e-4f && *last_step > 0.0f) {
        return *last_step;
    }
    float rough = range / (float)max_ticks;
    float p10 = powf(10.0f, floorf(logf(rough) * 0.43429448f));
    float norm = rough / p10;
    float nice;
    if (norm < 1.5f)      nice = 1.0f;
    else if (norm < 3.5f) nice = 2.0f;
    else if (norm < 7.5f) nice = 5.0f;
    else                  nice = 10.0f;
    *last_range = range;
    *last_step = nice * p10;
    return *last_step;
}

static void fmt_tick(float v, float step, char *out, size_t cap) {
    if (fabsf(v) < step * 1e-3f) v = 0.0f;
    eval_format_num(v, out, cap, (step >= 0.1f) ? 1 : 2);
}

__attribute__((noinline))
static void draw_tick_labels(float vmin, float vmax, float step, float scale,
                             int g0, int g1, int fixed_axis_pos, bool axis_vis,
                             int ortho0, int ortho1, bool is_y) {
    static char buf[16];
    int label_y = 0;
    if (!is_y) {
        label_y = axis_vis ? (fixed_axis_pos + 3)
                           : (fixed_axis_pos < ortho0 ? ortho0 + 2 : ortho1 - 9);
        if (label_y + 7 >= ortho1) label_y = fixed_axis_pos - 8;
    }

    float start = floorf(vmin / step) * step;
    float pf = is_y
        ? ((float)(g1 - 1) - (start - vmin) * scale)
        : ((float)g0 + (start - vmin) * scale);
    float dp = is_y ? (-step * scale) : (step * scale);
    float v = start;
    int n = (int)((vmax - start) / step) + 2;
    for (int i = 0; i < n; i++, v += step, pf += dp) {
        if (fabsf(v) < step * 1e-3f) continue; /* origin '0' drawn once */
        fmt_tick(v, step, buf, sizeof(buf));
        int tw = font6_str_width(buf);
        int lx, ly;
        bool vis;
        int p = (int)(pf + (pf >= 0.0f ? 0.5f : -0.5f));
        if (!is_y) {
            lx = p - tw / 2;
            ly = label_y;
            vis = (lx >= g0 + 1 && lx + tw < g1 - 1);
        } else {
            lx = axis_vis ? (fixed_axis_pos - tw - 3)
                          : (fixed_axis_pos < ortho0 ? ortho0 + 2 : ortho1 - tw - 3);
            if (lx < ortho0 + 1) lx = fixed_axis_pos + 3;
            ly = p - 3;
            vis = (ly >= g0 + 1 && ly + 6 < g1 - 1);
        }
        if (vis) {
            /* Subtle background halo for crispness */
            gfx_SetColor(COL_BG);
            gfx_FillRectangle(lx - 1, ly - 1, tw + 2, 7);
            font6_draw_str(buf, lx, ly, COL_MUTED);
        }
    }
}

__attribute__((noinline))
static void draw_grid_lines(float vmin, float vmax, float step, float scale,
                            int g0, int g1, int ortho0, int ortho_len,
                            uint8_t color, bool horiz) {
    gfx_SetColor(color);
    float start = floorf(vmin / step) * step;
    float pf = horiz
        ? ((float)(g1 - 1) - (start - vmin) * scale)
        : ((float)g0 + (start - vmin) * scale);
    float dp = horiz ? (-step * scale) : (step * scale);
    int n = (int)((vmax - start) / step) + 2;
    for (int i = 0; i < n; i++) {
        int p = (int)(pf + (pf >= 0.0f ? 0.5f : -0.5f));
        if (p >= g0 && p < g1) {
            if (horiz) gfx_HorizLine_NoClip(ortho0, p, ortho_len);
            else       gfx_VertLine_NoClip(p, ortho0, ortho_len);
        }
        pf += dp;
    }
}

__attribute__((noinline))
static void draw_arrowhead(int x, int y, int sx, int sy, bool horiz) {
    gfx_Line(x, y, x + sx, y + sy);
    gfx_Line(x, y, x + (horiz ? sx : -sx), y + (horiz ? -sy : sy));
}

void ui_graph_draw(void) {
    static float s_last_xr = 0.0f, s_last_xstep = 0.0f;
    static float s_last_yr = 0.0f, s_last_ystep = 0.0f;

    const int gx = graph_x0();
    const int gy = graph_y0();
    const int gw = graph_w();
    const int gh = graph_h();

    gfx_SetClipRegion(gx, gy, gx + gw, gy + gh);
    gfx_SetColor(COL_BG);
    gfx_FillRectangle_NoClip(gx, gy, gw, gh);

    const float xmin = g_app.cfg.x_min;
    const float xmax = g_app.cfg.x_max;
    const float ymin = g_app.cfg.y_min;
    const float ymax = g_app.cfg.y_max;
    const float xr = xmax - xmin;
    const float yr = ymax - ymin;
    if (xr <= 0.0f || yr <= 0.0f) {
        gfx_SetClipRegion(0, 0, SCREEN_W, SCREEN_H);
        return;
    }

    const float x_scale = (float)gw / xr;
    const float y_scale = (float)gh / yr;

    float xstep = (g_app.cfg.x_step > 0.0f) ? g_app.cfg.x_step : nice_step_cached(xr, gw / 40, &s_last_xr, &s_last_xstep);
    float ystep = (g_app.cfg.y_step > 0.0f) ? g_app.cfg.y_step : nice_step_cached(yr, gh / 38, &s_last_yr, &s_last_ystep);

    /* 1. Minor gridlines (skipped during fast pan preview) */
    if (g_app.cfg.show_grid && g_app.cfg.show_minor && !g_app.pan_fast) {
        draw_grid_lines(xmin, xmax, xstep * 0.25f, x_scale, gx, gx + gw, gy, gh, COL_MINOR_GRID, false);
        draw_grid_lines(ymin, ymax, ystep * 0.25f, y_scale, gy, gy + gh, gx, gw, COL_MINOR_GRID, true);
    }

    /* 2. Major gridlines */
    if (g_app.cfg.show_grid) {
        draw_grid_lines(xmin, xmax, xstep, x_scale, gx, gx + gw, gy, gh, COL_MAJOR_GRID, false);
        draw_grid_lines(ymin, ymax, ystep, y_scale, gy, gy + gh, gx, gw, COL_MAJOR_GRID, true);
    }

    /* 3. Axes */
    int ax = gx + (int)roundf((0.0f - xmin) * x_scale);
    int ay = gy + gh - 1 - (int)roundf((0.0f - ymin) * y_scale);
    bool x_axis_vis = (ay >= gy && ay < gy + gh);
    bool y_axis_vis = (ax >= gx && ax < gx + gw);

    gfx_SetColor(COL_TEXT);
    if (x_axis_vis) {
        gfx_HorizLine_NoClip(gx, ay, gw);
        if (g_app.cfg.show_arrows) {
            draw_arrowhead(gx, ay, 4, 3, true);
            draw_arrowhead(gx + gw - 1, ay, -4, 3, true);
        }
    }
    if (y_axis_vis) {
        gfx_VertLine_NoClip(ax, gy, gh);
        if (g_app.cfg.show_arrows) {
            draw_arrowhead(ax, gy, 3, 4, false);
            draw_arrowhead(ax, gy + gh - 1, 3, -4, false);
        }
    }

    /* 4. Axis Tick Labels */
    if (g_app.cfg.show_axis_nums) {
        draw_tick_labels(xmin, xmax, xstep, x_scale, gx, gx + gw, ay, x_axis_vis, gy, gy + gh, false);
        draw_tick_labels(ymin, ymax, ystep, y_scale, gy, gy + gh, ax, y_axis_vis, gx, gx + gw, true);

        if (x_axis_vis && y_axis_vis) {
            int ox = ax - 6;
            int oy = ay + 3;
            if (ox < gx + 1) ox = ax + 3;
            if (oy + 6 >= gy + gh) oy = ay - 8;
            font6_draw_str("0", ox, oy, COL_MUTED);
        }
    }

    /* 5. Plot curves, inequalities, points, and tables */
    grapher_draw_all();

    /* 6. Points of Interest & Trace pill */
    poi_draw();

    gfx_SetClipRegion(0, 0, SCREEN_W, SCREEN_H);
}
