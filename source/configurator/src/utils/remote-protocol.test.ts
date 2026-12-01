import { describe, it, expect } from 'vitest';
import { parseRemoteReply, formatPutCommand, LineSplitter, crc32 } from './remote-protocol.ts';

describe('parseRemoteReply', () => {
    it('parses PONG with versions', () => {
        expect(parseRemoteReply('IRIS PONG 1 6')).toEqual({ kind: 'pong', protocolVersion: 1, formatVersion: 6 });
    });

    it('parses READY, OK and ERROR', () => {
        expect(parseRemoteReply('IRIS READY')).toEqual({ kind: 'ready' });
        expect(parseRemoteReply('IRIS OK\r')).toEqual({ kind: 'ok' });
        expect(parseRemoteReply('IRIS ERROR crc mismatch')).toEqual({ kind: 'error', message: 'crc mismatch' });
    });

    it('finds a reply appended to a truncated log line', () => {
        expect(parseRemoteReply('I (1234) input: scannIRIS OK')).toEqual({ kind: 'ok' });
    });

    it('ignores log lines and malformed replies', () => {
        expect(parseRemoteReply('I (321) main: config loaded from flash')).toBeNull();
        expect(parseRemoteReply('IRIS PONG x')).toBeNull();
    });
});

describe('formatPutCommand', () => {
    it('writes the length and zero-padded hex CRC', () => {
        expect(formatPutCommand(1234, 0xBEEF)).toBe('IRIS PUT 1234 0000beef\n');
    });
});

describe('LineSplitter', () => {
    it('joins partial chunks and strips carriage returns', () => {
        const splitter = new LineSplitter();

        expect(splitter.push('IRIS PO')).toEqual([]);
        expect(splitter.push('NG 1 6\r\nI (1) x\nIRIS')).toEqual(['IRIS PONG 1 6', 'I (1) x']);
        expect(splitter.push(' OK\n')).toEqual(['IRIS OK']);
    });
});

describe('crc32', () => {
    it('matches the standard check value', () => {
        expect(crc32(new TextEncoder().encode('123456789'))).toBe(0xCBF43926);
    });

    it('returns 0 for empty input', () => {
        expect(crc32(new Uint8Array(0))).toBe(0);
    });
});
