#include "app.h"
#include "input.h"
#include "math/parser.h"
#include "math/eval.h"
#include "math/grapher.h"
#include "math/poi.h"
#include "ui/palette.h"
#include "ui/ui_chrome.h"
#include "ui/ui_expr.h"
#include "ui/ui_graph.h"
#include "ui/ui_popups.h"
#include <graphx.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/timers.h>

AppState g_app;

void app_reset_viewport(void) {
    g_app.cfg.x_min = -10.0f;
    g_app.cfg.x_max = 10.0f;
    float gw = (float)graph_w();
    float gh = (float)graph_h();
    float half_y = 10.0f * (gh / gw);
    g_app.cfg.y_min = -half_y;
    g_app.cfg.y_max = half_y;
    g_app.dirty_graph = true;
}

bool app_viewport_is_default(void) {
    float gw = (float)graph_w();
    float gh = (float)graph_h();
    float expected_hy = 10.0f * (gh / gw);
    return fabsf(g_app.cfg.x_min + 10.0f) < 1e-3f &&
           fabsf(g_app.cfg.x_max - 10.0f) < 1e-3f &&
           fabsf(g_app.cfg.y_min + expected_hy) < 1e-2f &&
           fabsf(g_app.cfg.y_max - expected_hy) < 1e-2f;
}

__attribute__((noinline))
void app_update_tables(void) {
    for (int i = 0; i < g_app.expr_count; i++) {
        Expr *t = &g_app.exprs[i];
        if (!t->is_table || t->table_src_expr < 0 || t->table_src_expr >= g_app.expr_count) continue;
        const Expr *src = &g_app.exprs[t->table_src_expr];
        if (src->type != EXPR_EXPLICIT_Y && src->type != EXPR_INEQ_Y && src->type != EXPR_FUNC_DEF) continue;
        for (int r = 0; r < t->table_count; r++) {
            if (!t->tx_ok[r]) {
                t->ty_ok[r] = false;
                t->ty_str[r][0] = '\0';
                continue;
            }
            float yv = eval_expr_at(src, t->tx[r]);
            if (isfinite(yv)) {
                t->ty[r] = yv;
                t->ty_ok[r] = true;
                eval_format_num(yv, t->ty_str[r], TABLE_CELL_MAX, 3);
            } else {
                t->ty_ok[r] = false;
                fmt_str2("undef", "", t->ty_str[r], TABLE_CELL_MAX);
            }
        }
        g_app.dirty_graph = true;
    }
}

__attribute__((noinline))
void app_compile_all(void) {
    parser_compile_all();
    app_update_tables();
    ui_expr_keep_visible();
    poi_compute_for_active();
    g_app.dirty_sidebar = true;
}

static void capture_snap(UndoSnap *s) {
    s->expr_count = g_app.expr_count;
    s->active_expr = g_app.active_expr;
    for (int i = 0; i < MAX_EXPRS; i++) {
        memcpy(s->text[i], g_app.exprs[i].text, EXPR_TEXT_MAX);
        s->color_idx[i] = g_app.exprs[i].color_idx;
        s->visible[i] = g_app.exprs[i].visible;
        s->is_table[i] = g_app.exprs[i].is_table;
    }
}

static void restore_snap(const UndoSnap *s) {
    g_app.expr_count = s->expr_count;
    g_app.active_expr = s->active_expr;
    if (g_app.expr_count == 0) g_app.expr_count = 1;
    if (g_app.active_expr >= g_app.expr_count) g_app.active_expr = g_app.expr_count - 1;
    for (int i = 0; i < MAX_EXPRS; i++) {
        memcpy(g_app.exprs[i].text, s->text[i], EXPR_TEXT_MAX);
        g_app.exprs[i].len = (uint8_t)strlen(g_app.exprs[i].text);
        g_app.exprs[i].cursor = g_app.exprs[i].len;
        g_app.exprs[i].color_idx = s->color_idx[i];
        g_app.exprs[i].visible = s->visible[i];
        g_app.exprs[i].is_table = s->is_table[i];
        if (!g_app.exprs[i].is_table) g_app.exprs[i].table_src_expr = -1;
    }
    app_compile_all();
}

void app_push_undo(void) {
    g_app.undo_head = (g_app.undo_head + 1) % UNDO_DEPTH;
    capture_snap(&g_app.undo_buf[g_app.undo_head]);
    if (g_app.undo_count < UNDO_DEPTH - 1) g_app.undo_count++;
    g_app.redo_count = 0;
}

void app_undo(void) {
    if (g_app.undo_count == 0) return;
    uint8_t next = (g_app.undo_head + 1) % UNDO_DEPTH;
    capture_snap(&g_app.undo_buf[next]);
    restore_snap(&g_app.undo_buf[g_app.undo_head]);
    g_app.undo_head = (g_app.undo_head + UNDO_DEPTH - 1) % UNDO_DEPTH;
    g_app.undo_count--;
    if (g_app.redo_count < UNDO_DEPTH - 1) g_app.redo_count++;
}

void app_redo(void) {
    if (g_app.redo_count == 0) return;
    g_app.undo_head = (g_app.undo_head + 1) % UNDO_DEPTH;
    uint8_t next = (g_app.undo_head + 1) % UNDO_DEPTH;
    restore_snap(&g_app.undo_buf[next]);
    g_app.undo_count++;
    g_app.redo_count--;
}

