#include "parser.h"
#include "eval.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *p;
    Op *ops;
    uint8_t count;
    uint8_t cap;
    char param_char;
    bool uses_x;
    bool has_undef;
    char undef_char;
    bool err;
    char err_msg[22];
} ParseCtx;

static void set_err(ParseCtx *ctx, const char *msg) {
    if (!ctx->err) {
        ctx->err = true;
        strncpy(ctx->err_msg, msg, sizeof(ctx->err_msg) - 1);
        ctx->err_msg[sizeof(ctx->err_msg) - 1] = '\0';
    }
}

static void emit(ParseCtx *ctx, uint8_t code, uint8_t aux, float num) {
    if (ctx->err) return;
    if (ctx->count >= ctx->cap) {
        set_err(ctx, "Expr too long");
        return;
    }
    ctx->ops[ctx->count].code = code;
    ctx->ops[ctx->count].aux = aux;
    ctx->ops[ctx->count].num = num;
    ctx->count++;
}

static void skip_ws(ParseCtx *ctx) {
    while (*ctx->p == ' ') ctx->p++;
}

static bool has_slider_var(char name) {
    for (int i = 0; i < g_app.expr_count; i++) {
        if (g_app.exprs[i].type == EXPR_SLIDER && g_app.exprs[i].slider_var == name) {
            return true;
        }
    }
    return false;
}

static bool has_user_func(char name) {
    for (int i = 0; i < g_app.expr_count; i++) {
        if (g_app.exprs[i].type == EXPR_FUNC_DEF && g_app.exprs[i].func_name == name) {
            return true;
        }
    }
    return false;
}

static const struct { const char *name; uint8_t id; } k_f1[] = {
    { "sin",    F1_SIN },
    { "cos",    F1_COS },
    { "tan",    F1_TAN },
    { "asin",   F1_ASIN },
    { "arcsin", F1_ASIN },
    { "acos",   F1_ACOS },
    { "arccos", F1_ACOS },
    { "atan",   F1_ATAN },
    { "arctan", F1_ATAN },
    { "sinh",   F1_SINH },
    { "cosh",   F1_COSH },
    { "tanh",   F1_TANH },
    { "exp",    F1_EXP },
    { "ln",     F1_LN },
    { "log",    F1_LOG },
    { "sqrt",   F1_SQRT },
    { "ceil",   F1_CEIL },
    { "floor",  F1_FLOOR },
    { "round",  F1_ROUND },
    { "sign",   F1_SIGN },
    { "abs",    F1_ABS },
};

static const struct { const char *name; uint8_t id; } k_f2[] = {
    { "nthRoot", F2_NTHROOT },
    { "mod",     F2_MOD },
    { "gcd",     F2_GCD },
    { "lcm",     F2_LCM },
    { "nPr",     F2_NPR },
    { "nCr",     F2_NCR },
};

static const char k_ohio_disabled[] =
    "csc\0sec\0cot\0acsc\0asec\0acot\0"
    "arccsc\0arcsec\0arccot\0csch\0sech\0coth\0"
    "normaldist\0tdist\0chisqdist\0uniformdist\0"
    "binomialdist\0poissondist\0random\0"
    "mad\0cov\0covp\0distance\0midpoint\0ztest\0ttest";

static void parse_expr(ParseCtx *ctx);

__attribute__((noinline))
static void consume_delim(ParseCtx *ctx, char close_ch, const char *err_msg) {
    skip_ws(ctx);
    if (*ctx->p == close_ch) {
        ctx->p++;
    } else if (*ctx->p != '\0' && *ctx->p != '}' && !ctx->err) {
        set_err(ctx, err_msg);
    }
}

static bool next_starts_implicit_factor(ParseCtx *ctx) {
    skip_ws(ctx);
    char c = *ctx->p;
    return isdigit((unsigned char)c) || c == '.' || c == '(' || c == '{' || isalpha((unsigned char)c);
}

