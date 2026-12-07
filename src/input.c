#include "input.h"
#include <string.h>
#include <sys/timers.h>

#define HOLD_DELAY_TICKS  13107u /* ~400 ms at 32,768 Hz */
#define HOLD_REPEAT_TICKS 3277u  /* ~100 ms at 32,768 Hz */

InputState g_input;

static void save_prev_keys(void) {
    for (int i = 0; i < 8; i++) {
        g_input.prev_data[i] = kb_Data[i];
    }
}

void input_init(void) {
    memset(&g_input, 0, sizeof(g_input));
    kb_SetMode(MODE_3_CONTINUOUS);
    kb_Scan();
    save_prev_keys();
}

void input_wait_release(void) {
    do {
        kb_Scan();
    } while (kb_AnyKey());
    g_input.hold_key = 0;
    save_prev_keys();
}

static bool edge_down(kb_lkey_t key) {
    uint8_t grp = (uint8_t)(key >> 8);
    uint8_t mask = (uint8_t)(key & 0xFF);
    return ((kb_Data[grp] & mask) != 0) && ((g_input.prev_data[grp] & mask) == 0);
}

static bool is_down(kb_lkey_t key) {
    return kb_IsDown(key) != 0;
}

bool input_dpad_held(void) {
    return (kb_Data[7] & (kb_Up | kb_Down | kb_Left | kb_Right)) != 0;
}

typedef struct {
    kb_lkey_t key;
    char ch;
    const char *str;
    char alpha_ch;
} KeyMapEntry;

static const KeyMapEntry k_keymap[] = {
    { kb_Key0,        '0',  NULL,      ' ' },
    { kb_Key1,        '1',  NULL,      'y' },
    { kb_Key2,        '2',  NULL,      'z' },
    { kb_Key3,        '3',  NULL,      0   },
    { kb_Key4,        '4',  NULL,      't' },
    { kb_Key5,        '5',  NULL,      'u' },
    { kb_Key6,        '6',  NULL,      'v' },
    { kb_Key7,        '7',  NULL,      'o' },
    { kb_Key8,        '8',  NULL,      'p' },
    { kb_Key9,        '9',  NULL,      'q' },
    { kb_KeyDecPnt,   '.',  NULL,      ':' },
    { kb_KeyChs,      '-',  NULL,      '?' },
    { kb_KeyAdd,      '+',  NULL,      '"' },
    { kb_KeySub,      '-',  NULL,      'w' },
    { kb_KeyMul,      '*',  NULL,      'r' },
    { kb_KeyDiv,      '/',  NULL,      'm' },
    { kb_KeyPower,    '^',  NULL,      'h' },
    { kb_KeySquare,   0,    "^2",      'i' },
    { kb_KeyRecip,    0,    "^(-1)",   'd' },
    { kb_KeyLParen,   '(',  NULL,      'k' },
    { kb_KeyRParen,   ')',  NULL,      'l' },
    { kb_KeyComma,    ',',  NULL,      'j' },
    { kb_KeySin,      0,    "sin(",    'e' },
    { kb_KeyCos,      0,    "cos(",    'f' },
    { kb_KeyTan,      0,    "tan(",    'g' },
    { kb_KeyLn,       0,    "ln(",     's' },
    { kb_KeyLog,      0,    "log(",    'n' },
    { kb_KeyMath,     0,    NULL,      'a' },
    { kb_KeyApps,     0,    NULL,      'b' },
    { kb_KeyPrgm,     0,    NULL,      'c' },
    { kb_KeyVars,     0,    NULL,      0   },
    { kb_KeyGraphVar, 'x',  NULL,      0   },
};

static void queue_push(InputEvent ev) {
    if (ev.kind == ACT_NONE) return;
    uint8_t next = (g_input.q_tail + 1) % INPUT_QUEUE_CAP;
    if (next != g_input.q_head) {
        g_input.queue[g_input.q_tail] = ev;
        g_input.q_tail = next;
    }
}