static void reset_expr_slot(Expr *e, uint8_t color_idx) {
    memset(e, 0, sizeof(*e));
    e->visible = true;
    e->color_idx = color_idx;
    e->table_src_expr = -1;
    e->slider_min = -10.0f;
    e->slider_max = 10.0f;
    e->slider_step = 0.2f;
    e->slider_dir = 1;
}

void app_insert_str(const char *s) {
    if (g_app.active_expr >= g_app.expr_count) return;
    Expr *e = &g_app.exprs[g_app.active_expr];
    if (e->is_table) return;

    size_t slen = strlen(s);
    if (e->len + slen >= EXPR_TEXT_MAX) return;

    app_push_undo();
    memmove(&e->text[e->cursor + slen], &e->text[e->cursor], e->len - e->cursor + 1);
    memcpy(&e->text[e->cursor], s, slen);
    e->len += (uint8_t)slen;
    e->cursor += (uint8_t)slen;
    app_compile_all();
}

void app_add_expr(void) {
    if (g_app.expr_count >= MAX_EXPRS) {
        g_app.focus = FOCUS_LIST;
        return;
    }
    app_push_undo();
    uint8_t idx = g_app.expr_count++;
    reset_expr_slot(&g_app.exprs[idx], g_app.next_color++ % 6);
    g_app.active_expr = idx;
    g_app.focus = FOCUS_LIST;
    app_compile_all();
}

void app_add_table(void) {
    if (g_app.expr_count >= MAX_EXPRS) {
        g_app.focus = FOCUS_LIST;
        return;
    }
    app_push_undo();
    uint8_t idx = g_app.expr_count++;
    Expr *e = &g_app.exprs[idx];
    reset_expr_slot(e, g_app.next_color++ % 6);
    e->is_table = true;
    e->type = EXPR_TABLE;
    e->table_count = 1;
    g_app.active_expr = idx;
    g_app.focus = FOCUS_TABLE;
    app_compile_all();
}

void app_create_table_from_expr(uint8_t idx) {
    if (idx >= g_app.expr_count || g_app.expr_count >= MAX_EXPRS) return;
    Expr *src = &g_app.exprs[idx];
    if (src->type != EXPR_EXPLICIT_Y && src->type != EXPR_INEQ_Y && src->type != EXPR_FUNC_DEF) return;

    app_push_undo();
    uint8_t tidx = g_app.expr_count++;
    Expr *t = &g_app.exprs[tidx];
    reset_expr_slot(t, src->color_idx);
    t->is_table = true;
    t->type = EXPR_TABLE;
    t->table_src_expr = (int8_t)idx;
    t->table_count = 5;
    for (int r = 0; r < 5; r++) {
        float xv = (float)(r - 2);
        t->tx[r] = xv;
        t->tx_ok[r] = true;
        fmt_int(r - 2, t->tx_str[r], TABLE_CELL_MAX);
    }
    g_app.active_expr = tidx;
    g_app.edit_mode = false;
    g_app.focus = FOCUS_TABLE;
    app_compile_all();
}

static void duplicate_expr_at(uint8_t idx) {
    if (idx >= g_app.expr_count || g_app.expr_count >= MAX_EXPRS) return;
    app_push_undo();
    uint8_t nid = g_app.expr_count++;
    g_app.exprs[nid] = g_app.exprs[idx];
    g_app.exprs[nid].color_idx = g_app.next_color++ % 6;
    g_app.active_expr = nid;
    g_app.edit_mode = false;
    app_compile_all();
}

static void delete_expr_at(uint8_t idx) {
    if (idx >= g_app.expr_count) return;
    app_push_undo();
    if (g_app.expr_count == 1) {
        reset_expr_slot(&g_app.exprs[0], 0);
        g_app.next_color = 1;
        g_app.active_expr = 0;
    } else {
        for (int i = idx; i + 1 < g_app.expr_count; i++) {
            g_app.exprs[i] = g_app.exprs[i + 1];
        }
        g_app.expr_count--;
        for (int i = 0; i < g_app.expr_count; i++) {
            if (g_app.exprs[i].is_table) {
                if (g_app.exprs[i].table_src_expr == (int8_t)idx) {
                    g_app.exprs[i].table_src_expr = -1;
                } else if (g_app.exprs[i].table_src_expr > (int8_t)idx) {
                    g_app.exprs[i].table_src_expr--;
                }
            }
        }
        if (g_app.active_expr >= g_app.expr_count) {
            g_app.active_expr = g_app.expr_count - 1;
        }
    }
    app_compile_all();
}

static void handle_sto_cycle(Expr *e) {
    static const char *const ops[5] = { "=", "<", ">", "<=", ">=" };
    if (e->cursor >= 2 && e->text[e->cursor - 1] == '=' && e->text[e->cursor - 2] == '<') {
        app_push_undo();
        memmove(&e->text[e->cursor - 2], &e->text[e->cursor], e->len - e->cursor + 1);
        e->len -= 2; e->cursor -= 2;
        app_insert_str(">=");
        return;
    }
    if (e->cursor >= 2 && e->text[e->cursor - 1] == '=' && e->text[e->cursor - 2] == '>') {
        app_push_undo();
        memmove(&e->text[e->cursor - 2], &e->text[e->cursor], e->len - e->cursor + 1);
        e->len -= 2; e->cursor -= 2;
        app_insert_str("=");
        return;
    }
    if (e->cursor >= 1) {
        char prev = e->text[e->cursor - 1];
        int next_idx = -1;
        if (prev == '=') next_idx = 1;
        else if (prev == '<') next_idx = 2;
        else if (prev == '>') next_idx = 3;
        if (next_idx > 0) {
            app_push_undo();
            memmove(&e->text[e->cursor - 1], &e->text[e->cursor], e->len - e->cursor + 1);
            e->len--; e->cursor--;
            app_insert_str(ops[next_idx]);
            return;
        }
    }
    app_insert_str("=");
}

