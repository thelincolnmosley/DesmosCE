#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>
#include <keypadc.h>

typedef enum {
    ACT_NONE = 0,
    ACT_QUIT,
    ACT_KEY_YEQ,
    ACT_KEY_WINDOW,
    ACT_KEY_ZOOM,
    ACT_KEY_TRACE,
    ACT_KEY_GRAPH,
    ACT_KEY_MODE,
    ACT_KEY_MATH,
    ACT_KEY_VARS,
    ACT_KEY_ENTER,
    ACT_KEY_CLEAR,
    ACT_KEY_DEL,
    ACT_KEY_UNDO,
    ACT_KEY_REDO,
    ACT_UP,
    ACT_DOWN,
    ACT_LEFT,
    ACT_RIGHT,
    ACT_2ND_LEFT,
    ACT_2ND_RIGHT,
    ACT_STO_CYCLE,
    ACT_TOGGLE_FRAC,
    ACT_COLOR_MENU,
    ACT_ALPHA_TOGGLE,
    ACT_CHAR,
    ACT_STR
} InputActionKind;

typedef struct {
    InputActionKind kind;
    char ch;
    const char *str;
} InputEvent;

#define INPUT_QUEUE_CAP 16

typedef struct {
    bool second_lock;
    bool alpha_lock;
    uint8_t prev_data[8];
    kb_lkey_t hold_key;
    uint32_t hold_next_tick;
    InputEvent queue[INPUT_QUEUE_CAP];
    uint8_t q_head;
    uint8_t q_tail;
} InputState;

extern InputState g_input;

void input_init(void);
void input_wait_release(void);
void input_pump(void);
InputEvent input_poll(void);
InputActionKind input_peek_kind(void);
bool input_dpad_held(void);

#endif /* INPUT_H */