void input_pump(void) {
    kb_Scan();
    InputEvent ev = { ACT_NONE, 0, NULL };
    bool keep_hold = false;

    /* Sticky 2nd / Alpha modifiers (2nd twice acts as Enter) */
    if (edge_down(kb_Key2nd)) {
        if (g_input.second_lock) {
            /* [2nd] [2nd]: a second tap has no other meaning, so it acts as [enter] */
            g_input.second_lock = false;
            ev.kind = ACT_KEY_ENTER;
        } else {
            g_input.hold_key = 0;
            g_input.second_lock = true;
            g_input.alpha_lock = false;
        }
        goto done;
    }
    if (edge_down(kb_KeyAlpha)) {
        g_input.hold_key = 0;
        g_input.alpha_lock = !g_input.alpha_lock;
        if (g_input.alpha_lock) g_input.second_lock = false;
        goto done;
    }

    /* Check [2nd]+[mode] -> QUIT immediately */
    if (edge_down(kb_KeyMode)) {
        if (g_input.second_lock || is_down(kb_Key2nd)) {
            g_input.second_lock = false;
            ev.kind = ACT_QUIT;
            goto done;
        }
        ev.kind = ACT_KEY_MODE;
        goto done;
    }

    /* Top function row keys */
    if (edge_down(kb_KeyYequ)) {
        if (g_input.second_lock) {
            g_input.second_lock = false;
            ev.kind = ACT_COLOR_MENU;
        } else {
            ev.kind = ACT_KEY_YEQ;
        }
        goto done;
    }
    if (edge_down(kb_KeyWindow)) { g_input.second_lock = false; ev.kind = ACT_KEY_WINDOW; goto done; }
    if (edge_down(kb_KeyZoom))   { g_input.second_lock = false; ev.kind = ACT_KEY_ZOOM;   goto done; }
    if (edge_down(kb_KeyTrace))  { g_input.second_lock = false; ev.kind = ACT_KEY_TRACE;  goto done; }
    if (edge_down(kb_KeyGraph))  { g_input.second_lock = false; ev.kind = ACT_KEY_GRAPH;  goto done; }

    /* Undo / Redo / Del / Enter / Clear */
    if (edge_down(kb_KeyDel)) {
        if (g_input.second_lock) {
            g_input.second_lock = false;
            ev.kind = ACT_KEY_UNDO;
        } else {
            keep_hold = true;
            g_input.hold_key = kb_KeyDel;
            g_input.hold_next_tick = timer_Get(1) + HOLD_DELAY_TICKS;
            ev.kind = ACT_KEY_DEL;
        }
        goto done;
    }
    if (edge_down(kb_KeyEnter)) {
        if (g_input.second_lock) {
            g_input.second_lock = false;
            ev.kind = ACT_KEY_REDO;
        } else {
            ev.kind = ACT_KEY_ENTER;
        }
        goto done;
    }
    if (edge_down(kb_KeyClear)) {
        g_input.second_lock = false;
        g_input.alpha_lock = false;
        ev.kind = ACT_KEY_CLEAR;
        goto done;
    }

    /* STO-> cycles =, <, >, <=, >= (or 2nd+STO-> toggles fraction) */
    if (edge_down(kb_KeySto)) {
        if (g_input.alpha_lock) {
            g_input.alpha_lock = false;
            ev.kind = ACT_CHAR;
            ev.ch = 'x';
        } else if (g_input.second_lock) {
            g_input.second_lock = false;
            ev.kind = ACT_TOGGLE_FRAC;
        } else {
            ev.kind = ACT_STO_CYCLE;
        }
        goto done;
    }

    /* D-pad: initial press + timer-gated auto-repeat after hold delay */
    static const struct { kb_lkey_t key; InputActionKind act; InputActionKind act2nd; } dpad[4] = {
        { kb_KeyUp,    ACT_UP,    ACT_UP },
        { kb_KeyDown,  ACT_DOWN,  ACT_DOWN },
        { kb_KeyLeft,  ACT_LEFT,  ACT_2ND_LEFT },
        { kb_KeyRight, ACT_RIGHT, ACT_2ND_RIGHT },
    };
    for (int i = 0; i < 4; i++) {
        if (edge_down(dpad[i].key)) {
            if (g_input.second_lock) {
                g_input.second_lock = false;
                ev.kind = dpad[i].act2nd;
            } else {
                keep_hold = true;
                g_input.hold_key = dpad[i].key;
                g_input.hold_next_tick = timer_Get(1) + HOLD_DELAY_TICKS;
                ev.kind = dpad[i].act;
            }
            goto done;
        }
    }

    /* Special [2nd] math bindings matching TI-84 faceplate */
    if (g_input.second_lock) {
        static const struct { kb_lkey_t key; char ch; const char *str; } k_2nd_map[11] = {
            { kb_KeySquare,   0,   "sqrt(" },
            { kb_KeyPower,    0,   "pi"    },
            { kb_KeyLn,       0,   "e^("   },
            { kb_KeyLog,      0,   "10^("  },
            { kb_KeySin,      0,   "asin(" },
            { kb_KeyCos,      0,   "acos(" },
            { kb_KeyTan,      0,   "atan(" },
            { kb_KeyGraphVar, 'y', NULL    },
            { kb_KeyDiv,      'e', NULL    },
            { kb_KeyLParen,   '|', NULL    },
            { kb_KeyRParen,   '|', NULL    },
        };
        for (size_t i = 0; i < 11; i++) {
            if (edge_down(k_2nd_map[i].key)) {
                g_input.second_lock = false;
                ev.kind = k_2nd_map[i].str ? ACT_STR : ACT_CHAR;
                ev.str = k_2nd_map[i].str;
                ev.ch = k_2nd_map[i].ch;
                goto done;
            }
        }
    }

    /* [math] / [vars] popups when not in alpha mode */
    if (!g_input.alpha_lock) {
        if (edge_down(kb_KeyMath)) { g_input.second_lock = false; ev.kind = ACT_KEY_MATH; goto done; }
        if (edge_down(kb_KeyVars)) { g_input.second_lock = false; ev.kind = ACT_KEY_VARS; goto done; }
    }

    /* General character / alpha keys */
    for (size_t i = 0; i < sizeof(k_keymap) / sizeof(k_keymap[0]); i++) {
        if (edge_down(k_keymap[i].key)) {
            if (g_input.alpha_lock && k_keymap[i].alpha_ch) {
                g_input.alpha_lock = false;
                ev.kind = ACT_CHAR;
                ev.ch = k_keymap[i].alpha_ch;
                goto done;
            }
            g_input.second_lock = false;
            if (k_keymap[i].str) {
                ev.kind = ACT_STR;
                ev.str = k_keymap[i].str;
                goto done;
            }
            if (k_keymap[i].ch) {
                ev.kind = ACT_CHAR;
                ev.ch = k_keymap[i].ch;
                goto done;
            }
        }
    }

    /* Hold auto-repeat after delay */
    if (g_input.hold_key != 0) {
        if (is_down(g_input.hold_key)) {
            if ((int32_t)(timer_Get(1) - g_input.hold_next_tick) >= 0) {
                g_input.hold_next_tick = timer_Get(1) + HOLD_REPEAT_TICKS;
                static const struct { kb_lkey_t key; InputActionKind act; } k_rep[5] = {
                    { kb_KeyUp,    ACT_UP },
                    { kb_KeyDown,  ACT_DOWN },
                    { kb_KeyLeft,  ACT_LEFT },
                    { kb_KeyRight, ACT_RIGHT },
                    { kb_KeyDel,   ACT_KEY_DEL },
                };
                for (int i = 0; i < 5; i++) {
                    if (g_input.hold_key == k_rep[i].key) {
                        ev.kind = k_rep[i].act;
                        keep_hold = true;
                        break;
                    }
                }
            }
        } else {
            g_input.hold_key = 0;
        }
    }

done:
    if (ev.kind != ACT_NONE && !keep_hold) {
        g_input.hold_key = 0;
    }
    save_prev_keys();
    queue_push(ev);
}

InputActionKind input_peek_kind(void) {
    return (g_input.q_head != g_input.q_tail) ? g_input.queue[g_input.q_head].kind : ACT_NONE;
}

InputEvent input_poll(void) {
    input_pump();
    if (g_input.q_head != g_input.q_tail) {
        InputEvent ev = g_input.queue[g_input.q_head];
        g_input.q_head = (g_input.q_head + 1) % INPUT_QUEUE_CAP;
        return ev;
    }
    InputEvent none = { ACT_NONE, 0, NULL };
    return none;
}