__attribute__((noinline))
static void handle_toolbar_event(InputEvent ev) {
    uint8_t max_btn = g_app.edit_mode ? 4 : 5;
    if (ev.kind == ACT_LEFT) {
        g_app.toolbar_idx = (g_app.toolbar_idx == 0) ? (max_btn - 1) : (g_app.toolbar_idx - 1);
    } else if (ev.kind == ACT_RIGHT) {
        g_app.toolbar_idx = (g_app.toolbar_idx + 1) % max_btn;
    } else if (ev.kind == ACT_DOWN) {
        g_app.focus = g_app.exprs[g_app.active_expr].is_table ? FOCUS_TABLE : FOCUS_LIST;
    } else if (ev.kind == ACT_KEY_ENTER) {
        if (!g_app.edit_mode) {
            if (g_app.toolbar_idx == 0) {
                g_app.popup_sel = 0;
                g_app.focus = FOCUS_POPUP_ADD;
            } else if (g_app.toolbar_idx == 1) {
                app_undo();
            } else if (g_app.toolbar_idx == 2) {
                app_redo();
            } else if (g_app.toolbar_idx == 3) {
                g_app.edit_mode = true;
                g_app.toolbar_idx = 3;
                g_app.edit_row_sel = 0;
            } else if (g_app.toolbar_idx == 4) {
                g_app.sidebar_collapsed = true;
                g_app.focus = FOCUS_GRAPH;
            }
        } else {
            if (g_app.toolbar_idx == 0) {
                app_push_undo();
                g_app.expr_count = 1;
                reset_expr_slot(&g_app.exprs[0], 0);
                g_app.next_color = 1;
                g_app.active_expr = 0;
                g_app.edit_mode = false;
                g_app.focus = FOCUS_LIST;
                app_compile_all();
            } else if (g_app.toolbar_idx == 1) {
                app_undo();
            } else if (g_app.toolbar_idx == 2) {
                app_redo();
            } else if (g_app.toolbar_idx == 3) {
                g_app.edit_mode = false;
                g_app.focus = FOCUS_LIST;
            }
        }
    }
}

static void reeval_non_curves(void) {
    for (int i = 0; i < g_app.expr_count; i++) {
        Expr *d = &g_app.exprs[i];
        if (d->type == EXPR_VERTICAL_X || d->type == EXPR_EVAL || d->type == EXPR_POINT) {
            parser_compile_expr(d);
        }
    }
}

static void sync_slider_text(Expr *e) {
    char nbuf[16];
    char prefix[3] = { e->slider_var, '=', '\0' };
    eval_format_num(e->slider_val, nbuf, sizeof(nbuf), 2);
    fmt_str2(prefix, nbuf, e->text, EXPR_TEXT_MAX);
    e->len = (uint8_t)strlen(e->text);
    e->cursor = e->len;
    reeval_non_curves();
    app_update_tables();
    g_app.dirty_graph = true;
    g_app.dirty_sidebar = true;
}

__attribute__((noinline))
static void select_expr(uint8_t idx, bool enter_slider) {
    g_app.active_expr = idx;
    Expr *ne = &g_app.exprs[idx];
    if (ne->is_table) g_app.focus = FOCUS_TABLE;
    else if (enter_slider && ne->type == EXPR_SLIDER) g_app.focus = FOCUS_SLIDER;
    else g_app.focus = FOCUS_LIST;
    ui_expr_keep_visible();
}

__attribute__((noinline))
static void handle_slider_event(InputEvent ev) {
    Expr *e = &g_app.exprs[g_app.active_expr];
    if (ev.kind == ACT_UP) {
        g_app.focus = FOCUS_LIST;
    } else if (ev.kind == ACT_DOWN) {
        if (g_app.active_expr + 1 < g_app.expr_count) {
            select_expr(g_app.active_expr + 1, false);
        }
    } else if (ev.kind == ACT_LEFT) {
        e->slider_val -= e->slider_step;
        if (e->slider_val < e->slider_min) e->slider_val = e->slider_min;
        sync_slider_text(e);
    } else if (ev.kind == ACT_RIGHT) {
        e->slider_val += e->slider_step;
        if (e->slider_val > e->slider_max) e->slider_val = e->slider_max;
        sync_slider_text(e);
    } else if (ev.kind == ACT_KEY_ENTER) {
        e->slider_playing = !e->slider_playing;
    } else if (ev.kind == ACT_COLOR_MENU) {
        g_app.popup_sel = e->color_idx;
        g_app.focus = FOCUS_POPUP_COLOR;
    }
}

__attribute__((noinline))
static void reparse_table_cell(Expr *e, uint8_t r, uint8_t c) {
    const char *s = (c == 0) ? e->tx_str[r] : e->ty_str[r];
    if (s[0] == '\0') {
        if (c == 0) {
            e->tx_ok[r] = false;
            if (e->table_src_expr >= 0) {
                e->ty_ok[r] = false;
                e->ty_str[r][0] = '\0';
            }
        } else {
            e->ty_ok[r] = false;
        }
        g_app.dirty_graph = true;
        return;
    }
    const char *endp = NULL;
    float v = eval_parse_float(s, &endp);
    bool ok = (endp != s && *endp == '\0' && isfinite(v));
    if (c == 0) {
        e->tx[r] = v;
        e->tx_ok[r] = ok;
        app_update_tables();
    } else {
        e->ty[r] = v;
        e->ty_ok[r] = ok;
    }
    g_app.dirty_graph = true;
}

