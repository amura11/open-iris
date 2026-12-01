// Minimal Web Serial API declarations (not yet part of TypeScript's DOM lib).
// Covers only what remote-link-service.ts uses.

interface SerialPortOpenOptions {
    baudRate: number;
}

interface SerialOutputSignals {
    dataTerminalReady?: boolean;
    requestToSend?: boolean;
}

interface SerialPort {
    readonly readable: ReadableStream<Uint8Array> | null;
    readonly writable: WritableStream<Uint8Array> | null;
    open(options: SerialPortOpenOptions): Promise<void>;
    close(): Promise<void>;
    setSignals(signals: SerialOutputSignals): Promise<void>;
}

interface Serial {
    requestPort(): Promise<SerialPort>;
}

interface Navigator {
    readonly serial?: Serial;
}
