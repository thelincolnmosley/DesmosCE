#ifndef UI_EXPR_H
#define UI_EXPR_H

#include "../app.h"

/** Compute pixel height of an expression row. */
int ui_expr_row_height(const Expr *e);

/** Draw the scrollable expression list inside the left sidebar [LIST_Y0..LIST_Y1]. */
void ui_expr_draw_list(void);

/** Ensure the active expression row is scrolled into view vertically and horizontally. */
void ui_expr_keep_visible(void);

#endif /* UI_EXPR_H */