__attribute__((noinline))
static void table_append_inc_row(Expr *e, uint8_t dest_col) {
    if (e->table_count >= MAX_TABLE_ROWS) return;
    uint8_t nr = e->table_count++;
    e->table_row = nr;
    e->table_col = dest_col;

    float next_x = 0.0f;
    bool has_inc = false;
    if (nr >= 2 && e->tx_ok[nr - 1] && e->tx_ok[nr - 2]) {
        next_x = e->tx[nr - 1] + (e->tx[nr - 1] - e->tx[nr - 2]);
        has_inc = isfinite(next_x);
    } else if (nr == 1 && e->tx_ok[0]) {
        next_x = e->tx[0] + 1.0f;
        has_inc = isfinite(next_x);
    }
    if (has_inc) {
        e->tx[nr] = next_x;
        e->tx_ok[nr] = true;
        eval_format_num(next_x, e->tx_str[nr], TABLE_CELL_MAX, 3);
        app_update_tables();
    } else {
        e->tx_str[nr][0] = '\0';
        e->tx_ok[nr] = false;
        e->table_col = 0;
    }
    g_app.dirty_graph = true;
    ui_expr_keep_visible();
}

__attribute__((noinline))
static void handle_table_event(InputEvent ev) {
    Expr *e = &g_app.exprs[g_app.active_expr];
    if (!e->is_table) { g_app.focus = FOCUS_LIST; return; }

    if (ev.kind == ACT_UP) {
        if (e->table_row > 0) {
            e->table_row--;
        } else if (g_app.active_expr > 0) {
            select_expr(g_app.active_expr - 1, false);
        } else {
            g_app.focus = FOCUS_TOOLBAR;
        }
        return;
    }
    if (ev.kind == ACT_DOWN) {
        if (e->table_row + 1 < e->table_count) {
            e->table_row++;
        } else if (g_app.active_expr + 1 < g_app.expr_count) {
            select_expr(g_app.active_expr + 1, false);
        }
        return;
    }
    if (ev.kind == ACT_LEFT || ev.kind == ACT_RIGHT) {
        e->table_col ^= 1;
        return;
    }
    if (ev.kind == ACT_COLOR_MENU) {
        g_app.popup_sel = e->color_idx;
        g_app.focus = FOCUS_POPUP_COLOR;
        return;
    }
    if (ev.kind == ACT_KEY_ENTER) {
        if (e->table_src_expr >= 0) {
            /* Linked f(x) table: Enter advances/adds auto-incremented x1 rows */
            if (e->table_row + 1 < e->table_count) {
                e->table_row++;
                e->table_col = 0;
            } else {
                table_append_inc_row(e, 0);
            }
        } else if (e->table_col == 0) {
            if (e->table_row + 1 < e->table_count) {
                e->table_col = 1;
            } else if (e->tx_ok[e->table_row] && !e->ty_ok[e->table_row]) {
                e->table_col = 1;
            } else {
                table_append_inc_row(e, 0);
            }
        } else {
            if (e->table_row + 1 < e->table_count) {
                e->table_row++;
                e->table_col = 1;
            } else {
                table_append_inc_row(e, 1);
            }
        }
        return;
    }
    char *cell = (e->table_col == 0) ? e->tx_str[e->table_row] : e->ty_str[e->table_row];
    bool ro_col = (e->table_src_expr >= 0 && e->table_col == 1);

    if (ev.kind == ACT_CHAR && ((ev.ch >= '0' && ev.ch <= '9') || ev.ch == '.' || ev.ch == '-')) {
        if (ro_col) return;
        size_t len = strlen(cell);
        if (len + 1 < TABLE_CELL_MAX) {
            cell[len] = ev.ch;
            cell[len + 1] = '\0';
            reparse_table_cell(e, e->table_row, e->table_col);
        }
        return;
    }
    if (ev.kind == ACT_KEY_DEL) {
        size_t len = ro_col ? 0 : strlen(cell);
        if (len > 0) {
            cell[len - 1] = '\0';
            reparse_table_cell(e, e->table_row, e->table_col);
        } else if (g_app.edit_mode) {
            delete_expr_at(g_app.active_expr);
        }
        return;
    }
    if (ev.kind == ACT_KEY_CLEAR) {
        if (g_app.edit_mode) {
            delete_expr_at(g_app.active_expr);
        } else if (!ro_col) {
            cell[0] = '\0';
            reparse_table_cell(e, e->table_row, e->table_col);
        }
        return;
    }
}

__attribute__((noinline))
static void del_span(Expr *e, uint8_t start, uint8_t count) {
    app_push_undo();
    memmove(&e->text[start], &e->text[start + count], e->len - (start + count) + 1);
    e->len -= count;
    e->cursor = start;
    app_compile_all();
}

