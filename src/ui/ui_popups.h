#ifndef UI_POPUPS_H
#define UI_POPUPS_H

#include "../input.h"

/** Draw any active modal or popover (Quick-Help, Wrench, Zoom, Add, Functions, Keypad). */
void ui_popups_draw(void);

/** Handle key events while a popup is active. Returns true if consumed. */
bool ui_popups_handle_event(InputEvent ev);

#endif /* UI_POPUPS_H */
