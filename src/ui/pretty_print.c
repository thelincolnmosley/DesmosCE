#include "pretty_print.h"
#include "font.h"
#include "../app.h"
#include <ctype.h>
#include <graphx.h>
#include <string.h>

static const char k_upright_funcs[] =
    "arcsin\0arccos\0arctan\0nthRoot\0floor\0round\0asin\0acos\0atan\0"
    "sinh\0cosh\0tanh\0sqrt\0ceil\0sign\0sin\0cos\0tan\0exp\0log\0abs\0"
    "mod\0gcd\0lcm\0nPr\0nCr\0ln";

static int match_upright_func(const char *s) {
    for (const char *f = k_upright_funcs; *f; ) {
        size_t fl = strlen(f);
        if (strncmp(s, f, fl) == 0 && !isalpha((unsigned char)s[fl])) {
            return (int)fl;
        }
        f += fl + 1;
    }
    return 0;
}

typedef struct {
    int pen_x;
    int base_y;
    uint8_t color;
    uint8_t cursor;
    bool draw_cursor;
    bool dry_run;
    int cursor_px;
    bool cursor_found;
} PPState;

__attribute__((noinline))
static void check_cursor(PPState *st, uint8_t idx, int y_off, int h) {
    if (idx == st->cursor && !st->cursor_found) {
        st->cursor_px = st->pen_x;
        st->cursor_found = true;
        if (!st->dry_run && st->draw_cursor) {
            gfx_SetColor(COL_FOCUS_BLUE);
            gfx_VertLine(st->pen_x, st->base_y + y_off - 1, h);
        }
    }
}

__attribute__((noinline))
static void emit_glyph(PPState *st, uint8_t code, int y_off, bool italic) {
    if (st->dry_run) {
        char tmp[2] = { (char)code, '\0' };
        if (code < 0x80) {
            st->pen_x += font_str_width(tmp, italic) + 1;
        } else {
            st->pen_x += 6;
        }
    } else {
        st->pen_x += font_draw_glyph(code, st->pen_x, st->base_y + y_off, st->color, italic);
    }
}

__attribute__((noinline))
static void emit_sup_char(PPState *st, char ch, int y_off) {
    if (st->dry_run) {
        char tmp[2] = { ch, '\0' };
        st->pen_x += font6_str_width(tmp) + 1;
    } else {
        st->pen_x += font6_draw_char(ch, st->pen_x, st->base_y + y_off, st->color);
    }
}

__attribute__((noinline))
static uint8_t find_matching_paren(const char *s, uint8_t open_idx, uint8_t len) {
    char open_ch = s[open_idx];
    char close_ch = (open_ch == '{') ? '}' : ')';
    int depth = 1;
    for (uint8_t i = open_idx + 1; i < len; i++) {
        if (s[i] == open_ch) depth++;
        else if (s[i] == close_ch) {
            depth--;
            if (depth == 0) return i;
        }
    }
    return len;
}

__attribute__((noinline))
static uint8_t scan_atom_end(const char *s, uint8_t i, uint8_t end, uint8_t len) {
    if (i >= end) return i;
    uint8_t p = i;
    if (s[p] == '(' || s[p] == '{') {
        uint8_t cl = find_matching_paren(s, p, len);
        p = (cl < end) ? (cl + 1) : end;
    } else if (s[p] == '|') {
        p++;
        while (p < end && s[p] != '|') p++;
        if (p < end && s[p] == '|') p++;
    } else if (isdigit((unsigned char)s[p]) || s[p] == '.') {
        while (p < end && (isdigit((unsigned char)s[p]) || s[p] == '.')) p++;
    } else if (isalpha((unsigned char)s[p])) {
        int fl = match_upright_func(&s[p]);
        if (fl > 0 && p + fl < end && s[p + fl] == '(') {
            uint8_t cl = find_matching_paren(s, (uint8_t)(p + fl), len);
            p = (cl < end) ? (cl + 1) : end;
        } else if (p + 2 <= end && s[p] == 'p' && s[p + 1] == 'i' &&
                   (p + 2 >= len || !isalpha((unsigned char)s[p + 2]))) {
            p += 2;
        } else {
            p++;
        }
    } else {
        return i;
    }

    if (p < end && s[p] == '^') {
        p++;
        if (p < end && (s[p] == '(' || s[p] == '{')) {
            uint8_t cl = find_matching_paren(s, p, len);
            p = (cl < end) ? (cl + 1) : end;
        } else {
            if (p < end && s[p] == '-') p++;
            if (p < end && isdigit((unsigned char)s[p])) {
                while (p < end && isdigit((unsigned char)s[p])) p++;
            } else if (p < end && isalpha((unsigned char)s[p])) {
                p++;
            }
        }
    }
    return p;
}

