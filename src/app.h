#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

/* Fixed Palette Indices (matching convimg.yaml & palette.c) */
#define COL_TRANSPARENT   0
#define COL_BG            1
#define COL_TEXT          2
#define COL_OHIO_GREEN    3
#define COL_HEADER_DIV    4
#define COL_FOCUS_BLUE    5
#define COL_TOOLBAR_LT    6
#define COL_TOOLBAR_MID   7
#define COL_BORDER        8
#define COL_MUTED         9
#define COL_MINOR_GRID    10
#define COL_MAJOR_GRID    11
#define COL_POI_GRAY      12
#define COL_SHADOW        13
#define COL_CURVE_RED     14
#define COL_CURVE_BLUE    15
#define COL_CURVE_GREEN   16
#define COL_CURVE_ORANGE  17
#define COL_CURVE_PURPLE  18
#define COL_TINT_RED      19
#define COL_TINT_BLUE     20
#define COL_TINT_GREEN    21
#define COL_TINT_ORANGE   22
#define COL_TINT_PURPLE   23
#define COL_TINT_GRAY     24
#define COL_SOFT_BLUE     25
#define COL_ERROR_RED     26
#define COL_OHIO_DARK     27
#define COL_PURE_WHITE    28

/* Screen & Layout Geometry */
#define SCREEN_W          320
#define SCREEN_H          240
#define HEADER_H          18
#define SIDEBAR_W         124
#define TOOLBAR_H         18
#define FOOTER_H          21
#define LIST_Y0           (HEADER_H + TOOLBAR_H)       /* 36 */
#define LIST_Y1           (SCREEN_H - FOOTER_H)        /* 219 */
#define LIST_H            (LIST_Y1 - LIST_Y0)          /* 183 */
#define GUTTER_W          18

/* Limits */
#define MAX_EXPRS         10
#define EXPR_TEXT_MAX     64
#define MAX_OPS           80
#define MAX_TABLE_ROWS    14
#define TABLE_CELL_MAX    10
#define UNDO_DEPTH        6
#define MAX_POIS          24

/* App Focus / Mode */
typedef enum {
    FOCUS_LIST = 0,
    FOCUS_TOOLBAR,
    FOCUS_GRAPH,
    FOCUS_TRACE,
    FOCUS_SLIDER,
    FOCUS_TABLE,
    FOCUS_POPUP_ADD,
    FOCUS_POPUP_WRENCH,
    FOCUS_POPUP_ZOOM,
    FOCUS_POPUP_FUNCS,
    FOCUS_POPUP_KEYPAD,
    FOCUS_POPUP_HELP,
    FOCUS_POPUP_COLOR
} AppFocus;

typedef enum {
    EXPR_EMPTY = 0,
    EXPR_EXPLICIT_Y,
    EXPR_VERTICAL_X,
    EXPR_INEQ_Y,
    EXPR_INEQ_X,
    EXPR_EVAL,
    EXPR_SLIDER,
    EXPR_POINT,
    EXPR_FUNC_DEF,
    EXPR_TABLE,
    EXPR_ERROR
} ExprType;

typedef enum {
    INEQ_EQ = 0,
    INEQ_LT,
    INEQ_LE,
    INEQ_GT,
    INEQ_GE
} IneqOp;

/* Bytecode Op */
typedef struct {
    uint8_t code;
    uint8_t aux;
    float num;
} Op;

/* Point of Interest */
typedef enum {
    POI_ROOT = 0,
    POI_YINT,
    POI_EXTREMUM,
    POI_INTERSECT
} PoiKind;

typedef struct {
    float x;
    float y;
    int16_t px;
    int16_t py;
    PoiKind kind;
} PoiPoint;

/* Expression Row */
typedef struct {
    char text[EXPR_TEXT_MAX];
    uint8_t len;
    uint8_t cursor;
    int16_t scroll_x;

    ExprType type;
    IneqOp ineq;
    uint8_t color_idx;       /* 0..5 */
    bool visible;
    bool is_table;
    bool show_fraction;
    bool undefined_var;
    char undef_name;

    /* Compiled bytecode */
    Op ops[MAX_OPS];
    uint8_t op_count;
    char func_name;          /* For EXPR_FUNC_DEF: 'f', 'g', etc. */
    char func_param;         /* Usually 'x' */
    char error_msg[22];

    /* Inline numeric evaluation or point y */
    float eval_val;
    float eval_val2;         /* Point y or second value */
    bool eval_valid;
    int32_t frac_num;
    int32_t frac_den;
    bool frac_valid;

    /* Slider state */
    char slider_var;
    float slider_val;
    float slider_min;
    float slider_max;
    float slider_step;
    bool slider_playing;
    int8_t slider_dir;

    /* Table state (for is_table == true) */
    int8_t table_src_expr;   /* -1 = manual, >=0 = linked source expression */
    uint8_t table_count;
    uint8_t table_row;
    uint8_t table_col;       /* 0 = x, 1 = y */
    uint8_t table_cursor;
    char tx_str[MAX_TABLE_ROWS][TABLE_CELL_MAX];
    char ty_str[MAX_TABLE_ROWS][TABLE_CELL_MAX];
    float tx[MAX_TABLE_ROWS];
    float ty[MAX_TABLE_ROWS];
    bool tx_ok[MAX_TABLE_ROWS];
    bool ty_ok[MAX_TABLE_ROWS];
} Expr;

