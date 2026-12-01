import { ButtonCode } from '@model/button-codes.ts';
import {
    HARDWARE_MAX_MUX_COUNT, HARDWARE_MUX_CHANNEL_COUNT,
    INPUT_ADDRESS_ENCODER_PUSH, INPUT_ADDRESS_ENCODER_CW, INPUT_ADDRESS_ENCODER_CCW,
} from '@model/serialization.ts';
import type { WireHardware } from '@model/wire-types.ts';
import type { EncoderEvent, HardwareDescriptor, HardwareInput, HardwareInputMapping } from './layout-types.ts';

const ENCODER_EVENT_ADDRESS: Record<EncoderEvent, number> = {
    push: INPUT_ADDRESS_ENCODER_PUSH,
    cw:   INPUT_ADDRESS_ENCODER_CW,
    ccw:  INPUT_ADDRESS_ENCODER_CCW,
};

const INPUT_SPEC_PATTERN = /^(?:mux(\d+)\.(\d+)|encoder\.(push|cw|ccw))$/;

/** Parses an input spec such as `mux0.7` or `encoder.cw`. */
export function parseInputSpec(inputSpec: string): HardwareInput {
    const match = INPUT_SPEC_PATTERN.exec(inputSpec.trim());

    if (!match) {
        throw new Error(`Invalid hardware input "${inputSpec}" — expected "mux<index>.<channel>" or "encoder.push|cw|ccw"`);
    }

    if (match[3] !== undefined) {
        return { kind: 'encoder', event: match[3] as EncoderEvent };
    }

    return { kind: 'mux', muxIndex: Number(match[1]), channel: Number(match[2]) };
}

export function formatInputSpec(input: HardwareInput): string {
    if (input.kind === 'encoder') {
        return `encoder.${input.event}`;
    }

    return `mux${input.muxIndex}.${input.channel}`;
}

export function inputToAddress(input: HardwareInput): number {
    if (input.kind === 'encoder') {
        return ENCODER_EVENT_ADDRESS[input.event];
    }

    return (input.muxIndex << 3) | input.channel;
}

export function addressToInput(inputAddress: number): HardwareInput | undefined {
    const encoderEntry = Object.entries(ENCODER_EVENT_ADDRESS).find(([, address]) => address === inputAddress);

    if (encoderEntry) {
        return { kind: 'encoder', event: encoderEntry[0] as EncoderEvent };
    }

    const muxIndex = inputAddress >> 3;

    if (muxIndex >= HARDWARE_MAX_MUX_COUNT) {
        return undefined;
    }

    return { kind: 'mux', muxIndex, channel: inputAddress & 0x07 };
}

// ── TOML descriptor parsing ───────────────────────────────────────────────────

export interface RawHardwareDescriptor {
    muxCount?:   number;
    activeHigh?: boolean;
    inputs?:     { input: string; button: string }[];
}

const VALID_BUTTON_CODES = new Set<string>(Object.values(ButtonCode));

/**
 * Validates the `[hardware]` table of a layout file. Throws with a message
 * naming the offending entry so layout authors can fix it quickly.
 */
export function parseHardwareDescriptor(raw: RawHardwareDescriptor | undefined): HardwareDescriptor {
    const muxCount   = raw?.muxCount ?? 0;
    const activeHigh = raw?.activeHigh ?? false;

    if (!Number.isInteger(muxCount) || muxCount < 0 || muxCount > HARDWARE_MAX_MUX_COUNT) {
        throw new Error(`hardware.muxCount must be an integer from 0 to ${HARDWARE_MAX_MUX_COUNT} (got ${muxCount})`);
    }

    const seenAddresses = new Set<number>();
    const inputs: HardwareInputMapping[] = (raw?.inputs ?? []).map(entry => {
        const input = parseInputSpec(entry.input);

        if (input.kind === 'mux') {
            if (input.muxIndex >= muxCount) {
                throw new Error(`hardware input "${entry.input}" uses mux ${input.muxIndex} but muxCount is ${muxCount}`);
            }

            if (input.channel >= HARDWARE_MUX_CHANNEL_COUNT) {
                throw new Error(`hardware input "${entry.input}" uses channel ${input.channel}; muxes have channels 0–${HARDWARE_MUX_CHANNEL_COUNT - 1}`);
            }
        }

        if (!VALID_BUTTON_CODES.has(entry.button)) {
            throw new Error(`hardware input "${entry.input}" maps to unknown button "${entry.button}"`);
        }

        const inputAddress = inputToAddress(input);

        if (seenAddresses.has(inputAddress)) {
            throw new Error(`hardware input "${entry.input}" is mapped more than once`);
        }

        seenAddresses.add(inputAddress);

        return { input, buttonCode: entry.button as ButtonCode };
    });

    return { muxCount, activeHigh, inputs };
}

export function hardwareToWire(hardware: HardwareDescriptor): WireHardware {
    return {
        muxCount:   hardware.muxCount,
        activeHigh: hardware.activeHigh,
        inputs:     hardware.inputs.map(mapping => ({ inputAddress: inputToAddress(mapping.input), buttonCode: mapping.buttonCode })),
    };
}
