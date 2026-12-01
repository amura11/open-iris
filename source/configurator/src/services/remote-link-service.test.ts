import { describe, it, expect, afterEach, vi } from 'vitest';
import { RemoteLinkService } from './remote-link-service.ts';
import { VERSION } from '@model/serialization.ts';
import { crc32 } from '@utils/remote-protocol.ts';

interface FakeRemoteOptions {
    formatVersion?: number;
    rejectWith?:    string;
}

/**
 * A SerialPort stand-in that behaves like the firmware's upload task: answers
 * PING, accepts PUT, collects the payload, checks its CRC and replies OK.
 * Log noise is interleaved to prove replies are picked out of it.
 */
function createFakeRemote(options: FakeRemoteOptions = {}) {
    const encoder = new TextEncoder();
    const decoder = new TextDecoder();
    let emit: (text: string) => void = () => undefined;
    let pendingText = '';
    let expectedLength = 0;
    let expectedCrc = 0;
    let payload: number[] | null = null;
    const received: { payload: Uint8Array | null } = { payload: null };

    const readable = new ReadableStream<Uint8Array>({
        start(controller) {
            emit = text => controller.enqueue(encoder.encode(text));
        },
    });

    function handleLine(line: string) {
        if (line === 'IRIS PING') {
            emit(`I (100) main: booting\r\n\nIRIS PONG 1 ${options.formatVersion ?? VERSION}\n`);
        }

        const put = /^IRIS PUT (\d+) ([0-9a-f]+)$/.exec(line);

        if (put) {
            expectedLength = Number(put[1]);
            expectedCrc    = parseInt(put[2], 16);
            payload        = [];
            emit('\nIRIS READY\n');
        }
    }

    const writable = new WritableStream<Uint8Array>({
        write(chunk) {
            if (payload) {
                payload.push(...chunk);

                if (payload.length >= expectedLength) {
                    received.payload = Uint8Array.from(payload);
                    payload = null;
                    const crcMatches = crc32(received.payload) === expectedCrc;
                    emit(options.rejectWith ? `\nIRIS ERROR ${options.rejectWith}\n` : crcMatches ? '\nIRIS OK\n' : '\nIRIS ERROR crc mismatch\n');
                }

                return;
            }

            pendingText += decoder.decode(chunk);
            const lines = pendingText.split('\n');
            pendingText = lines.pop() ?? '';
            lines.forEach(handleLine);
        },
    });

    const port: SerialPort = {
        readable,
        writable,
        open:       async () => undefined,
        close:      async () => undefined,
        setSignals: async () => undefined,
    };

    return { port, received };
}

function installSerial(port: SerialPort) {
    vi.stubGlobal('navigator', { serial: { requestPort: async () => port } });
}

describe('RemoteLinkService', () => {
    afterEach(() => {
        vi.unstubAllGlobals();
    });

    it('sends a config through the full handshake', async () => {
        const { port, received } = createFakeRemote();
        installSerial(port);
        const bytes = Uint8Array.from({ length: 1000 }, (_, i) => i % 251);
        const progress: string[] = [];

        const sent = await new RemoteLinkService().send(bytes, message => progress.push(message));

        expect(sent).toBe(true);
        expect(received.payload).toEqual(bytes);
        expect(progress.at(-1)).toBe('Verifying…');
    });

    it('refuses a remote running a different config format', async () => {
        installSerial(createFakeRemote({ formatVersion: VERSION - 1 }).port);

        await expect(new RemoteLinkService().send(new Uint8Array([1, 2, 3]), () => undefined)).rejects.toThrow('Update the firmware');
    });

    it('surfaces the remote\'s rejection reason', async () => {
        installSerial(createFakeRemote({ rejectWith: 'invalid config' }).port);

        await expect(new RemoteLinkService().send(new Uint8Array([1, 2, 3]), () => undefined)).rejects.toThrow('invalid config');
    });

    it('returns false when the port picker is dismissed', async () => {
        vi.stubGlobal('navigator', { serial: { requestPort: async () => { throw new DOMException('cancelled', 'NotFoundError'); } } });

        expect(await new RemoteLinkService().send(new Uint8Array([1]), () => undefined)).toBe(false);
    });
});
