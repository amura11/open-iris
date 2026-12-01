import { describe, it, expect } from 'vitest';
import defaultLayoutToml from '../../layouts/default.toml?raw';
import { parseLayout } from './layout-loader.ts';
import { MENU_BUTTON_CODES } from '@model/button-codes.ts';

describe('default layout', () => {
    const layout = parseLayout(defaultLayoutToml);

    it('parses its hardware table', () => {
        expect(layout.hardware.muxCount).toBe(3);
        expect(layout.hardware.inputs.length).toBeGreaterThan(0);
    });

    it('wires every programmable button to a physical input', () => {
        const wiredCodes = new Set(layout.hardware.inputs.map(mapping => mapping.buttonCode));

        for (const button of layout.buttons) {
            expect(wiredCodes.has(button.buttonCode)).toBe(true);
        }
    });

    it('wires every menu button so the on-device UI is navigable', () => {
        const wiredCodes = new Set(layout.hardware.inputs.map(mapping => mapping.buttonCode));

        for (const menuCode of MENU_BUTTON_CODES) {
            expect(wiredCodes.has(menuCode)).toBe(true);
        }
    });
});