__attribute__((noinline))
static void parse_primary(ParseCtx *ctx) {
    skip_ws(ctx);
    if (ctx->err) return;

    char c = *ctx->p;
    if (isdigit((unsigned char)c) || c == '.') {
        const char *endp = NULL;
        float val = eval_parse_float(ctx->p, &endp);
        if (endp == ctx->p) {
            set_err(ctx, "Bad number");
            return;
        }
        ctx->p = endp;
        emit(ctx, OP_NUM, 0, val);
        return;
    }

    if (c == '(') {
        ctx->p++;
        parse_expr(ctx);
        consume_delim(ctx, ')', "Missing )");
        return;
    }

    if (c == '{') {
        ctx->p++;
        parse_expr(ctx);
        skip_ws(ctx);
        if (*ctx->p == '}') ctx->p++;
        else if (*ctx->p != '\0' && !ctx->err) set_err(ctx, "Missing }");
        return;
    }

    if (c == '|') {
        ctx->p++;
        parse_expr(ctx);
        consume_delim(ctx, '|', "Missing |");
        emit(ctx, OP_ABS, 0, 0.0f);
        return;
    }

    if (isalpha((unsigned char)c)) {
        char id[16];
        size_t n = 0;
        while (isalpha((unsigned char)*ctx->p) && n < sizeof(id) - 1) {
            id[n++] = *ctx->p++;
        }
        id[n] = '\0';

        /* Built-in constants */
        if (strcmp(id, "pi") == 0) {
            emit(ctx, OP_NUM, 0, 3.14159265f);
            return;
        }
        if (strcmp(id, "e") == 0) {
            emit(ctx, OP_NUM, 0, 2.71828183f);
            return;
        }

        /* Ohio disabled check */
        for (const char *d = k_ohio_disabled; *d; d += strlen(d) + 1) {
            if (strcmp(id, d) == 0) {
                set_err(ctx, "Disabled in Ohio");
                return;
            }
        }

        /* 1-arg Ohio functions (including abs) */
        for (size_t i = 0; i < sizeof(k_f1) / sizeof(k_f1[0]); i++) {
            if (strcmp(id, k_f1[i].name) == 0) {
                skip_ws(ctx);
                if (*ctx->p != '(') { set_err(ctx, "Expected ("); return; }
                ctx->p++;
                parse_expr(ctx);
                consume_delim(ctx, ')', "Missing )");
                emit(ctx, OP_FUNC1, k_f1[i].id, 0.0f);
                return;
            }
        }

        /* 2-arg Ohio functions */
        for (size_t i = 0; i < sizeof(k_f2) / sizeof(k_f2[0]); i++) {
            if (strcmp(id, k_f2[i].name) == 0) {
                skip_ws(ctx);
                if (*ctx->p != '(') { set_err(ctx, "Expected ("); return; }
                ctx->p++;
                parse_expr(ctx);
                skip_ws(ctx);
                if (*ctx->p != ',') { set_err(ctx, "Expected ,"); return; }
                ctx->p++;
                parse_expr(ctx);
                consume_delim(ctx, ')', "Missing )");
                emit(ctx, OP_FUNC2, k_f2[i].id, 0.0f);
                return;
            }
        }

        /* User-defined function call like f(x+1) */
        if (n == 1 && has_user_func(id[0])) {
            skip_ws(ctx);
            if (*ctx->p == '(') {
                ctx->p++;
                parse_expr(ctx);
                consume_delim(ctx, ')', "Missing )");
                emit(ctx, OP_CALL_USER, (uint8_t)id[0], 0.0f);
                return;
            }
        }

        /* Split multi-letter product like ax or xy into single-letter variables */
        for (size_t i = 0; i < n; i++) {
            char v = id[i];
            if (v == ctx->param_char) {
                ctx->uses_x = true;
                emit(ctx, OP_VAR_X, 0, 0.0f);
            } else {
                if (!has_slider_var(v) && !ctx->has_undef && v != 'x' && v != 'y') {
                    ctx->has_undef = true;
                    ctx->undef_char = v;
                }
                emit(ctx, OP_VAR_SLIDER, (uint8_t)v, 0.0f);
            }
            if (i > 0) {
                emit(ctx, OP_MUL, 0, 0.0f);
            }
        }
        return;
    }

    set_err(ctx, "Syntax error");
}

static void parse_signed(ParseCtx *ctx);

static void parse_power(ParseCtx *ctx) {
    parse_primary(ctx);
    skip_ws(ctx);
    if (!ctx->err && *ctx->p == '^') {
        ctx->p++;
        parse_signed(ctx);
        emit(ctx, OP_POW, 0, 0.0f);
    }
}

static void parse_signed(ParseCtx *ctx) {
    skip_ws(ctx);
    if (ctx->err) return;
    if (*ctx->p == '+') {
        ctx->p++;
        parse_signed(ctx);
    } else if (*ctx->p == '-') {
        ctx->p++;
        parse_signed(ctx);
        emit(ctx, OP_NEG, 0, 0.0f);
    } else {
        parse_power(ctx);
    }
}

