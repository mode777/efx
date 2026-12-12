import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { resolveRuntime } from '../lib/runtime.js';
import { tempDir, rm, runtimePackage } from './helpers.js';

test('explicit local override wins and must exist', () => {
    const dir = tempDir();
    try {
        const player = path.join(dir, 'player');
        fs.writeFileSync(player, 'fake');
        if (process.platform !== 'win32') fs.chmodSync(player, 0o755);
        const r = resolveRuntime({
            target: 'linux-x64',
            version: '1.0.0',
            playerOverride: player,
            allowFetch: false,
        });
        assert.equal(r.source, 'override');
        assert.equal(r.path, player);
        assert.throws(
            () =>
                resolveRuntime({
                    target: 'linux-x64',
                    version: '1.0.0',
                    playerOverride: path.join(dir, 'nope'),
                    allowFetch: false,
                }),
            /not found/
        );
    } finally {
        rm(dir);
    }
});

test('installed optional dependency resolves at the exact version', () => {
    const dir = tempDir();
    try {
        runtimePackage(dir, 'linux-x64', '1.2.3');
        const r = resolveRuntime({
            target: 'linux-x64',
            version: '1.2.3',
            searchPaths: [dir],
            allowFetch: false,
        });
        assert.equal(r.source, 'installed');
        assert.equal(r.version, '1.2.3');
        assert.match(r.path, /efx-player-linux-x64/);
    } finally {
        rm(dir);
    }
});

test('cache is used before fetch and version mismatches fall through', () => {
    const dir = tempDir();
    try {
        runtimePackage(dir, 'linux-x64', '9.9.9');
        const cache = path.join(dir, 'cache');
        runtimePackage(path.join(cache, '1.2.3', 'linux-x64'), 'linux-x64', '1.2.3');
        let fetched = 0;
        const r = resolveRuntime({
            target: 'linux-x64',
            version: '1.2.3',
            searchPaths: [dir],
            cache,
            allowFetch: true,
            fetchImpl: () => {
                fetched++;
                throw new Error('should not fetch');
            },
        });
        assert.equal(r.source, 'installed');
        assert.equal(fetched, 0);
    } finally {
        rm(dir);
    }
});

test('unsupported payload format is rejected', () => {
    const dir = tempDir();
    try {
        runtimePackage(dir, 'linux-x64', '1.2.3', { payloadFormat: 2 });
        assert.throws(
            () =>
                resolveRuntime({
                    target: 'linux-x64',
                    version: '1.2.3',
                    searchPaths: [dir],
                    allowFetch: false,
                }),
            /unsupported payload format/
        );
    } finally {
        rm(dir);
    }
});