__attribute__((noinline))
static void handle_list_event(InputEvent ev) {
    Expr *e = &g_app.exprs[g_app.active_expr];

    if (g_app.edit_mode) {
        if (ev.kind == ACT_UP) {
            if (g_app.active_expr > 0) g_app.active_expr--;
            else { g_app.focus = FOCUS_TOOLBAR; g_app.toolbar_idx = 3; }
            ui_expr_keep_visible();
        } else if (ev.kind == ACT_DOWN) {
            if (g_app.active_expr + 1 < g_app.expr_count) g_app.active_expr++;
            ui_expr_keep_visible();
        } else if (ev.kind == ACT_LEFT) {
            g_app.edit_row_sel = (g_app.edit_row_sel == 0) ? 3 : (g_app.edit_row_sel - 1);
        } else if (ev.kind == ACT_RIGHT) {
            g_app.edit_row_sel = (g_app.edit_row_sel + 1) % 4;
        } else if (ev.kind == ACT_KEY_ENTER) {
            if (g_app.edit_row_sel == 0) {
                g_app.popup_sel = e->color_idx;
                g_app.focus = FOCUS_POPUP_COLOR;
            } else if (g_app.edit_row_sel == 1) {
                duplicate_expr_at(g_app.active_expr);
            } else if (g_app.edit_row_sel == 2) {
                app_create_table_from_expr(g_app.active_expr);
            } else {
                delete_expr_at(g_app.active_expr);
            }
        } else if (ev.kind == ACT_KEY_DEL || ev.kind == ACT_KEY_CLEAR) {
            delete_expr_at(g_app.active_expr);
        }
        return;
    }

    if (ev.kind == ACT_UP) {
        if (g_app.active_expr > 0) {
            select_expr(g_app.active_expr - 1, true);
        } else {
            g_app.focus = FOCUS_TOOLBAR;
            g_app.toolbar_idx = 0;
        }
        return;
    }
    if (ev.kind == ACT_DOWN) {
        if (e->type == EXPR_SLIDER && g_app.focus == FOCUS_LIST) {
            g_app.focus = FOCUS_SLIDER;
        } else if (g_app.active_expr + 1 < g_app.expr_count) {
            select_expr(g_app.active_expr + 1, false);
        }
        return;
    }
    if (ev.kind == ACT_LEFT || ev.kind == ACT_RIGHT ||
        ev.kind == ACT_2ND_LEFT || ev.kind == ACT_2ND_RIGHT) {
        if (ev.kind == ACT_2ND_LEFT) {
            e->cursor = 0;
        } else if (ev.kind == ACT_2ND_RIGHT) {
            e->cursor = e->len;
        } else if (ev.kind == ACT_LEFT && e->cursor > 0) {
            if (e->cursor >= 3 && strncmp(&e->text[e->cursor - 3], "}/{", 3) == 0) {
                e->cursor -= 3;
            } else if (e->cursor >= 2 && strncmp(&e->text[e->cursor - 2], "/{", 2) == 0) {
                e->cursor -= 2;
            } else {
                e->cursor--;
            }
        } else if (ev.kind == ACT_RIGHT && e->cursor < e->len) {
            if (e->cursor + 3 <= e->len && strncmp(&e->text[e->cursor], "}/{", 3) == 0) {
                e->cursor += 3;
            } else if (e->cursor + 2 <= e->len && strncmp(&e->text[e->cursor], "/{", 2) == 0) {
                e->cursor += 2;
            } else {
                e->cursor++;
            }
        }
        ui_expr_keep_visible();
        return;
    }
    if (ev.kind == ACT_CHAR) {
        if (ev.ch == '/') {
            if (e->cursor == 0 || strchr("+-*=(,{<", e->text[e->cursor - 1]) != NULL) {
                if (e->len + 5 < EXPR_TEXT_MAX) {
                    app_insert_str("{}/{}");
                    e->cursor -= 4;
                    ui_expr_keep_visible();
                }
            } else if (e->len + 3 < EXPR_TEXT_MAX) {
                app_insert_str("/{}");
                e->cursor--;
                ui_expr_keep_visible();
            }
            return;
        }
        if (ev.ch == ')' && e->cursor < e->len && e->text[e->cursor] == '}') {
            int total_open = 0, inner_open = 0, bdepth = 0;
            for (uint8_t k = 0; k < e->cursor; k++) {
                char c = e->text[k];
                if (c == '{') { if (bdepth == 0) inner_open = 0; bdepth++; }
                else if (c == '}' && bdepth > 0) { bdepth--; }
                else if (c == '(') { total_open++; inner_open++; }
                else if (c == ')') {
                    if (total_open > 0) total_open--;
                    if (inner_open > 0) inner_open--;
                }
            }
            if (inner_open == 0 && total_open > 0) e->cursor++;
        }
        char tmp[2] = { ev.ch, '\0' };
        app_insert_str(tmp);
        return;
    }
    if (ev.kind == ACT_STR && ev.str) {
        app_insert_str(ev.str);
        return;
    }
    if (ev.kind == ACT_STO_CYCLE) {
        handle_sto_cycle(e);
        return;
    }
    if (ev.kind == ACT_TOGGLE_FRAC) {
        if (e->type == EXPR_EVAL && e->frac_valid) {
            e->show_fraction = !e->show_fraction;
        }
        return;
    }
    if (ev.kind == ACT_COLOR_MENU) {
        g_app.popup_sel = e->color_idx;
        g_app.focus = FOCUS_POPUP_COLOR;
        return;
    }
    if (ev.kind == ACT_KEY_DEL) {
        if (e->len == 0) {
            delete_expr_at(g_app.active_expr);
        } else if (e->cursor >= 1 && e->cursor + 4 <= e->len &&
                   strncmp(&e->text[e->cursor - 1], "{}/{}", 5) == 0) {
            del_span(e, e->cursor - 1, 5);
        } else if (e->cursor >= 4 && e->cursor + 1 <= e->len &&
                   strncmp(&e->text[e->cursor - 4], "{}/{}", 5) == 0) {
            del_span(e, e->cursor - 4, 5);
        } else if (e->cursor >= 2 && e->cursor < e->len &&
                   strncmp(&e->text[e->cursor - 2], "/{}", 3) == 0) {
            del_span(e, e->cursor - 2, 3);
        } else if (e->cursor > 0) {
            del_span(e, e->cursor - 1, 1);
        }
        return;
    }
    if (ev.kind == ACT_KEY_CLEAR) {
        if (e->len > 0) {
            app_push_undo();
            e->text[0] = '\0';
            e->len = 0;
            e->cursor = 0;
            app_compile_all();
        }
        return;
    }
    if (ev.kind == ACT_KEY_ENTER) {
        if (e->undefined_var && e->undef_name && g_app.expr_count < MAX_EXPRS) {
            char sbuf[4] = { e->undef_name, '=', '1', '\0' };
            app_add_expr();
            app_insert_str(sbuf);
            return;
        }
        if (g_app.active_expr + 1 < g_app.expr_count && g_app.exprs[g_app.active_expr + 1].len == 0) {
            g_app.active_expr++;
            ui_expr_keep_visible();
        } else {
            app_add_expr();
        }
        return;
    }
}

