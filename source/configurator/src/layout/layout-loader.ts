import { parse } from 'smol-toml';
import type { RemoteLayout } from './layout-types.ts';
import { parseHardwareDescriptor, type RawHardwareDescriptor } from './hardware-utils.ts';

interface LayoutDescriptor {
    name: string;
    svg: string;
    screen: RemoteLayout['screen'];
    buttons: RemoteLayout['buttons'];
    hardware?: RawHardwareDescriptor;
}

export function parseLayout(layoutToml: string): RemoteLayout {
    const descriptor = parse(layoutToml) as unknown as LayoutDescriptor;

    return {
        name: descriptor.name,
        svgContent: descriptor.svg,
        screen: descriptor.screen,
        buttons: descriptor.buttons,
        hardware: parseHardwareDescriptor(descriptor.hardware),
    };
}

export async function loadLayout(layoutTomlPath: string): Promise<RemoteLayout> {
    const response = await fetch(layoutTomlPath);

    if (!response.ok) {
        throw new Error(`Failed to load layout: ${layoutTomlPath} (${response.status})`);
    }

    return parseLayout(await response.text());
}
