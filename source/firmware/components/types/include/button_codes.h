#pragma once

#include <stdbool.h>
#include <stdint.h>

// Manually kept in sync with button-codes.ts / BUTTON_CODE_BYTE in the configurator.
typedef enum
{
    IRIS_BUTTON_POWER       = 0x00,
    IRIS_BUTTON_SOURCE      = 0x01,
    IRIS_BUTTON_DPAD_UP     = 0x02,
    IRIS_BUTTON_DPAD_DOWN   = 0x03,
    IRIS_BUTTON_DPAD_LEFT   = 0x04,
    IRIS_BUTTON_DPAD_RIGHT  = 0x05,
    IRIS_BUTTON_DPAD_CENTER = 0x06,
    IRIS_BUTTON_BACK        = 0x07,
    IRIS_BUTTON_HOME        = 0x08,
    IRIS_BUTTON_PLAY_PAUSE  = 0x09,
    IRIS_BUTTON_MUTE        = 0x0A,
    IRIS_BUTTON_VOL_UP      = 0x0B,
    IRIS_BUTTON_VOL_DOWN    = 0x0C,
    IRIS_BUTTON_PAGE_UP     = 0x0D,
    IRIS_BUTTON_PAGE_DOWN   = 0x0E,
    IRIS_BUTTON_PROG_1      = 0x0F,
    IRIS_BUTTON_PROG_2      = 0x10,
    IRIS_BUTTON_PROG_3      = 0x11,
    IRIS_BUTTON_PROG_4      = 0x12,
    IRIS_BUTTON_PROG_5      = 0x13,
    IRIS_BUTTON_PROG_6      = 0x14,

    // Menu buttons drive the on-device UI and never carry an assignment.
    IRIS_BUTTON_MENU_UP     = 0x80,
    IRIS_BUTTON_MENU_DOWN   = 0x81,
    IRIS_BUTTON_MENU_SELECT = 0x82,
    IRIS_BUTTON_MENU_BACK   = 0x83,
    IRIS_BUTTON_MENU_HOME   = 0x84,
} iris_button_code_t;

#define IRIS_BUTTON_NONE 0xFF

typedef enum
{
    IRIS_BUTTON_EVENT_PRESS,
    IRIS_BUTTON_EVENT_REPEAT,   // button held past the repeat delay
    IRIS_BUTTON_EVENT_RELEASE,
} iris_button_event_type_t;

typedef struct
{
    uint8_t button_code;
    iris_button_event_type_t event_type;
} iris_button_event_t;

static inline bool iris_button_is_menu(uint8_t button_code)
{
    return button_code >= IRIS_BUTTON_MENU_UP && button_code <= IRIS_BUTTON_MENU_HOME;
}

// Buttons that auto-repeat while held. Everything else fires once per press so
// that holding e.g. POWER cannot toggle a device on and off repeatedly.
static inline bool iris_button_repeats(uint8_t button_code)
{
    switch (button_code) {
        case IRIS_BUTTON_VOL_UP:
        case IRIS_BUTTON_VOL_DOWN:
        case IRIS_BUTTON_DPAD_UP:
        case IRIS_BUTTON_DPAD_DOWN:
        case IRIS_BUTTON_DPAD_LEFT:
        case IRIS_BUTTON_DPAD_RIGHT:
        case IRIS_BUTTON_PAGE_UP:
        case IRIS_BUTTON_PAGE_DOWN:
        case IRIS_BUTTON_MENU_UP:
        case IRIS_BUTTON_MENU_DOWN:
            return true;

        default:
            return false;
    }
}
