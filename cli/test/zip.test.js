import test from 'node:test';
import assert from 'node:assert/strict';
import { crc32, makeZip } from '../lib/zip.js';
import { readZipEntries } from './helpers.js';

test('CRC32 matches the canonical vector', () => {
    assert.equal(crc32(Buffer.from('123456789')), 0xcbf43926);
});

test('zip entries are sorted, stored, and deterministic', () => {
    const a = makeZip([
        { name: 'b.txt', data: Buffer.from('bee') },
        { name: 'a.txt', data: Buffer.from('ay') },
    ]);
    const b = makeZip([
        { name: 'a.txt', data: Buffer.from('ay') },
        { name: 'b.txt', data: Buffer.from('bee') },
    ]);
    assert.deepEqual(a, b);
    const entries = readZipEntries(a);
    assert.deepEqual(entries.map((e) => e.name), ['a.txt', 'b.txt']);
    assert.equal(a.readUInt32LE(0), 0x04034b50);
    assert.equal(a.readUInt16LE(10), 0); // DOS time
    assert.equal(a.readUInt16LE(12), 0x0021); // 1980-01-01
});

test('payload byte layout is exact', async () => {
    const { writeFooter, readFooter, buildArtifact, FOOTER_SIZE } = await import(
        '../lib/payload.js'
    );
    const footer = writeFooter(10);
    assert.equal(footer.length, FOOTER_SIZE);
    assert.equal(
        footer.toString('hex'),
        '0a000000000000000100000000000000454658504b473100'
    );
    const artifact = buildArtifact(Buffer.from('PLAYER'), Buffer.alloc(10, 1));
    const parsed = readFooter(artifact.subarray(-FOOTER_SIZE), artifact.length);
    assert.equal(parsed.size, 10);
    assert.equal(parsed.version, 1);
    assert.equal(parsed.offset, 6);
    assert.throws(() => readFooter(Buffer.alloc(24), 100), /bad payload magic/);
    assert.throws(() => writeFooter(0), /positive/);
});
