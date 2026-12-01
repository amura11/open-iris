import type { ButtonCode } from '@model/button-codes.ts';

export interface ScreenDescriptor {
    svgElementId: string;
    widthPx: number;
    heightPx: number;
    colorDisplay: boolean;
}

export interface ButtonDescriptor {
    svgElementId: string;
    buttonCode: ButtonCode;
    friendlyName: string;
}

// ── Hardware wiring ───────────────────────────────────────────────────────────

export type EncoderEvent = 'push' | 'cw' | 'ccw';

export type HardwareInput =
    | { kind: 'mux';     muxIndex: number; channel: number }
    | { kind: 'encoder'; event: EncoderEvent };

export interface HardwareInputMapping {
    input:      HardwareInput;
    buttonCode: ButtonCode;
}

/** How physical inputs on this hardware variant map to logical button codes. */
export interface HardwareDescriptor {
    muxCount:   number;
    activeHigh: boolean;
    inputs:     HardwareInputMapping[];
}

export interface RemoteLayout {
    name: string;
    /** Loaded SVG markup, inlined so individual elements are real DOM nodes. */
    svgContent: string;
    screen: ScreenDescriptor;
    buttons: ButtonDescriptor[];
    hardware: HardwareDescriptor;
}