__attribute__((noinline))
static void render_span(PPState *st, const char *s, uint8_t start, uint8_t end, uint8_t len, bool sup, int y_off) {
    uint8_t i = start;
    const int cur_h = sup ? 8 : 10;

    while (i < end) {
        /* Check for Desmos stacked fraction atom / atom on main baseline */
        if (!sup) {
            uint8_t ae = (s[i] == '/') ? i : scan_atom_end(s, i, end, len);
            if ((ae > i && ae < end && s[ae] == '/') || s[i] == '/') {
                uint8_t ns = i, ne = ae;
                bool n_wrapped = (ne > ns + 1 && s[ns] == '{' && s[ne - 1] == '}' &&
                                  find_matching_paren(s, ns, len) == ne - 1);
                uint8_t nis = n_wrapped ? (ns + 1) : ns;
                uint8_t nie = n_wrapped ? (ne - 1) : ne;

                uint8_t ds = ae + 1;
                uint8_t de = (ds < end) ? scan_atom_end(s, ds, end, len) : ds;
                bool d_wrapped = (de > ds + 1 && s[ds] == '{' && s[de - 1] == '}' &&
                                  find_matching_paren(s, ds, len) == de - 1);
                uint8_t dis = d_wrapped ? (ds + 1) : ds;
                uint8_t die = d_wrapped ? (de - 1) : de;

                static PPState s_m;
                s_m = *st;
                s_m.dry_run = true;
                s_m.pen_x = 0;
                s_m.cursor_found = true;
                render_span(&s_m, s, nis, nie, len, true, 0);
                int nw = s_m.pen_x;

                s_m.pen_x = 0;
                render_span(&s_m, s, dis, die, len, true, 0);
                int dw = s_m.pen_x;

                int fw = (nw > dw) ? nw : dw;
                if (fw < 6) fw = 6;
                fw += 2;

                int start_x = st->pen_x;

                /* Numerator */
                st->pen_x = start_x + (fw - nw) / 2;
                if (n_wrapped) check_cursor(st, ns, y_off - 3, 8);
                render_span(st, s, nis, nie, len, true, y_off - 3);
                check_cursor(st, nie, y_off - 3, 8);
                if (n_wrapped) check_cursor(st, ne, y_off - 3, 8);

                /* Horizontal fraction bar */
                if (!st->dry_run) {
                    gfx_SetColor(st->color);
                    gfx_HorizLine(start_x, st->base_y + y_off + 4, fw);
                }

                /* Denominator */
                st->pen_x = start_x + (fw - dw) / 2;
                if (d_wrapped) check_cursor(st, ds, y_off + 6, 8);
                render_span(st, s, dis, die, len, true, y_off + 6);
                check_cursor(st, die, y_off + 6, 8);

                st->pen_x = start_x + fw + 1;
                i = de;
                continue;
            }
        }

        check_cursor(st, i, y_off, cur_h);

        /* Internal fraction slot delimiters should not draw literally */
        if (s[i] == '{' || s[i] == '}') {
            i++;
            continue;
        }

        /* sqrt(...) -> crisp radical + vinculum overbar */
        if (!sup && i + 5 <= end && strncmp(&s[i], "sqrt(", 5) == 0 &&
            !(st->cursor > i && st->cursor < i + 5)) {
            uint8_t close = find_matching_paren(s, i + 4, len);
            if (close > end) close = end;
            emit_glyph(st, GLYPH_SQRT, y_off, false);
            int bar_x0 = st->pen_x - 1;
            render_span(st, s, i + 5, close, len, false, y_off);
            int bar_x1 = st->pen_x;
            if (close < end && s[close] == ')') {
                check_cursor(st, close, y_off, cur_h);
                i = close + 1;
            } else {
                i = close;
            }
            if (!st->dry_run && bar_x1 > bar_x0) {
                gfx_SetColor(st->color);
                gfx_HorizLine(bar_x0, st->base_y + y_off - 1, bar_x1 - bar_x0);
            }
            continue;
        }

        /* Superscript ^ */
        if (!sup && s[i] == '^') {
            if (i + 1 >= end) {
                if (!st->dry_run) {
                    font6_draw_char('^', st->pen_x, st->base_y + y_off - 2, st->color);
                }
                st->pen_x += 5;
                check_cursor(st, i + 1, y_off - 3, 8);
                i++;
                continue;
            }
            if (s[i + 1] == '(' && !(st->cursor == i + 1)) {
                uint8_t close = find_matching_paren(s, i + 1, len);
                if (close > end) close = end;
                render_span(st, s, i + 2, close, len, true, y_off - 3);
                if (close < end && s[close] == ')') {
                    check_cursor(st, close, y_off - 3, 8);
                    i = close + 1;
                } else {
                    i = close;
                }
                continue;
            }
            uint8_t es = (i + 1 < end && s[i + 1] == '-') ? (i + 2) : (i + 1);
            uint8_t e_end = scan_atom_end(s, es, end, len);
            if (e_end > es) {
                render_span(st, s, i + 1, e_end, len, true, y_off - 3);
                i = e_end;
                continue;
            }
        }

        /* pi */
        if (i + 2 <= end && s[i] == 'p' && s[i + 1] == 'i' &&
            (i == 0 || !isalpha((unsigned char)s[i - 1])) &&
            (i + 2 >= len || !isalpha((unsigned char)s[i + 2]))) {
            if (sup) {
                emit_sup_char(st, 'p', y_off);
                emit_sup_char(st, 'i', y_off);
            } else {
                emit_glyph(st, GLYPH_PI, y_off, false);
            }
            if (st->cursor == i + 1 && !st->cursor_found) {
                st->cursor_px = st->pen_x;
                st->cursor_found = true;
            }
            i += 2;
            continue;
        }

        /* <= and >= */
        if (!sup && i + 2 <= end && s[i] == '<' && s[i + 1] == '=') {
            emit_glyph(st, GLYPH_LE, y_off, false);
            i += 2;
            continue;
        }
        if (!sup && i + 2 <= end && s[i] == '>' && s[i + 1] == '=') {
            emit_glyph(st, GLYPH_GE, y_off, false);
            i += 2;
            continue;
        }

        /* Upright function names */
        if (!sup && isalpha((unsigned char)s[i]) && (i == 0 || !isalpha((unsigned char)s[i - 1]))) {
            int fl = match_upright_func(&s[i]);
            if (fl > 0 && i + fl <= end) {
                for (int k = 0; k < fl; k++) {
                    if (k > 0) check_cursor(st, i + k, y_off, cur_h);
                    emit_glyph(st, (uint8_t)s[i + k], y_off, false);
                }
                i += fl;
                continue;
            }
        }

        char c = s[i];
        if (sup) {
            emit_sup_char(st, c, y_off);
        } else if (c == '*') {
            emit_glyph(st, GLYPH_MUL, y_off, false);
        } else if (c == '-' && (i == 0 || s[i - 1] == '(' || s[i - 1] == '=')) {
            emit_glyph(st, GLYPH_MINUS, y_off, false);
        } else {
            bool italic = (c >= 'a' && c <= 'z');
            emit_glyph(st, (uint8_t)c, y_off, italic);
        }
        i++;
    }
}

