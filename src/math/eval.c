#include "eval.h"
#include "parser.h"
#include <math.h>
#include <string.h>

#define DEG_TO_RAD 0.0174532925f
#define RAD_TO_DEG 57.2957795f

static float lookup_slider(char name) {
    for (int i = 0; i < g_app.expr_count; i++) {
        if (g_app.exprs[i].type == EXPR_SLIDER && g_app.exprs[i].slider_var == name) {
            return g_app.exprs[i].slider_val;
        }
    }
    return NAN;
}

static const Expr *lookup_user_func(char name) {
    for (int i = 0; i < g_app.expr_count; i++) {
        if (g_app.exprs[i].type == EXPR_FUNC_DEF && g_app.exprs[i].func_name == name) {
            return &g_app.exprs[i];
        }
    }
    return NULL;
}

static long igcd(long a, long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        long t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static float calc_npr(long n, long r) {
    if (n < 0 || r < 0 || r > n || n > 34) return NAN;
    float res = 1.0f;
    for (long i = 0; i < r; i++) res *= (float)(n - i);
    return res;
}

static float calc_ncr(long n, long r) {
    if (n < 0 || r < 0 || r > n || n > 34) return NAN;
    if (r > n - r) r = n - r;
    float res = 1.0f;
    for (long i = 1; i <= r; i++) {
        res = res * (float)(n - r + i) / (float)i;
    }
    return roundf(res);
}

static float s_vm_stk[5][24];

__attribute__((noinline))
float eval_bytecode(const Op *ops, uint8_t count, float x_val, uint8_t depth) {
    if (depth >= 5) return NAN;
    float *stk = s_vm_stk[depth];
    int sp = 0;
    const bool deg = g_app.cfg.angle_degrees;

    for (uint8_t i = 0; i < count; i++) {
        const Op *o = &ops[i];
        uint8_t code = o->code;
        if (code <= OP_VAR_SLIDER) {
            if (sp >= 24) return NAN;
            if (code == OP_NUM) stk[sp++] = o->num;
            else if (code == OP_VAR_X) stk[sp++] = x_val;
            else stk[sp++] = lookup_slider((char)o->aux);
            continue;
        }
        if (code == OP_NEG || code == OP_ABS) {
            if (sp < 1) return NAN;
            stk[sp - 1] = (code == OP_NEG) ? -stk[sp - 1] : fabsf(stk[sp - 1]);
            continue;
        }
        if (code == OP_FUNC1) {
            if (sp < 1) return NAN;
            float v = stk[sp - 1];
            switch (o->aux) {
            case F1_SIN:   v = sinf(deg ? v * DEG_TO_RAD : v); break;
            case F1_COS:   v = cosf(deg ? v * DEG_TO_RAD : v); break;
            case F1_TAN: {
                float a = deg ? v * DEG_TO_RAD : v;
                float c = cosf(a);
                v = (fabsf(c) < 1e-6f) ? NAN : (sinf(a) / c);
                break;
            }
            case F1_ASIN:  v = asinf(v); if (deg) v *= RAD_TO_DEG; break;
            case F1_ACOS:  v = acosf(v); if (deg) v *= RAD_TO_DEG; break;
            case F1_ATAN:  v = atanf(v); if (deg) v *= RAD_TO_DEG; break;
            case F1_SINH: { float ep = expf(v); v = 0.5f * (ep - 1.0f / ep); break; }
            case F1_COSH: { float ep = expf(v); v = 0.5f * (ep + 1.0f / ep); break; }
            case F1_TANH: {
                if (v > 10.0f) v = 1.0f;
                else if (v < -10.0f) v = -1.0f;
                else { float e2 = expf(2.0f * v); v = (e2 - 1.0f) / (e2 + 1.0f); }
                break;
            }
            case F1_EXP:   v = expf(v); break;
            case F1_LN:    v = (v <= 0.0f) ? NAN : logf(v); break;
            case F1_LOG:   v = (v <= 0.0f) ? NAN : (logf(v) * 0.43429448f); break;
            case F1_SQRT:  v = (v < 0.0f) ? NAN : sqrtf(v); break;
            case F1_CEIL:  v = ceilf(v); break;
            case F1_FLOOR: v = floorf(v); break;
            case F1_ROUND: v = roundf(v); break;
            case F1_SIGN:  v = (v > 0.0f) ? 1.0f : ((v < 0.0f) ? -1.0f : 0.0f); break;
            default: v = NAN; break;
            }
            stk[sp - 1] = v;
            continue;
        }
        if (code == OP_CALL_USER) {
            if (sp < 1 || depth >= 4) return NAN;
            const Expr *fn = lookup_user_func((char)o->aux);
            if (!fn || fn->op_count == 0) return NAN;
            stk[sp - 1] = eval_bytecode(fn->ops, fn->op_count, stk[sp - 1], depth + 1);
            continue;
        }

        /* Binary ops: OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_POW, OP_FUNC2 */
        if (sp < 2) return NAN;
        float a = stk[sp - 2], b = stk[sp - 1];
        sp--;
        if (code == OP_ADD) a += b;
        else if (code == OP_SUB) a -= b;
        else if (code == OP_MUL) a *= b;
        else if (code == OP_DIV) a = (b == 0.0f) ? NAN : (a / b);
        else if (code == OP_POW) {
            if (b == 2.0f) a = a * a;
            else if (b == 3.0f) a = a * a * a;
            else if (b == 1.0f) { }
            else if (b == 0.0f) a = 1.0f;
            else if (b == -1.0f) a = (a == 0.0f) ? NAN : (1.0f / a);
            else if (b == 0.5f) a = (a < 0.0f) ? NAN : sqrtf(a);
            else if (a < 0.0f && fabsf(b - roundf(b)) < 1e-6f) {
                long ie = (long)roundf(b);
                float res = powf(-a, (float)ie);
                a = (ie & 1) ? -res : res;
            } else {
                a = powf(a, b);
            }
        } else if (code == OP_FUNC2) {
            switch (o->aux) {
            case F2_NTHROOT:
                if (a == 0.0f) a = NAN;
                else if (b < 0.0f && fabsf(a - roundf(a)) < 1e-6f && ((long)roundf(a) & 1)) a = -powf(-b, 1.0f / a);
                else a = (b < 0.0f) ? NAN : powf(b, 1.0f / a);
                break;
            case F2_MOD: a = (b == 0.0f) ? NAN : fmodf(a, b); break;
            case F2_GCD: a = (float)igcd((long)roundf(a), (long)roundf(b)); break;
            case F2_LCM: {
                long ia = (long)roundf(a), ib = (long)roundf(b);
                long g = igcd(ia, ib);
                a = (g == 0) ? 0.0f : fabsf((float)((ia / g) * ib));
                break;
            }
            case F2_NPR: a = calc_npr((long)roundf(a), (long)roundf(b)); break;
            case F2_NCR: a = calc_ncr((long)roundf(a), (long)roundf(b)); break;
            default: a = NAN; break;
            }
        } else {
            return NAN;
        }
        stk[sp - 1] = a;
    }
    return (sp == 1) ? stk[0] : NAN;
}

float eval_expr_at(const Expr *e, float x_val) {
    if (!e || e->op_count == 0) return NAN;
    return eval_bytecode(e->ops, e->op_count, x_val, 0);
}

__attribute__((noinline))
bool eval_float_to_frac(float v, int32_t *out_num, int32_t *out_den) {
    if (!isfinite(v) || fabsf(v) > 1e5f) return false;
    if (fabsf(v - roundf(v)) < 1e-5f) return false; /* Already integer */

    int sign = (v < 0.0f) ? -1 : 1;
    float av = fabsf(v);
    int32_t h1 = 1, h0 = 0;
    int32_t k1 = 0, k0 = 1;
    float x = av;

    for (int iter = 0; iter < 16; iter++) {
        int32_t a = (int32_t)floorf(x);
        int32_t h2 = a * h1 + h0;
        int32_t k2 = a * k1 + k0;
        if (k2 > 1000 || k2 <= 0) break;
        h0 = h1; h1 = h2;
        k0 = k1; k1 = k2;
        float approx = (float)h1 / (float)k1;
        if (fabsf(av - approx) < 1e-5f && k1 > 1) {
            *out_num = sign * h1;
            *out_den = k1;
            return true;
        }
        float rem = x - (float)a;
        if (rem < 1e-6f) break;
        x = 1.0f / rem;
    }
    return false;
}

void fmt_int(long v, char *out, size_t cap) {
    if (cap == 0) return;
    char tmp[16];
    size_t n = 0;
    bool neg = (v < 0);
    unsigned long uv = neg ? (unsigned long)(-v) : (unsigned long)v;
    do {
        tmp[n++] = (char)('0' + (uv % 10));
        uv /= 10;
    } while (uv > 0 && n < sizeof(tmp));
    size_t pos = 0;
    if (neg && pos + 1 < cap) out[pos++] = '-';
    while (n > 0 && pos + 1 < cap) out[pos++] = tmp[--n];
    out[pos] = '\0';
}

void fmt_str2(const char *a, const char *b, char *out, size_t cap) {
    if (cap == 0) return;
    size_t pos = 0;
    while (a && *a && pos + 1 < cap) out[pos++] = *a++;
    while (b && *b && pos + 1 < cap) out[pos++] = *b++;
    out[pos] = '\0';
}

void fmt_frac(long num, long den, char *out, size_t cap) {
    char nb[14], db[14], tmp[28];
    fmt_int(num, nb, sizeof(nb));
    fmt_int(den, db, sizeof(db));
    fmt_str2(nb, "/", tmp, sizeof(tmp));
    fmt_str2(tmp, db, out, cap);
}

__attribute__((noinline))
void eval_format_num(float v, char *out, size_t cap, int max_dec) {
    if (cap == 0) return;
    if (!isfinite(v)) {
        fmt_str2("undef", "", out, cap);
        return;
    }
    if (fabsf(v) < 1e-5f) v = 0.0f;

    bool neg = (v < 0.0f);
    float av = neg ? -v : v;

    if (av >= 1000000.0f || (av > 0.0f && av < 0.0005f)) {
        int exp10 = 0;
        while (av >= 10.0f) { av *= 0.1f; exp10++; }
        while (av < 1.0f && av > 0.0f) { av *= 10.0f; exp10--; }
        char mb[12], eb[8];
        eval_format_num(neg ? -av : av, mb, sizeof(mb), 2);
        fmt_int(exp10, eb, sizeof(eb));
        char tmp[16];
        fmt_str2(mb, "e", tmp, sizeof(tmp));
        fmt_str2(tmp, eb, out, cap);
        return;
    }

    if (max_dec < 0) max_dec = 0;
    if (max_dec > 5) max_dec = 5;

    float scale = 1.0f;
    for (int i = 0; i < max_dec; i++) scale *= 10.0f;

    unsigned long scaled = (unsigned long)(av * scale + 0.5f);
    unsigned long iscale = (unsigned long)scale;
    unsigned long whole = scaled / iscale;
    unsigned long frac = scaled % iscale;

    char wb[14];
    fmt_int((long)whole, wb, sizeof(wb));
    size_t pos = 0;
    if (neg && (whole > 0 || frac > 0) && pos + 1 < cap) out[pos++] = '-';
    for (size_t i = 0; wb[i] && pos + 1 < cap; i++) out[pos++] = wb[i];

    if (frac > 0 && max_dec > 0 && pos + 2 < cap) {
        out[pos++] = '.';
        char fb[8];
        for (int d = max_dec - 1; d >= 0; d--) {
            fb[d] = (char)('0' + (frac % 10));
            frac /= 10;
        }
        int end = max_dec;
        while (end > 0 && fb[end - 1] == '0') end--;
        for (int d = 0; d < end && pos + 1 < cap; d++) out[pos++] = fb[d];
    }
    out[pos] = '\0';
}

__attribute__((noinline))
float eval_parse_float(const char *s, const char **endp) {
    const char *p = s;
    while (*p == ' ') p++;
    bool neg = false;
    if (*p == '-') { neg = true; p++; }
    else if (*p == '+') { p++; }

    float val = 0.0f;
    bool has_dig = false;
    while (*p >= '0' && *p <= '9') {
        val = val * 10.0f + (float)(*p - '0');
        has_dig = true;
        p++;
    }
    if (*p == '.') {
        p++;
        float place = 0.1f;
        while (*p >= '0' && *p <= '9') {
            val += (float)(*p - '0') * place;
            place *= 0.1f;
            has_dig = true;
            p++;
        }
    }
    if (!has_dig) {
        if (endp) *endp = s;
        return 0.0f;
    }
    if (*p == 'e' || *p == 'E') {
        p++;
        bool eneg = false;
        if (*p == '-') { eneg = true; p++; }
        else if (*p == '+') { p++; }
        int exp10 = 0;
        while (*p >= '0' && *p <= '9') {
            exp10 = exp10 * 10 + (*p - '0');
            p++;
        }
        while (exp10-- > 0) val = eneg ? (val * 0.1f) : (val * 10.0f);
    }
    if (endp) *endp = p;
    return neg ? -val : val;
}
