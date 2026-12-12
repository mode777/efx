// The standalone payload envelope from ADR 0077 / standalone-export:
// [player bytes][game zip bytes][24-byte footer]. The C implementation in
// src/resource/payload.c is authoritative; this module mirrors the record
// for the CLI and is guarded by a committed vector plus an e2e boot.

export const FOOTER_SIZE = 24;
export const FORMAT_VERSION = 1;
export const MAX_ARCHIVE_BYTES = 256 * 1024 * 1024;
export const MAGIC = Buffer.from('EFXPKG1\0', 'latin1');

export function writeFooter(payloadSize) {
    const size = Number(payloadSize);
    if (!Number.isSafeInteger(size) || size <= 0) {
        throw new RangeError('payload size must be a positive integer');
    }
    if (size > MAX_ARCHIVE_BYTES) {
        throw new RangeError(
            `payload size ${size} exceeds the ${MAX_ARCHIVE_BYTES}-byte cap`
        );
    }
    const footer = Buffer.alloc(FOOTER_SIZE);
    footer.writeBigUInt64LE(BigInt(size), 0);
    footer.writeUInt32LE(FORMAT_VERSION, 8);
    footer.writeUInt32LE(0, 12);
    MAGIC.copy(footer, 16);
    return footer;
}

/**
 * Decode a footer buffer. Returns { size, version, flags, offset } where
 * offset is relative to the end of the file: fileSize - FOOTER_SIZE - size.
 * Throws a RangeError for an invalid record.
 */
export function readFooter(footer, fileSize) {
    if (!Buffer.isBuffer(footer) || footer.length !== FOOTER_SIZE) {
        throw new RangeError(`footer must be ${FOOTER_SIZE} bytes`);
    }
    if (!MAGIC.equals(footer.subarray(16))) {
        throw new RangeError('bad payload magic');
    }
    const size = Number(footer.readBigUInt64LE(0));
    const version = footer.readUInt32LE(8);
    const flags = footer.readUInt32LE(12);
    if (version !== FORMAT_VERSION) {
        throw new RangeError(`unsupported payload format version ${version}`);
    }
    if (flags !== 0) {
        throw new RangeError('reserved payload flags must be zero');
    }
    if (!Number.isSafeInteger(size) || size <= 0) {
        throw new RangeError('payload size must be a positive integer');
    }
    if (size > MAX_ARCHIVE_BYTES) {
        throw new RangeError(`payload size ${size} exceeds the archive cap`);
    }
    if (!Number.isSafeInteger(fileSize) || fileSize < FOOTER_SIZE + size) {
        throw new RangeError('payload does not fit the file');
    }
    const offset = fileSize - FOOTER_SIZE - size;
    if (offset <= 0) {
        throw new RangeError('payload offset must be greater than zero');
    }
    return { size, version, flags, offset };
}

export function buildArtifact(player, gameZip) {
    if (!Buffer.isBuffer(player) || player.length === 0) {
        throw new RangeError('player bytes must be a non-empty buffer');
    }
    if (!Buffer.isBuffer(gameZip) || gameZip.length === 0) {
        throw new RangeError('game zip must be a non-empty buffer');
    }
    return Buffer.concat([player, gameZip, writeFooter(gameZip.length)]);
}