static void parse_term(ParseCtx *ctx) {
    parse_signed(ctx);
    while (!ctx->err) {
        skip_ws(ctx);
        if (*ctx->p == '*') {
            ctx->p++;
            parse_signed(ctx);
            emit(ctx, OP_MUL, 0, 0.0f);
        } else if (*ctx->p == '/') {
            ctx->p++;
            parse_signed(ctx);
            emit(ctx, OP_DIV, 0, 0.0f);
        } else if (next_starts_implicit_factor(ctx)) {
            parse_signed(ctx);
            emit(ctx, OP_MUL, 0, 0.0f);
        } else {
            break;
        }
    }
}

static void parse_expr(ParseCtx *ctx) {
    parse_term(ctx);
    while (!ctx->err) {
        skip_ws(ctx);
        if (*ctx->p == '+') {
            ctx->p++;
            parse_term(ctx);
            emit(ctx, OP_ADD, 0, 0.0f);
        } else if (*ctx->p == '-') {
            ctx->p++;
            parse_term(ctx);
            emit(ctx, OP_SUB, 0, 0.0f);
        } else {
            break;
        }
    }
}

static bool compile_slice(const char *str, Op *ops, uint8_t cap, char param_char,
                          uint8_t *out_count, bool *out_uses_x, bool *out_undef,
                          char *out_undef_ch, char *err_msg) {
    ParseCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.p = str;
    ctx.ops = ops;
    ctx.cap = cap;
    ctx.param_char = param_char;
    parse_expr(&ctx);
    skip_ws(&ctx);
    if (!ctx.err && *ctx.p != '\0') {
        set_err(&ctx, "Unexpected text");
    }
    if (ctx.err) {
        strncpy(err_msg, ctx.err_msg, 21);
        err_msg[21] = '\0';
        return false;
    }
    *out_count = ctx.count;
    *out_uses_x = ctx.uses_x;
    *out_undef = ctx.has_undef;
    *out_undef_ch = ctx.undef_char;
    return true;
}

