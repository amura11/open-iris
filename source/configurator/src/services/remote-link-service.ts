import { VERSION } from '@model/serialization.ts';
import {
    PING_COMMAND, PROTOCOL_VERSION, LineSplitter, crc32, formatPutCommand, parseRemoteReply,
    type RemoteReply,
} from '@utils/remote-protocol.ts';

const BAUD_RATE           = 115200;
const PING_ATTEMPTS       = 12;     // opening the port can reset the ESP32; allow time to boot
const PING_TIMEOUT_MS     = 600;
const READY_TIMEOUT_MS    = 3000;
const RESULT_TIMEOUT_MS   = 15000;
const WRITE_CHUNK_BYTES   = 256;

const encoder = new TextEncoder();

export class RemoteLinkError extends Error {}

/** One open serial connection, reading protocol replies in the background. */
class SerialSession {
    private readonly reader: ReadableStreamDefaultReader<Uint8Array>;
    private readonly writer: WritableStreamDefaultWriter<Uint8Array>;
    private readonly replies: RemoteReply[] = [];
    private readonly readLoop: Promise<void>;
    private wakeWaiter: (() => void) | null = null;

    constructor(private readonly port: SerialPort) {
        if (!port.readable || !port.writable) {
            throw new RemoteLinkError('Serial port is not readable and writable');
        }

        this.reader   = port.readable.getReader();
        this.writer   = port.writable.getWriter();
        this.readLoop = this.runReadLoop();
    }

    private async runReadLoop(): Promise<void> {
        const decoder  = new TextDecoder();
        const splitter = new LineSplitter();

        try {
            while (true) {
                const { value, done } = await this.reader.read();

                if (done) {
                    break;
                }

                for (const line of splitter.push(decoder.decode(value, { stream: true }))) {
                    const reply = parseRemoteReply(line);

                    if (reply) {
                        this.replies.push(reply);
                        this.wakeWaiter?.();
                    }
                }
            }
        } catch {
            // The port was closed or unplugged; pending waits time out.
        }
    }

    async nextReply(timeoutMs: number): Promise<RemoteReply | null> {
        const deadline = Date.now() + timeoutMs;

        while (this.replies.length === 0) {
            const remainingMs = deadline - Date.now();

            if (remainingMs <= 0) {
                return null;
            }

            await new Promise<void>(resolve => {
                const timer = setTimeout(resolve, remainingMs);
                this.wakeWaiter = () => {
                    clearTimeout(timer);
                    resolve();
                };
            });

            this.wakeWaiter = null;
        }

        return this.replies.shift() ?? null;
    }

    discardReplies(): void {
        this.replies.length = 0;
    }

    async writeText(text: string): Promise<void> {
        await this.writer.write(encoder.encode(text));
    }

    async writeBytes(bytes: Uint8Array, onProgress: (fraction: number) => void): Promise<void> {
        for (let offset = 0; offset < bytes.length; offset += WRITE_CHUNK_BYTES) {
            await this.writer.write(bytes.subarray(offset, offset + WRITE_CHUNK_BYTES));
            onProgress(Math.min(1, (offset + WRITE_CHUNK_BYTES) / bytes.length));
        }
    }

    async close(): Promise<void> {
        await this.reader.cancel().catch(() => undefined);
        await this.readLoop;
        this.reader.releaseLock();
        this.writer.releaseLock();
        await this.port.close().catch(() => undefined);
    }
}

async function expectReply(session: SerialSession, expectedKind: RemoteReply['kind'], timeoutMs: number, stage: string): Promise<void> {
    const reply = await session.nextReply(timeoutMs);

    if (!reply) {
        throw new RemoteLinkError(`The remote did not respond while ${stage}`);
    }

    if (reply.kind === 'error') {
        throw new RemoteLinkError(`The remote rejected the upload: ${reply.message}`);
    }

    if (reply.kind !== expectedKind) {
        throw new RemoteLinkError(`Unexpected reply from the remote while ${stage}`);
    }
}

async function handshake(session: SerialSession): Promise<void> {
    for (let attempt = 0; attempt < PING_ATTEMPTS; attempt++) {
        await session.writeText(PING_COMMAND);
        const reply = await session.nextReply(PING_TIMEOUT_MS);

        if (reply?.kind !== 'pong') {
            continue;
        }

        if (reply.protocolVersion !== PROTOCOL_VERSION) {
            throw new RemoteLinkError(`The remote speaks upload protocol v${reply.protocolVersion}; this configurator speaks v${PROTOCOL_VERSION}`);
        }

        if (reply.formatVersion !== VERSION) {
            throw new RemoteLinkError(`The remote's firmware reads config format v${reply.formatVersion}; this configurator writes v${VERSION}. Update the firmware.`);
        }

        return;
    }

    throw new RemoteLinkError('No OpenIRis remote answered on that port');
}

export type RemoteLinkProgress = (message: string) => void;

/** Sends a serialized config to a remote over USB serial (Web Serial API). */
export class RemoteLinkService {
    isSupported(): boolean {
        return typeof navigator !== 'undefined' && navigator.serial !== undefined;
    }

    /** Resolves false if the user dismissed the port picker. */
    async send(bytes: Uint8Array, onProgress: RemoteLinkProgress): Promise<boolean> {
        if (!navigator.serial) {
            throw new RemoteLinkError('This browser does not support Web Serial; use Chrome or Edge, or export remote.bin instead');
        }

        let port: SerialPort;

        try {
            port = await navigator.serial.requestPort();
        } catch {
            return false;
        }

        await port.open({ baudRate: BAUD_RATE });

        // DevKit auto-reset circuits drive EN and GPIO0 from DTR/RTS; keep both
        // released so the ESP32 is not held in reset or dropped into the bootloader.
        await port.setSignals({ dataTerminalReady: false, requestToSend: false }).catch(() => undefined);

        const session = new SerialSession(port);

        try {
            onProgress('Connecting to remote…');
            await handshake(session);
            session.discardReplies();

            await session.writeText(formatPutCommand(bytes.length, crc32(bytes)));
            await expectReply(session, 'ready', READY_TIMEOUT_MS, 'preparing for the upload');

            await session.writeBytes(bytes, fraction => onProgress(`Sending… ${Math.round(fraction * 100)}%`));

            onProgress('Verifying…');
            await expectReply(session, 'ok', RESULT_TIMEOUT_MS, 'verifying the upload');

            return true;
        } finally {
            await session.close();
        }
    }
}
