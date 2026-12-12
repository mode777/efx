import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fetchRuntime, runtimeCachePath } from '../lib/fetch.js';
import { tempDir, rm } from './helpers.js';

function fakeNpm(dir, { fail = false } = {}) {
    const js = path.join(dir, 'fake-npm.js');
    fs.writeFileSync(
        js,
        `#!/usr/bin/env node
const fs = require('node:fs');
const path = require('node:path');
const args = process.argv.slice(2);
const prefix = args[args.indexOf('--prefix') + 1];
const spec = args[args.length - 1];
const pkg = spec.split('@')[0];
if (${fail ? 'true' : 'false'}) process.exit(7);
const name = pkg.replace('efx-player-', '');
const dir = path.join(prefix, 'node_modules', pkg);
fs.mkdirSync(dir, { recursive: true });
fs.writeFileSync(path.join(dir, 'package.json'), JSON.stringify({
  name: pkg, version: spec.split('@')[1], os: ['linux'], cpu: ['x64'],
  efx: { payloadFormat: 1 }
}));
const bin = path.join(dir, name.startsWith('win32') ? 'player.exe' : 'player');
fs.writeFileSync(bin, 'FAKE');
if (process.platform !== 'win32') fs.chmodSync(bin, 0o755);
`
    );
    if (process.platform === 'win32') {
        const cmd = path.join(dir, 'fake-npm.cmd');
        fs.writeFileSync(cmd, `@echo off\r\n"${process.execPath}" "${js}" %*\r\n`);
        return cmd;
    }
    const sh = path.join(dir, 'fake-npm');
    fs.writeFileSync(sh, `#!/bin/sh\nexec "${process.execPath}" "${js}" "$@"\n`);
    fs.chmodSync(sh, 0o755);
    return sh;
}

test('fetch installs into the cache and reuses it offline', () => {
    const dir = tempDir();
    try {
        const npm = fakeNpm(dir);
        const cache = path.join(dir, 'cache');
        const r = fetchRuntime({
            target: 'linux-x64',
            version: '1.2.3',
            cache,
            env: { ...process.env, EFX_NPM_BIN: npm },
        });
        assert.equal(r.source, 'fetched');
        assert.equal(r.version, '1.2.3');
        assert.equal(fs.readFileSync(r.path, 'utf8'), 'FAKE');
        assert.equal(r.path, runtimeCachePath(cache, 'linux-x64', '1.2.3'));

        // Replace the npm executable with a failing one: the cache must win.
        const bad = fakeNpm(dir, { fail: true });
        const again = fetchRuntime({
            target: 'linux-x64',
            version: '1.2.3',
            cache,
            env: { ...process.env, EFX_NPM_BIN: bad },
        });
        assert.equal(again.path, r.path);
    } finally {
        rm(dir);
    }
});

test('failed fetch leaves no cache entry and reports the target', () => {
    const dir = tempDir();
    try {
        const npm = fakeNpm(dir, { fail: true });
        const cache = path.join(dir, 'cache');
        assert.throws(
            () =>
                fetchRuntime({
                    target: 'linux-x64',
                    version: '1.2.3',
                    cache,
                    env: { ...process.env, EFX_NPM_BIN: npm },
                }),
            /efx-player-linux-x64@1\.2\.3/
        );
        const entries = fs.existsSync(path.join(cache, '1.2.3', 'linux-x64'))
            ? fs.readdirSync(path.join(cache, '1.2.3', 'linux-x64'))
            : [];
        assert.deepEqual(entries, []);
    } finally {
        rm(dir);
    }
});