static void trim_copy(const char *src, size_t len, char *dst, size_t cap) {
    while (len > 0 && *src == ' ') { src++; len--; }
    while (len > 0 && src[len - 1] == ' ') len--;
    if (len >= cap) len = cap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

/* Find top-level relational operator outside (), {}, || */
static const char *find_relop(const char *s, IneqOp *op, int *op_len) {
    int pdepth = 0;
    bool in_abs = false;
    for (const char *p = s; *p; p++) {
        if (*p == '(' || *p == '{') pdepth++;
        else if ((*p == ')' || *p == '}') && pdepth > 0) pdepth--;
        else if (*p == '|') in_abs = !in_abs;
        else if (pdepth == 0 && !in_abs) {
            if (p[0] == '<' && p[1] == '=') { *op = INEQ_LE; *op_len = 2; return p; }
            if (p[0] == '>' && p[1] == '=') { *op = INEQ_GE; *op_len = 2; return p; }
            if (p[0] == '<') { *op = INEQ_LT; *op_len = 1; return p; }
            if (p[0] == '>') { *op = INEQ_GT; *op_len = 1; return p; }
            if (p[0] == '=') { *op = INEQ_EQ; *op_len = 1; return p; }
        }
    }
    return NULL;
}

__attribute__((noinline))
static bool lookup_x_def(float *out_val) {
    for (int i = 0; i < g_app.expr_count; i++) {
        const Expr *e = &g_app.exprs[i];
        if (e->type == EXPR_VERTICAL_X && e->eval_valid) {
            *out_val = e->eval_val;
            return true;
        }
    }
    return false;
}

void parser_prescan_all(void) {
    for (int i = 0; i < g_app.expr_count; i++) {
        Expr *e = &g_app.exprs[i];
        if (e->is_table) {
            e->type = EXPR_TABLE;
            continue;
        }
        if (e->len == 0) {
            e->type = EXPR_EMPTY;
            continue;
        }
        IneqOp op;
        int op_len = 0;
        const char *rel = find_relop(e->text, &op, &op_len);
        if (rel && op == INEQ_EQ) {
            char lhs[24];
            trim_copy(e->text, (size_t)(rel - e->text), lhs, sizeof(lhs));
            if (strlen(lhs) == 1 && isalpha((unsigned char)lhs[0]) &&
                lhs[0] != 'y' && lhs[0] != 'e') {
                if (lhs[0] == 'x') {
                    e->type = EXPR_VERTICAL_X;
                } else {
                    /* Tentative slider unless RHS depends on x */
                    e->type = EXPR_SLIDER;
                    e->slider_var = lhs[0];
                }
            } else if (strlen(lhs) == 4 && isalpha((unsigned char)lhs[0]) &&
                       lhs[1] == '(' && isalpha((unsigned char)lhs[2]) && lhs[3] == ')') {
                e->type = EXPR_FUNC_DEF;
                e->func_name = lhs[0];
                e->func_param = lhs[2];
            } else {
                e->type = EXPR_EMPTY;
            }
        } else {
            e->type = EXPR_EMPTY;
        }
    }
}

__attribute__((noinline))
static bool compile_expr_ops(Expr *e, const char *rhs, char param, bool *ux) {
    if (!compile_slice(rhs, e->ops, MAX_OPS, param, &e->op_count, ux,
                       &e->undefined_var, &e->undef_name, e->error_msg)) {
        e->type = EXPR_ERROR;
        return false;
    }
    return true;
}

void parser_compile_expr(Expr *e) {
    e->op_count = 0;
    e->eval_valid = false;
    e->frac_valid = false;
    e->undefined_var = false;
    e->undef_name = 0;
    e->error_msg[0] = '\0';
    e->ineq = INEQ_EQ;

    if (e->is_table) {
        e->type = EXPR_TABLE;
        return;
    }
    if (e->len == 0) {
        e->type = EXPR_EMPTY;
        return;
    }

    IneqOp op = INEQ_EQ;
    int op_len = 0;
    const char *rel = find_relop(e->text, &op, &op_len);

    if (rel) {
        static char lhs[24], rhs[EXPR_TEXT_MAX];
        trim_copy(e->text, (size_t)(rel - e->text), lhs, sizeof(lhs));
        trim_copy(rel + op_len, strlen(rel + op_len), rhs, sizeof(rhs));
        if (rhs[0] == '\0' || lhs[0] == '\0') {
            e->type = EXPR_ERROR;
            strcpy(e->error_msg, "Incomplete eqn");
            return;
        }
        e->ineq = op;

        /* y = f(x) or y < f(x) ... */
        if (strcmp(lhs, "y") == 0) {
            bool ux = false;
            if (!compile_expr_ops(e, rhs, 'x', &ux)) return;
            e->type = (op == INEQ_EQ) ? EXPR_EXPLICIT_Y : EXPR_INEQ_Y;
            return;
        }

        /* x = c or x < c ... */
        if (strcmp(lhs, "x") == 0) {
            bool ux = false;
            if (!compile_expr_ops(e, rhs, 'x', &ux)) return;
            if (ux) {
                e->type = EXPR_ERROR;
                strcpy(e->error_msg, "Implicit x=...");
                return;
            }
            e->type = (op == INEQ_EQ) ? EXPR_VERTICAL_X : EXPR_INEQ_X;
            if (op == INEQ_EQ && !e->undefined_var) {
                e->eval_val = eval_bytecode(e->ops, e->op_count, 0.0f, 0);
                e->eval_valid = isfinite(e->eval_val);
            }
            return;
        }

        /* User function definition: f(x) = ... */
        if (op == INEQ_EQ && strlen(lhs) == 4 && isalpha((unsigned char)lhs[0]) &&
            lhs[1] == '(' && isalpha((unsigned char)lhs[2]) && lhs[3] == ')') {
            e->func_name = lhs[0];
            e->func_param = lhs[2];
            bool ux = false;
            if (!compile_expr_ops(e, rhs, e->func_param, &ux)) return;
            e->type = EXPR_FUNC_DEF;
            return;
        }

        /* Slider: a = const (or uses defined x = c) */
        if (op == INEQ_EQ && strlen(lhs) == 1 && isalpha((unsigned char)lhs[0]) && lhs[0] != 'e') {
            bool ux = false;
            if (!compile_expr_ops(e, rhs, 'x', &ux)) return;
            float xv = 0.0f;
            if (e->undefined_var || (ux && !lookup_x_def(&xv))) {
                e->type = EXPR_ERROR;
                strcpy(e->error_msg, "Invalid slider");
                return;
            }
            float val = eval_bytecode(e->ops, e->op_count, xv, 0);
            if (!isfinite(val)) {
                e->type = EXPR_ERROR;
                strcpy(e->error_msg, "Undefined");
                return;
            }
            e->type = EXPR_SLIDER;
            e->slider_var = lhs[0];
            e->slider_val = val;
            if (e->slider_max <= e->slider_min) {
                e->slider_min = -10.0f;
                e->slider_max = 10.0f;
                e->slider_step = 0.2f;
                e->slider_dir = 1;
            }
            if (val < e->slider_min) e->slider_min = floorf(val - 5.0f);
            if (val > e->slider_max) e->slider_max = ceilf(val + 5.0f);
            return;
        }

        e->type = EXPR_ERROR;
        strcpy(e->error_msg, "Unsupported LHS");
        return;
    }

    /* Check for Point: (expr1, expr2) */
    static char trimmed[EXPR_TEXT_MAX];
    trim_copy(e->text, e->len, trimmed, sizeof(trimmed));
    size_t tlen = strlen(trimmed);
    if (tlen >= 5 && trimmed[0] == '(' && trimmed[tlen - 1] == ')') {
        int depth = 0;
        const char *comma = NULL;
        for (size_t i = 1; i + 1 < tlen; i++) {
            if (trimmed[i] == '(') depth++;
            else if (trimmed[i] == ')') {
                if (depth == 0) { comma = NULL; break; }
                depth--;
            } else if (trimmed[i] == ',' && depth == 0) {
                comma = &trimmed[i];
                break;
            }
        }
        if (comma) {
            static char px_s[EXPR_TEXT_MAX], py_s[EXPR_TEXT_MAX];
            trim_copy(trimmed + 1, (size_t)(comma - (trimmed + 1)), px_s, sizeof(px_s));
            trim_copy(comma + 1, strlen(comma + 1) - 1, py_s, sizeof(py_s));
            static Op ops1[MAX_OPS], ops2[MAX_OPS];
            uint8_t c1 = 0, c2 = 0;
            bool ux1 = false, ux2 = false, ud1 = false, ud2 = false;
            char uc1 = 0, uc2 = 0;
            if (!compile_slice(px_s, ops1, MAX_OPS, 'x', &c1, &ux1, &ud1, &uc1, e->error_msg) ||
                !compile_slice(py_s, ops2, MAX_OPS, 'x', &c2, &ux2, &ud2, &uc2, e->error_msg)) {
                e->type = EXPR_ERROR;
                return;
            }
            float xv = 0.0f;
            if ((ux1 || ux2) && !lookup_x_def(&xv)) {
                e->type = EXPR_ERROR;
                strcpy(e->error_msg, "Point has x");
                return;
            }
            e->eval_val = eval_bytecode(ops1, c1, xv, 0);
            e->eval_val2 = eval_bytecode(ops2, c2, xv, 0);
            e->eval_valid = isfinite(e->eval_val) && isfinite(e->eval_val2);
            e->undefined_var = ud1 || ud2;
            e->undef_name = ud1 ? uc1 : uc2;
            e->type = EXPR_POINT;
            return;
        }
    }

    /* Bare expression: evaluates if x is defined or absent, otherwise graphs y = expr */
    bool ux = false;
    if (!compile_expr_ops(e, trimmed, 'x', &ux)) return;
    float xv = 0.0f;
    if (ux && (e->undefined_var || !lookup_x_def(&xv))) {
        e->type = EXPR_EXPLICIT_Y;
    } else {
        e->type = EXPR_EVAL;
        if (!e->undefined_var) {
            e->eval_val = eval_bytecode(e->ops, e->op_count, xv, 0);
            e->eval_valid = isfinite(e->eval_val);
            if (e->eval_valid) {
                e->frac_valid = eval_float_to_frac(e->eval_val, &e->frac_num, &e->frac_den);
            }
        }
    }
}

void parser_compile_all(void) {
    parser_prescan_all();
    static bool done[MAX_EXPRS];
    memset(done, 0, sizeof(done));
    for (int pass = 0; pass < 3; pass++) {
        for (int i = 0; i < g_app.expr_count; i++) {
            if (done[i]) continue;
            ExprType t = g_app.exprs[i].type;
            bool match = (pass == 0) ? (t == EXPR_SLIDER)
                       : (pass == 1) ? (t == EXPR_VERTICAL_X || t == EXPR_FUNC_DEF)
                                     : true;
            if (match) {
                done[i] = true;
                parser_compile_expr(&g_app.exprs[i]);
            }
        }
    }
    g_app.dirty_graph = true;
}