__attribute__((noinline))
void app_zoom_scale(float factor) {
    float cx = 0.5f * (g_app.cfg.x_min + g_app.cfg.x_max);
    float cy = 0.5f * (g_app.cfg.y_min + g_app.cfg.y_max);
    float hx = 0.5f * (g_app.cfg.x_max - g_app.cfg.x_min) * factor;
    float hy = 0.5f * (g_app.cfg.y_max - g_app.cfg.y_min) * factor;
    if (hx < 1e-4f || hx > 1e6f) return;
    g_app.cfg.x_min = cx - hx;
    g_app.cfg.x_max = cx + hx;
    g_app.cfg.y_min = cy - hy;
    g_app.cfg.y_max = cy + hy;
    g_app.dirty_graph = true;
    poi_compute_for_active();
}

__attribute__((noinline))
static void handle_graph_event(InputEvent ev) {
    float dx = (g_app.cfg.x_max - g_app.cfg.x_min) * 0.12f;
    float dy = (g_app.cfg.y_max - g_app.cfg.y_min) * 0.12f;
    if (ev.kind == ACT_LEFT || ev.kind == ACT_RIGHT || ev.kind == ACT_UP || ev.kind == ACT_DOWN) {
        InputActionKind k = ev.kind;
        for (;;) {
            if (k == ACT_LEFT)       { g_app.cfg.x_min -= dx; g_app.cfg.x_max -= dx; }
            else if (k == ACT_RIGHT) { g_app.cfg.x_min += dx; g_app.cfg.x_max += dx; }
            else if (k == ACT_UP)    { g_app.cfg.y_min += dy; g_app.cfg.y_max += dy; }
            else                     { g_app.cfg.y_min -= dy; g_app.cfg.y_max -= dy; }
            InputActionKind nk = input_peek_kind();
            if (nk != ACT_LEFT && nk != ACT_RIGHT && nk != ACT_UP && nk != ACT_DOWN) break;
            k = input_poll().kind;
        }
        g_app.dirty_graph = true;
        g_app.pan_fast = true;
        g_app.pan_timer_start = timer_Get(1);
    } else if (ev.kind == ACT_CHAR && ev.ch == '+') {
        app_zoom_scale(0.8f);
    } else if (ev.kind == ACT_CHAR && ev.ch == '-') {
        app_zoom_scale(1.25f);
    } else if (ev.kind == ACT_KEY_CLEAR) {
        app_reset_viewport();
        poi_compute_for_active();
    }
}

static bool is_traceable(uint8_t idx) {
    if (idx >= g_app.expr_count) return false;
    const Expr *e = &g_app.exprs[idx];
    return e->visible && (e->type == EXPR_EXPLICIT_Y || e->type == EXPR_INEQ_Y);
}

__attribute__((noinline))
static void trace_snap_nearest_poi(bool jump_next) {
    if (g_app.poi_count == 0) return;
    if (jump_next) {
        int8_t best = -1;
        float best_x = 1e30f;
        for (int8_t i = 0; i < (int8_t)g_app.poi_count; i++) {
            if (g_app.pois[i].x > g_app.trace_x + 1e-4f && g_app.pois[i].x < best_x) {
                best_x = g_app.pois[i].x;
                best = i;
            }
        }
        if (best < 0) {
            best = 0;
            for (int8_t i = 1; i < (int8_t)g_app.poi_count; i++) {
                if (g_app.pois[i].x < g_app.pois[best].x) best = i;
            }
        }
        g_app.trace_x = g_app.pois[best].x;
        g_app.trace_y = g_app.pois[best].y;
        g_app.trace_valid = isfinite(g_app.trace_y);
        return;
    }

    int tpx = graph_x_to_px(g_app.trace_x);
    for (uint8_t i = 0; i < g_app.poi_count; i++) {
        if (abs(graph_x_to_px(g_app.pois[i].x) - tpx) <= 6) {
            g_app.trace_x = g_app.pois[i].x;
            g_app.trace_y = g_app.pois[i].y;
            g_app.trace_valid = isfinite(g_app.trace_y);
            return;
        }
    }
}

