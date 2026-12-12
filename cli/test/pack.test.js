import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { packProject, packToFile } from '../lib/pack.js';
import { resolveProject } from '../lib/project.js';
import { tempDir, rm, writeTree, readZipEntries } from './helpers.js';

function project(dir, files = {}) {
    writeTree(dir, {
        'efx.json': JSON.stringify({ name: 'demo', root: 'game' }),
        'package.json': '{"name":"demo"}',
        'game/main.js': '// entry\n',
        'game/data.txt': 'hello\n',
        ...files,
    });
    return resolveProject(dir);
}

test('pack includes the resource root and excludes tooling', () => {
    const dir = tempDir();
    try {
        const p = project(dir, {
            'game/node_modules/x.js': '// no\n',
            'game/src/a.ts': '// no\n',
            'game/.git/config': 'no\n',
        });
        const packed = packProject(p);
        const names = readZipEntries(packed.buffer).map((e) => e.name);
        assert.deepEqual(names, ['data.txt', 'main.js']);
        assert.ok(packed.size > 0);
    } finally {
        rm(dir);
    }
});

test('manifest exclude patterns apply', () => {
    const dir = tempDir();
    try {
        writeTree(dir, {
            'efx.json': JSON.stringify({ root: 'game', exclude: ['**/*.psd'] }),
            'game/main.js': '// entry\n',
            'game/art/hero.psd': 'raw\n',
            'game/art/keep.png': 'png\n',
        });
        const p = resolveProject(dir);
        const names = readZipEntries(packProject(p).buffer).map((e) => e.name);
        assert.deepEqual(names, ['art/keep.png', 'main.js']);
    } finally {
        rm(dir);
    }
});

test('pack is deterministic and refuses a missing entry', () => {
    const dir = tempDir();
    try {
        const p = project(dir);
        assert.deepEqual(packProject(p).buffer, packProject(p).buffer);
        fs.rmSync(path.join(dir, 'game', 'main.js'));
        assert.throws(() => packProject(resolveProject(dir, { requireMain: false })), /no main\.js/);
    } finally {
        rm(dir);
    }
});

test('pack enforces the archive cap', () => {
    const dir = tempDir();
    try {
        const p = project(dir, { 'game/big.bin': Buffer.alloc(64, 1) });
        assert.throws(() => packProject(p, { maxBytes: 10 }), /archive cap/);
    } finally {
        rm(dir);
    }
});

test('packToFile writes atomically outside the tree and excludes itself', () => {
    const dir = tempDir();
    try {
        const p = project(dir);
        const out = path.join(dir, 'dist', 'demo.zip');
        const first = packToFile(p);
        assert.equal(first.path, out);
        const bytes = fs.readFileSync(out);
        const second = packToFile(p);
        assert.deepEqual(fs.readFileSync(second.path), bytes);
        const names = readZipEntries(fs.readFileSync(out)).map((e) => e.name);
        assert.ok(!names.includes('dist/demo.zip'));
    } finally {
        rm(dir);
    }
});

test('escaping symlinks are rejected when supported', (t) => {
    const dir = tempDir();
    try {
        const outside = path.join(dir, 'outside.txt');
        fs.writeFileSync(outside, 'outside');
        const link = path.join(dir, 'game', 'link.txt');
        try {
            fs.symlinkSync(outside, link);
        } catch {
            t.skip('symlinks unavailable');
            return;
        }
        const p = project(dir);
        assert.throws(() => packProject(p), /symlink outside/);
    } finally {
        rm(dir);
    }
});