int pretty_measure_cursor(const char *text, uint8_t len, uint8_t cursor) {
    PPState st;
    memset(&st, 0, sizeof(st));
    st.pen_x = 0;
    st.cursor = cursor;
    st.dry_run = true;
    render_span(&st, text, 0, len, len, false, 0);
    check_cursor(&st, len, 0, 10);
    return st.cursor_found ? st.cursor_px : st.pen_x;
}

int pretty_draw_expr(const char *text, uint8_t len, uint8_t cursor,
                     bool draw_cursor, int x, int y,
                     int clip_x, int clip_y, int clip_w, int clip_h,
                     uint8_t color, int *out_cursor_x) {
    gfx_SetClipRegion(clip_x, clip_y, clip_x + clip_w, clip_y + clip_h);
    PPState st;
    memset(&st, 0, sizeof(st));
    st.pen_x = x;
    st.base_y = y;
    st.color = color;
    st.cursor = cursor;
    st.draw_cursor = draw_cursor;
    st.dry_run = false;

    render_span(&st, text, 0, len, len, false, 0);
    check_cursor(&st, len, 0, 10);

    /* Ghost closing ')' for unclosed '(' (excluding sqrt radical '(') */
    int open_parens = 0;
    for (uint8_t k = 0; k < len; k++) {
        if (text[k] == '(') {
            bool is_sqrt_rad = (k >= 4 && strncmp(&text[k - 4], "sqrt", 4) == 0 &&
                                !(cursor > k - 4 && cursor <= k));
            if (!is_sqrt_rad) open_parens++;
        } else if (text[k] == ')' && open_parens > 0) {
            open_parens--;
        }
    }
    for (int g = 0; g < open_parens && g < 4; g++) {
        st.pen_x += font_draw_glyph(')', st.pen_x, y, COL_MUTED, false);
    }

    if (out_cursor_x) *out_cursor_x = st.cursor_px;
    gfx_SetClipRegion(0, 0, SCREEN_W, SCREEN_H);
    return st.pen_x - x;
}
