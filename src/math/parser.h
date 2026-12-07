#ifndef PARSER_H
#define PARSER_H

#include "../app.h"

typedef enum {
    OP_NUM = 0,
    OP_VAR_X,
    OP_VAR_SLIDER,
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_POW,
    OP_NEG,
    OP_ABS,
    OP_FUNC1,
    OP_FUNC2,
    OP_CALL_USER
} OpCode;

typedef enum {
    F1_SIN = 0,
    F1_COS,
    F1_TAN,
    F1_ASIN,
    F1_ACOS,
    F1_ATAN,
    F1_SINH,
    F1_COSH,
    F1_TANH,
    F1_EXP,
    F1_LN,
    F1_LOG,
    F1_SQRT,
    F1_CEIL,
    F1_FLOOR,
    F1_ROUND,
    F1_SIGN,
    F1_ABS
} Func1Id;

typedef enum {
    F2_NTHROOT = 0,
    F2_MOD,
    F2_GCD,
    F2_LCM,
    F2_NPR,
    F2_NCR
} Func2Id;

/** Pre-scan expression signatures (sliders & user functions) before compiling bodies. */
void parser_prescan_all(void);

/** Compile a single expression row into bytecode and classify its ExprType. */
void parser_compile_expr(Expr *e);

/** Compile all expressions in g_app (two-pass). */
void parser_compile_all(void);

#endif /* PARSER_H */
