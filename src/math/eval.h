#ifndef EVAL_H
#define EVAL_H

#include "../app.h"

/** Evaluate compiled bytecode ops with x = x_val. depth guards user f(x) recursion. */
float eval_bytecode(const Op *ops, uint8_t count, float x_val, uint8_t depth);

/** Evaluate an expression's y value at x_val (for curves and user functions). */
float eval_expr_at(const Expr *e, float x_val);

/** Convert float to rational num/den (den <= 1000) via continued fractions. Returns true if clean non-integer rational. */
bool eval_float_to_frac(float v, int32_t *out_num, int32_t *out_den);

/** Format integer into out. */
void fmt_int(long v, char *out, size_t cap);

/** Format "= num/den" or "num/den" cleanly into out. */
void fmt_frac(long num, long den, char *out, size_t cap);

/** Concatenate two strings safely into out. */
void fmt_str2(const char *a, const char *b, char *out, size_t cap);

/** Format a float cleanly into out (trimming trailing zeros, snapping near-zero). */
void eval_format_num(float v, char *out, size_t cap, int max_dec);

/** Compact float parser replacing libc strtof. */
float eval_parse_float(const char *s, const char **endp);

#endif /* EVAL_H */
