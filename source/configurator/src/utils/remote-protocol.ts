// Host side of the firmware's serial upload protocol
// (source/firmware/components/upload/include/upload_protocol.h).

export const PROTOCOL_VERSION = 1;

export type RemoteReply =
    | { kind: 'pong'; protocolVersion: number; formatVersion: number }
    | { kind: 'ready' }
    | { kind: 'ok' }
    | { kind: 'error'; message: string };

const REPLY_PATTERN = /IRIS (PONG|READY|OK|ERROR)(?: (.*))?$/;

/**
 * Picks a protocol reply out of one line of serial output. Returns null for
 * the firmware's ordinary log lines, which share the same UART.
 */
export function parseRemoteReply(line: string): RemoteReply | null {
    const match = REPLY_PATTERN.exec(line.trimEnd());

    if (!match) {
        return null;
    }

    const [, keyword, argumentText = ''] = match;

    switch (keyword) {
        case 'PONG': {
            const [protocolVersion, formatVersion] = argumentText.split(' ').map(Number);

            if (!Number.isInteger(protocolVersion) || !Number.isInteger(formatVersion)) {
                return null;
            }

            return { kind: 'pong', protocolVersion, formatVersion };
        }

        case 'READY':
            return { kind: 'ready' };

        case 'OK':
            return { kind: 'ok' };

        default:
            return { kind: 'error', message: argumentText || 'unknown error' };
    }
}

export function formatPutCommand(byteLength: number, crc: number): string {
    return `IRIS PUT ${byteLength} ${crc.toString(16).padStart(8, '0')}\n`;
}

export const PING_COMMAND = 'IRIS PING\n';

/** Splits a stream of text chunks into complete lines. */
export class LineSplitter {
    private pending = '';

    push(chunk: string): string[] {
        this.pending += chunk;
        const lines = this.pending.split('\n');
        this.pending = lines.pop() ?? '';

        return lines.map(line => line.replace(/\r$/, ''));
    }
}

// ── CRC-32 (IEEE 802.3, same as zlib and the firmware) ────────────────────────

const CRC_TABLE: Uint32Array = (() => {
    const table = new Uint32Array(256);

    for (let index = 0; index < 256; index++) {
        let value = index;

        for (let bit = 0; bit < 8; bit++) {
            value = (value & 1) ? (0xEDB88320 ^ (value >>> 1)) : (value >>> 1);
        }

        table[index] = value >>> 0;
    }

    return table;
})();

export function crc32(bytes: Uint8Array): number {
    let crc = 0xFFFFFFFF;

    for (const byte of bytes) {
        crc = CRC_TABLE[(crc ^ byte) & 0xFF] ^ (crc >>> 8);
    }

    return (crc ^ 0xFFFFFFFF) >>> 0;
}
