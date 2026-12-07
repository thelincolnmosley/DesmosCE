#include "input.h"
#include <string.h>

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

    /* Sticky 2nd / Alpha modifiers */
    if (edge_down(kb_Key2nd)) {
        g_input.second_lock = !g_input.second_lock;
        if (g_input.second_lock) g_input.alpha_lock = false;
        goto done;
    }
    if (edge_down(kb_KeyAlpha)) {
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

    /* D-pad: strictly press-only (no hold-to-repeat) */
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
                ev.kind = dpad[i].act;
            }
            goto done;
        }
    }

    /* Special [2nd] math bindings matching TI-84 faceplate */
    if (g_input.second_lock) {
        if (edge_down(kb_KeySquare))   { g_input.second_lock = false; ev.kind = ACT_STR; ev.str = "sqrt("; goto done; }
        if (edge_down(kb_KeyPower))    { g_input.second_lock = false; ev.kind = ACT_STR; ev.str = "pi";    goto done; }
        if (edge_down(kb_KeyLn))       { g_input.second_lock = false; ev.kind = ACT_STR; ev.str = "e^(";   goto done; }
        if (edge_down(kb_KeyLog))      { g_input.second_lock = false; ev.kind = ACT_STR; ev.str = "10^(";  goto done; }
        if (edge_down(kb_KeySin))      { g_input.second_lock = false; ev.kind = ACT_STR; ev.str = "asin("; goto done; }
        if (edge_down(kb_KeyCos))      { g_input.second_lock = false; ev.kind = ACT_STR; ev.str = "acos("; goto done; }
        if (edge_down(kb_KeyTan))      { g_input.second_lock = false; ev.kind = ACT_STR; ev.str = "atan("; goto done; }
        if (edge_down(kb_KeyGraphVar)) { g_input.second_lock = false; ev.kind = ACT_CHAR; ev.ch = 'y';     goto done; }
        if (edge_down(kb_KeyDiv))      { g_input.second_lock = false; ev.kind = ACT_CHAR; ev.ch = 'e';     goto done; }
        if (edge_down(kb_KeyLParen))   { g_input.second_lock = false; ev.kind = ACT_CHAR; ev.ch = '|';     goto done; }
        if (edge_down(kb_KeyRParen))   { g_input.second_lock = false; ev.kind = ACT_CHAR; ev.ch = '|';     goto done; }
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

done:
    save_prev_keys();
    queue_push(ev);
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
