#ifndef POI_H
#define POI_H

/** Compute Points of Interest (y-int, roots, extrema, intersections) for active/traced curve. */
void poi_compute_for_active(void);

/** Draw gray POI dots and, when in Trace mode, active black dot + coordinate pill. */
void poi_draw(void);

#endif /* POI_H */
