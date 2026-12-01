// Writes source/firmware/test/host/fixtures/remote.bin using the real
// configurator serializer, so the firmware host tests exercise exactly the
// bytes the configurator produces. Regenerate with `npm run fixture:firmware`
// whenever the binary format changes; firmware/test/host/test_config.c
// asserts on the values below and must be kept in step.
import { it } from 'vitest';
import { writeFileSync } from 'node:fs';
import { fileURLToPath, URL } from 'node:url';
import { ImportExportService } from '@services/import-export-service.ts';
import { ButtonCode } from '@model/button-codes.ts';
import type { WireConfig } from '@model/wire-types.ts';
import { SYSTEM_DEVICE_ID, SYSTEM_FN_NAVIGATE, SYSTEM_FN_PAUSE, SYSTEM_FN_POWER_OFF_ACTIVE, IRIS_NO_ID } from '@model/serialization.ts';

const fixtureConfig: WireConfig = {
    rootStateId: 0,
    states: [
        {
            id: 0, name: 'Home', stateType: 'root', buttonFallback: false,
            onActivate: null, onDeactivate: null, activeDevices: [],
            physicalButtons: [],
            screenButtons: [
                { id: 1, label: 'Watch TV', assignment: { kind: 'action', deviceId: SYSTEM_DEVICE_ID, functionId: SYSTEM_FN_NAVIGATE, data: 1 } },
                { id: 2, label: 'Lights',   assignment: { kind: 'action', deviceId: 2, functionId: 20, data: IRIS_NO_ID } },
                { id: 3, label: 'Spare',    assignment: null },
            ],
        },
        {
            id: 1, name: 'Watch TV', stateType: 'persistent', buttonFallback: false,
            onActivate: 1, onDeactivate: null, activeDevices: [0, 1],
            physicalButtons: [
                { buttonCode: ButtonCode.VOL_UP, assignment: { kind: 'action', deviceId: 1, functionId: 12, data: IRIS_NO_ID } },
                { buttonCode: ButtonCode.POWER,  assignment: { kind: 'sequence', sequenceId: 0 } },
            ],
            screenButtons: [
                { id: 4, label: 'Menu', assignment: { kind: 'action', deviceId: SYSTEM_DEVICE_ID, functionId: SYSTEM_FN_NAVIGATE, data: 2 } },
            ],
        },
        {
            id: 2, name: 'Menu', stateType: 'ephemeral', buttonFallback: true,
            onActivate: null, onDeactivate: null, activeDevices: [],
            physicalButtons: [
                { buttonCode: ButtonCode.DPAD_UP, assignment: { kind: 'action', deviceId: 0, functionId: 1, data: IRIS_NO_ID } },
            ],
            screenButtons: [],
        },
    ],
    sequences: [
        {
            id: 0, delayMs: 250, actions: [
                { deviceId: SYSTEM_DEVICE_ID, functionId: SYSTEM_FN_POWER_OFF_ACTIVE, data: IRIS_NO_ID },
                { deviceId: SYSTEM_DEVICE_ID, functionId: SYSTEM_FN_NAVIGATE,         data: 0 },
            ],
        },
        {
            id: 1, delayMs: 400, actions: [
                { deviceId: SYSTEM_DEVICE_ID, functionId: SYSTEM_FN_PAUSE, data: 1500 },
                { deviceId: 0, functionId: 2, data: IRIS_NO_ID },
            ],
        },
    ],
    devices: [
        { id: 0, name: 'Samsung TV', type: 'ir',   powerMode: 'toggle',   powerOnFunctionId: 0,  powerOffFunctionId: 0 },
        { id: 1, name: 'Receiver',   type: 'ir',   powerMode: 'discrete', powerOnFunctionId: 10, powerOffFunctionId: 11 },
        { id: 2, name: 'Hub',        type: 'rest', powerMode: 'none' },
    ],
    functions: [
        { id: 0,  deviceId: 0, name: 'Power',     data: { type: 'ir', protocol: 'samsung', code: 0xE0E040BFn } },
        { id: 1,  deviceId: 0, name: 'Up',        data: { type: 'ir', protocol: 'samsung', code: 0xE0E006F9n } },
        { id: 2,  deviceId: 0, name: 'HDMI 1',    data: { type: 'ir', protocol: 'samsung', code: 0xE0E0807Fn } },
        { id: 10, deviceId: 1, name: 'Power On',  data: { type: 'ir', protocol: 'nec',     code: 0x7E817E81n } },
        { id: 11, deviceId: 1, name: 'Power Off', data: { type: 'ir', protocol: 'nec',     code: 0x7E81FE01n } },
        { id: 12, deviceId: 1, name: 'Vol Up',    data: { type: 'ir', protocol: 'nec',     code: 0x7E819E61n } },
        { id: 20, deviceId: 2, name: 'Scene',     data: { type: 'rest', method: 'POST', url: 'http://hub.local/scene', body: '{"on":true}' } },
    ],
    dataBlocks: [],
    hardware: {
        muxCount:   2,
        activeHigh: false,
        inputs: [
            { inputAddress: 0x00, buttonCode: ButtonCode.POWER },
            { inputAddress: 0x0F, buttonCode: ButtonCode.VOL_UP },
            { inputAddress: 0x19, buttonCode: ButtonCode.MENU_DOWN },
        ],
    },
    metadata: {
        idCounters:       { device: 3, function: 21, sequence: 2, state: 3, dataBlock: 0, screenButton: 5 },
        deviceMetadata:   [],
        functionMetadata: [],
        sequenceMetadata: [{ sequenceId: 0, name: 'All Off' }],
        extra:            {},
    },
};

it('writes the firmware host-test fixture', async () => {
    const bytes = await new ImportExportService().serialize(fixtureConfig);
    const outputPath = fileURLToPath(new URL('../../firmware/test/host/fixtures/remote.bin', import.meta.url));

    writeFileSync(outputPath, bytes);
});