/* Undo snapshot */
typedef struct {
    char text[MAX_EXPRS][EXPR_TEXT_MAX];
    uint8_t color_idx[MAX_EXPRS];
    bool visible[MAX_EXPRS];
    bool is_table[MAX_EXPRS];
    uint8_t expr_count;
    uint8_t active_expr;
} UndoSnap;

/* Graph Settings (Ohio Testing defaults) */
typedef struct {
    float x_min;
    float x_max;
    float y_min;
    float y_max;
    float x_step;            /* 0 = auto */
    float y_step;            /* 0 = auto */
    bool show_grid;
    bool show_minor;
    bool show_axis_nums;
    bool show_arrows;
    bool reverse_contrast;
    bool angle_degrees;      /* true by default in Ohio Test Mode */
} GraphSettings;

/* Main Application State */
typedef struct {
    AppFocus focus;
    AppFocus prev_focus;
    bool sidebar_collapsed;
    bool edit_mode;
    bool running;
    bool dirty_graph;
    bool dirty_sidebar;
    bool pan_fast;           /* 4px stride during active pan */
    uint32_t pan_timer_start;

    /* Expressions */
    Expr exprs[MAX_EXPRS];
    uint8_t expr_count;
    uint8_t active_expr;
    int16_t list_scroll_y;
    uint8_t toolbar_idx;     /* 0..4 in normal mode, 0..3 in edit mode */
    uint8_t edit_row_sel;    /* 0=Color, 1=Dup, 2=Table, 3=Del */
    uint8_t next_color;

    /* Undo/Redo */
    UndoSnap undo_buf[UNDO_DEPTH];
    uint8_t undo_head;
    uint8_t undo_count;
    uint8_t redo_count;

    /* Settings */
    GraphSettings cfg;

    /* POIs & Trace */
    PoiPoint pois[MAX_POIS];
    uint8_t poi_count;
    int8_t active_poi;       /* -1 if none selected */
    uint8_t trace_expr;
    float trace_x;
    float trace_y;
    bool trace_valid;

    /* Popup states */
    uint8_t popup_sel;       /* Generic selection index */
    uint8_t popup_tab;       /* Tab index for Functions or Keypad popup */
    uint8_t popup_sub;       /* Sub-selection inside tab */
    bool wrench_editing;     /* Editing a numeric field in Wrench */
    char wrench_buf[14];
    uint8_t wrench_cursor;
} AppState;

/* Global state defined in main.c */
extern AppState g_app;

/* Helper geometry queries */
static inline int graph_x0(void) {
    return g_app.sidebar_collapsed ? 0 : SIDEBAR_W;
}
static inline int graph_w(void) {
    return SCREEN_W - graph_x0();
}
static inline int graph_y0(void) {
    return HEADER_H;
}
static inline int graph_h(void) {
    return SCREEN_H - HEADER_H;
}

static inline uint8_t curve_color_at(uint8_t idx) {
    static const uint8_t cols[6] = {
        COL_CURVE_RED, COL_CURVE_BLUE, COL_CURVE_GREEN,
        COL_CURVE_ORANGE, COL_CURVE_PURPLE, COL_TEXT
    };
    return cols[idx % 6];
}

static inline uint8_t tint_color_at(uint8_t idx) {
    static const uint8_t cols[6] = {
        COL_TINT_RED, COL_TINT_BLUE, COL_TINT_GREEN,
        COL_TINT_ORANGE, COL_TINT_PURPLE, COL_TINT_GRAY
    };
    return cols[idx % 6];
}

void app_reset_viewport(void);
bool app_viewport_is_default(void);
void app_zoom_scale(float factor);
void app_update_tables(void);
void app_compile_all(void);
void app_push_undo(void);
void app_undo(void);
void app_redo(void);
void app_insert_str(const char *s);
void app_add_expr(void);
void app_add_table(void);
void app_create_table_from_expr(uint8_t idx);

#endif /* APP_H */
