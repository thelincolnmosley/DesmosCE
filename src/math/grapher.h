#ifndef GRAPHER_H
#define GRAPHER_H

#include "../app.h"

/** Coordinate conversion helpers between world space and screen pixels. */
int graph_x_to_px(float x);
int graph_y_to_py(float y);
float graph_px_to_x(int px);
float graph_px_to_y(int py);

/** Draw all visible curves, inequalities, vertical lines, points, and tables inside the graph region. */
void grapher_draw_all(void);

#endif /* GRAPHER_H */