__attribute__((noinline))
static void start_trace_mode(void) {
    uint8_t chosen = g_app.active_expr;
    if (!is_traceable(chosen)) {
        chosen = MAX_EXPRS;
        for (uint8_t i = 0; i < g_app.expr_count; i++) {
            if (is_traceable(i)) { chosen = i; break; }
        }
    }
    if (chosen >= MAX_EXPRS) return;

    g_app.trace_expr = chosen;
    g_app.focus = FOCUS_TRACE;
    poi_compute_for_active();
    if (g_app.poi_count > 0) {
        g_app.trace_x = g_app.pois[0].x;
        g_app.trace_y = g_app.pois[0].y;
    } else {
        g_app.trace_x = 0.5f * (g_app.cfg.x_min + g_app.cfg.x_max);
        g_app.trace_y = eval_expr_at(&g_app.exprs[chosen], g_app.trace_x);
    }
    g_app.trace_valid = isfinite(g_app.trace_y);
    g_app.dirty_graph = true;
}

__attribute__((noinline))
static void handle_trace_event(InputEvent ev) {
    float step = (g_app.cfg.x_max - g_app.cfg.x_min) / (float)graph_w() * 2.0f;
    if (ev.kind == ACT_LEFT || ev.kind == ACT_RIGHT) {
        g_app.trace_x += (ev.kind == ACT_RIGHT) ? step : -step;
        if (g_app.trace_x < g_app.cfg.x_min) g_app.trace_x = g_app.cfg.x_min;
        if (g_app.trace_x > g_app.cfg.x_max) g_app.trace_x = g_app.cfg.x_max;
        g_app.trace_y = eval_expr_at(&g_app.exprs[g_app.trace_expr], g_app.trace_x);
        g_app.trace_valid = isfinite(g_app.trace_y);
        trace_snap_nearest_poi(false);
        g_app.dirty_graph = true;
    } else if (ev.kind == ACT_KEY_ENTER) {
        trace_snap_nearest_poi(true);
        g_app.dirty_graph = true;
    } else if (ev.kind == ACT_UP || ev.kind == ACT_DOWN) {
        for (uint8_t off = 1; off < g_app.expr_count; off++) {
            uint8_t cand = (ev.kind == ACT_DOWN)
                ? (uint8_t)((g_app.trace_expr + off) % g_app.expr_count)
                : (uint8_t)((g_app.trace_expr + g_app.expr_count - off) % g_app.expr_count);
            if (is_traceable(cand)) {
                g_app.trace_expr = cand;
                g_app.active_expr = cand;
                poi_compute_for_active();
                g_app.trace_y = eval_expr_at(&g_app.exprs[cand], g_app.trace_x);
                g_app.trace_valid = isfinite(g_app.trace_y);
                g_app.dirty_graph = true;
                break;
            }
        }
    } else if (ev.kind == ACT_KEY_CLEAR) {
        g_app.focus = FOCUS_GRAPH;
        g_app.dirty_graph = true;
    }
}

static bool tick_sliders(void) {
    bool changed = false;
    for (int i = 0; i < g_app.expr_count; i++) {
        Expr *e = &g_app.exprs[i];
        if (e->type == EXPR_SLIDER && e->slider_playing) {
            e->slider_val += (float)e->slider_dir * e->slider_step;
            if (e->slider_val >= e->slider_max) {
                e->slider_val = e->slider_max;
                e->slider_dir = -1;
            } else if (e->slider_val <= e->slider_min) {
                e->slider_val = e->slider_min;
                e->slider_dir = 1;
            }
            sync_slider_text(e);
            changed = true;
        }
    }
    return changed;
}

static void init_app(void) {
    memset(&g_app, 0, sizeof(g_app));
    g_app.running = true;
    g_app.focus = FOCUS_LIST;
    g_app.prev_focus = FOCUS_LIST;
    g_app.active_poi = -1;

    /* Pure Ohio Test Mode defaults */
    g_app.cfg.show_grid = true;
    g_app.cfg.show_minor = true;
    g_app.cfg.show_axis_nums = true;
    g_app.cfg.show_arrows = false;
    g_app.cfg.reverse_contrast = false;
    g_app.cfg.angle_degrees = true;
    g_app.cfg.x_step = 0.0f;
    g_app.cfg.y_step = 0.0f;
    app_reset_viewport();

    g_app.expr_count = 1;
    reset_expr_slot(&g_app.exprs[0], 0);
    g_app.next_color = 1;
    g_app.dirty_graph = true;
    g_app.dirty_sidebar = true;
}

__attribute__((noinline))
static void copy_from_screen(int x, int y, int w, int h) {
    gfx_CopyRectangle(gfx_screen, gfx_buffer, x, y, x, y, w, h);
}

__attribute__((noinline))
static void render_frame(void) {
    static AppFocus prev_popup_focus = FOCUS_LIST;
    bool cur_popup = (g_app.focus >= FOCUS_POPUP_ADD);
    bool same_popup = cur_popup && (g_app.focus == prev_popup_focus);
    bool popup_changed_bg = (prev_popup_focus >= FOCUS_POPUP_ADD) && (g_app.focus != prev_popup_focus);

    gfx_Wait();
    if (!g_app.dirty_graph && !g_app.dirty_sidebar && !popup_changed_bg && (same_popup || !cur_popup)) {
        gfx_BlitScreen();
        if (cur_popup) ui_popups_draw();
        ui_chrome_draw_header();
        prev_popup_focus = g_app.focus;
        gfx_SwapDraw();
        return;
    }

    if (g_app.dirty_graph || popup_changed_bg) {
        ui_graph_draw();
        g_app.dirty_graph = false;
    } else {
        copy_from_screen(graph_x0(), graph_y0(), graph_w(), graph_h());
    }
    ui_chrome_draw_graph_buttons();
    if (g_app.dirty_sidebar || popup_changed_bg || g_app.sidebar_collapsed) {
        ui_chrome_draw_sidebar();
        g_app.dirty_sidebar = false;
    } else {
        copy_from_screen(0, HEADER_H, SIDEBAR_W, SCREEN_H - HEADER_H);
    }
    ui_chrome_draw_header();
    ui_popups_draw();
    prev_popup_focus = g_app.focus;
    gfx_SwapDraw();
}

