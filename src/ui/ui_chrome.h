#ifndef UI_CHROME_H
#define UI_CHROME_H

#include <stdint.h>

/** Shared compact filled+bordered rectangle helper. */
void ui_fill_box(int x, int y, int w, int h, uint8_t fill, uint8_t border);

/** Draw top Ohio Testing green header, sidebar toolbar, empty/active rows, and footer. */
void ui_chrome_draw_header(void);
void ui_chrome_draw_sidebar(void);
void ui_chrome_draw_graph_buttons(void);

#endif /* UI_CHROME_H */
