import { describe, it, expect } from 'vitest';
import { ButtonCode } from '@model/button-codes.ts';
import { parseInputSpec, formatInputSpec, inputToAddress, addressToInput, parseHardwareDescriptor, hardwareToWire } from './hardware-utils.ts';

describe('parseInputSpec', () => {
    it('parses mux inputs', () => {
        expect(parseInputSpec('mux1.7')).toEqual({ kind: 'mux', muxIndex: 1, channel: 7 });
    });

    it('parses encoder inputs', () => {
        expect(parseInputSpec('encoder.cw')).toEqual({ kind: 'encoder', event: 'cw' });
        expect(parseInputSpec('encoder.push')).toEqual({ kind: 'encoder', event: 'push' });
    });

    it('rejects malformed specs', () => {
        expect(() => parseInputSpec('mux1')).toThrow('Invalid hardware input');
        expect(() => parseInputSpec('encoder.left')).toThrow('Invalid hardware input');
    });

    it('round-trips through formatInputSpec', () => {
        for (const spec of ['mux0.0', 'mux2.5', 'encoder.ccw']) {
            expect(formatInputSpec(parseInputSpec(spec))).toBe(spec);
        }
    });
});

describe('input addresses', () => {
    it('packs mux index and channel as mux << 3 | channel', () => {
        expect(inputToAddress({ kind: 'mux', muxIndex: 1, channel: 7 })).toBe(0x0F);
        expect(inputToAddress({ kind: 'mux', muxIndex: 2, channel: 0 })).toBe(0x10);
    });

    it('places encoder events after the last mux input', () => {
        expect(inputToAddress({ kind: 'encoder', event: 'push' })).toBe(0x18);
        expect(inputToAddress({ kind: 'encoder', event: 'cw' })).toBe(0x19);
        expect(inputToAddress({ kind: 'encoder', event: 'ccw' })).toBe(0x1A);
    });

    it('round-trips every valid address', () => {
        for (let address = 0; address <= 0x1A; address++) {
            const input = addressToInput(address);
            expect(input).toBeDefined();
            expect(inputToAddress(input!)).toBe(address);
        }
    });

    it('returns undefined for out-of-range addresses', () => {
        expect(addressToInput(0x1B)).toBeUndefined();
    });
});

describe('parseHardwareDescriptor', () => {
    it('defaults to no muxes and no inputs when the table is missing', () => {
        expect(parseHardwareDescriptor(undefined)).toEqual({ muxCount: 0, activeHigh: false, inputs: [] });
    });

    it('parses a valid descriptor', () => {
        const hardware = parseHardwareDescriptor({
            muxCount: 2,
            inputs: [
                { input: 'mux1.7', button: 'VOL_UP' },
                { input: 'encoder.push', button: 'MENU_SELECT' },
            ],
        });

        expect(hardware.inputs).toEqual([
            { input: { kind: 'mux', muxIndex: 1, channel: 7 }, buttonCode: ButtonCode.VOL_UP },
            { input: { kind: 'encoder', event: 'push' }, buttonCode: ButtonCode.MENU_SELECT },
        ]);
    });

    it('rejects too many muxes', () => {
        expect(() => parseHardwareDescriptor({ muxCount: 4 })).toThrow('muxCount');
    });

    it('rejects inputs on a mux beyond muxCount', () => {
        expect(() => parseHardwareDescriptor({ muxCount: 1, inputs: [{ input: 'mux1.0', button: 'MUTE' }] })).toThrow('muxCount is 1');
    });

    it('rejects channels beyond the 74HC151 range', () => {
        expect(() => parseHardwareDescriptor({ muxCount: 1, inputs: [{ input: 'mux0.8', button: 'MUTE' }] })).toThrow('channels 0–7');
    });

    it('rejects unknown button codes', () => {
        expect(() => parseHardwareDescriptor({ muxCount: 1, inputs: [{ input: 'mux0.0', button: 'VOLUME_UP' }] })).toThrow('unknown button');
    });

    it('rejects an input mapped twice', () => {
        expect(() => parseHardwareDescriptor({
            muxCount: 1,
            inputs: [{ input: 'mux0.0', button: 'MUTE' }, { input: 'mux0.0', button: 'POWER' }],
        })).toThrow('more than once');
    });
});

describe('hardwareToWire', () => {
    it('converts inputs to addresses', () => {
        const wire = hardwareToWire(parseHardwareDescriptor({ muxCount: 2, inputs: [{ input: 'mux1.7', button: 'VOL_UP' }] }));

        expect(wire).toEqual({ muxCount: 2, activeHigh: false, inputs: [{ inputAddress: 0x0F, buttonCode: ButtonCode.VOL_UP }] });
    });
});