int main(void) {
    init_app();

    gfx_Begin();
    palette_apply(g_app.cfg.reverse_contrast);
    gfx_SetTransparentColor(COL_TRANSPARENT);
    gfx_SetDrawBuffer();

    timer_Enable(1, TIMER_32K, TIMER_NOINT, TIMER_UP);
    input_init();
    input_wait_release();

    render_frame();

    static uint8_t prev_mod = 0;

    while (g_app.running) {
        InputEvent ev = input_poll();
        bool need_redraw = false;

        uint8_t cur_mod = (g_input.second_lock ? 1 : 0) | (g_input.alpha_lock ? 2 : 0);
        if (cur_mod != prev_mod) {
            prev_mod = cur_mod;
            need_redraw = true;
        }

        if (tick_sliders()) {
            need_redraw = true;
        }

        if (g_app.pan_fast && !input_dpad_held() &&
            (uint32_t)(timer_Get(1) - g_app.pan_timer_start) > 6000u) {
            g_app.pan_fast = false;
            g_app.dirty_graph = true;
            poi_compute_for_active();
            need_redraw = true;
        }

        if (ev.kind == ACT_NONE) {
            if (need_redraw) render_frame();
            continue;
        }
        if (ev.kind == ACT_QUIT) {
            g_app.running = false;
            break;
        }

        if (ui_popups_handle_event(ev)) {
            render_frame();
            continue;
        }

        if (g_app.focus != FOCUS_GRAPH && g_app.focus != FOCUS_TRACE) {
            g_app.dirty_sidebar = true;
        } else if (ev.kind == ACT_KEY_YEQ || ev.kind == ACT_KEY_GRAPH ||
                   ev.kind == ACT_KEY_MODE || ev.kind == ACT_KEY_WINDOW ||
                   ev.kind == ACT_KEY_ZOOM || ev.kind == ACT_KEY_MATH ||
                   ev.kind == ACT_KEY_VARS) {
            g_app.dirty_sidebar = true;
        }

        if (ev.kind == ACT_KEY_MODE) {
            g_app.prev_focus = g_app.focus;
            g_app.focus = FOCUS_POPUP_HELP;
        } else if (ev.kind == ACT_KEY_WINDOW) {
            g_app.prev_focus = g_app.focus;
            g_app.popup_sel = 0;
            g_app.wrench_editing = false;
            g_app.focus = FOCUS_POPUP_WRENCH;
        } else if (ev.kind == ACT_KEY_ZOOM) {
            g_app.prev_focus = g_app.focus;
            g_app.popup_sel = 0;
            g_app.focus = FOCUS_POPUP_ZOOM;
        } else if (ev.kind == ACT_KEY_MATH) {
            g_app.prev_focus = g_app.focus;
            g_app.popup_tab = 0;
            g_app.popup_sel = 0;
            g_app.focus = FOCUS_POPUP_FUNCS;
        } else if (ev.kind == ACT_KEY_VARS) {
            g_app.prev_focus = g_app.focus;
            g_app.popup_tab = 0;
            g_app.popup_sel = 0;
            g_app.focus = FOCUS_POPUP_KEYPAD;
        } else if (ev.kind == ACT_KEY_TRACE) {
            start_trace_mode();
        } else if (ev.kind == ACT_KEY_UNDO) {
            app_undo();
        } else if (ev.kind == ACT_KEY_REDO) {
            app_redo();
        } else if (ev.kind == ACT_KEY_GRAPH) {
            if (g_app.focus == FOCUS_GRAPH) {
                g_app.sidebar_collapsed = !g_app.sidebar_collapsed;
                g_app.dirty_graph = true;
            } else {
                g_app.focus = FOCUS_GRAPH;
                g_app.dirty_graph = true;
            }
        } else if (ev.kind == ACT_KEY_YEQ) {
            g_app.sidebar_collapsed = false;
            g_app.dirty_graph = true;
            g_app.focus = g_app.exprs[g_app.active_expr].is_table ? FOCUS_TABLE : FOCUS_LIST;
            poi_compute_for_active();
        } else if (g_app.focus == FOCUS_TOOLBAR) {
            handle_toolbar_event(ev);
        } else if (g_app.focus == FOCUS_LIST) {
            handle_list_event(ev);
        } else if (g_app.focus == FOCUS_SLIDER) {
            handle_slider_event(ev);
        } else if (g_app.focus == FOCUS_TABLE) {
            handle_table_event(ev);
        } else if (g_app.focus == FOCUS_GRAPH) {
            handle_graph_event(ev);
        } else if (g_app.focus == FOCUS_TRACE) {
            handle_trace_event(ev);
        }

        render_frame();
    }

    timer_Disable(1);
    gfx_End();
    return 0;
}
