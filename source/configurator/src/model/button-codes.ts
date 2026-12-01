// Manually kept in sync with button_codes.h in the firmware.
export enum ButtonCode {
    POWER      = "POWER",
    SOURCE     = "SOURCE",
    DPAD_UP    = "DPAD_UP",
    DPAD_DOWN  = "DPAD_DOWN",
    DPAD_LEFT  = "DPAD_LEFT",
    DPAD_RIGHT = "DPAD_RIGHT",
    DPAD_CENTER = "DPAD_CENTER",
    BACK       = "BACK",
    HOME       = "HOME",
    PLAY_PAUSE = "PLAY_PAUSE",
    MUTE       = "MUTE",
    VOL_UP     = "VOL_UP",
    VOL_DOWN   = "VOL_DOWN",
    PAGE_UP    = "PAGE_UP",
    PAGE_DOWN  = "PAGE_DOWN",
    PROG_1     = "PROG_1",
    PROG_2     = "PROG_2",
    PROG_3     = "PROG_3",
    PROG_4     = "PROG_4",
    PROG_5     = "PROG_5",
    PROG_6     = "PROG_6",

    // Menu buttons drive the on-device screen UI. The firmware handles them
    // itself; they can be wired up in a layout's [hardware] table but can
    // never carry an assignment.
    MENU_UP     = "MENU_UP",
    MENU_DOWN   = "MENU_DOWN",
    MENU_SELECT = "MENU_SELECT",
    MENU_BACK   = "MENU_BACK",
    MENU_HOME   = "MENU_HOME",
}

export const MENU_BUTTON_CODES: ReadonlySet<ButtonCode> = new Set([
    ButtonCode.MENU_UP,
    ButtonCode.MENU_DOWN,
    ButtonCode.MENU_SELECT,
    ButtonCode.MENU_BACK,
    ButtonCode.MENU_HOME,
]);

export function isAssignableButtonCode(buttonCode: ButtonCode): boolean {
    return !MENU_BUTTON_CODES.has(buttonCode);
}
