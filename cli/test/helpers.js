import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import url from 'node:url';

export const cliRoot = path.resolve(
    path.dirname(url.fileURLToPath(import.meta.url)),
    '..'
);
export const cliBin = path.join(cliRoot, 'bin', 'efx.js');

export function tempDir(prefix = 'efx-cli-test-') {
    return fs.mkdtempSync(path.join(os.tmpdir(), prefix));
}

export function rm(dir) {
    fs.rmSync(dir, { recursive: true, force: true });
}

export function writeTree(root, files) {
    for (const [rel, content] of Object.entries(files)) {
        const abs = path.join(root, rel);
        fs.mkdirSync(path.dirname(abs), { recursive: true });
        fs.writeFileSync(abs, content);
    }
}

export function runCli(args, opts = {}) {
    const env = { ...process.env, ...(opts.env || {}) };
    return spawnSync(process.execPath, [cliBin, ...args], {
        cwd: opts.cwd || process.cwd(),
        env,
        encoding: 'utf8',
        timeout: opts.timeout || 30000,
    });
}

export function makeProject(dir, { name = 'demo', files = {} } = {}) {
    fs.mkdirSync(dir, { recursive: true });
    writeTree(dir, {
        'efx.json': JSON.stringify({ name, root: 'game', version: '0.1.0' }, null, 2),
        'package.json': JSON.stringify(
            { name, private: true, version: '0.1.0', scripts: { start: 'efx run' } },
            null,
            2
        ),
        'game/main.js': "efx.log('demo');\n",
        ...files,
    });
    return dir;
}

export function makeBareGame(dir, files = {}) {
    fs.mkdirSync(dir, { recursive: true });
    writeTree(dir, { 'main.js': "efx.log('bare');\n", ...files });
    return dir;
}

export function fakePlayer(dir, { exitCode = 0, body = null } = {}) {
    fs.mkdirSync(dir, { recursive: true });
    const js = path.join(dir, 'fake-player.js');
    fs.writeFileSync(
        js,
        `#!/usr/bin/env node
console.log('FAKE_PLAYER ' + JSON.stringify(process.argv.slice(2)));
${body || ''}
process.exit(${exitCode});
`
    );
    if (process.platform === 'win32') {
        const cmd = path.join(dir, 'fake-player.cmd');
        fs.writeFileSync(
            cmd,
            `@echo off\r\n"${process.execPath}" "%~dp0fake-player.js" %*\r\n`
        );
        return cmd;
    }
    const sh = path.join(dir, 'fake-player');
    fs.writeFileSync(sh, `#!/bin/sh\nexec "${process.execPath}" "${js}" "$@"\n`);
    fs.chmodSync(sh, 0o755);
    return sh;
}

export function runtimePackage(
    searchRoot,
    target,
    version = '1.0.0',
    { payloadFormat = 1, binary = null } = {}
) {
    const name = `efx-player-${target}`;
    const dir = path.join(searchRoot, 'node_modules', name);
    fs.mkdirSync(dir, { recursive: true });
    fs.writeFileSync(
        path.join(dir, 'package.json'),
        JSON.stringify(
            {
                name,
                version,
                os: [target.startsWith('win32') ? 'win32' : target.split('-')[0]],
                cpu: [target.split('-')[1]],
                efx: { payloadFormat },
            },
            null,
            2
        )
    );
    const binName = target.startsWith('win32-') ? 'player.exe' : 'player';
    const bin = path.join(dir, binName);
    if (binary) {
        fs.writeFileSync(bin, binary);
    } else {
        fs.writeFileSync(bin, 'FAKE-RUNTIME-BINARY');
    }
    if (process.platform !== 'win32') fs.chmodSync(bin, 0o755);
    return dir;
}

export function readZipEntries(buffer) {
    // Store-only archives from lib/zip: walk the central directory.
    let eocd = -1;
    for (let i = buffer.length - 22; i >= 0; i--) {
        if (buffer.readUInt32LE(i) === 0x06054b50) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) throw new Error('no zip EOCD');
    const count = buffer.readUInt16LE(eocd + 10);
    let offset = buffer.readUInt32LE(eocd + 16);
    const out = [];
    for (let i = 0; i < count; i++) {
        if (buffer.readUInt32LE(offset) !== 0x02014b50) throw new Error('bad central');
        const nameLen = buffer.readUInt16LE(offset + 28);
        const extra = buffer.readUInt16LE(offset + 30);
        const comment = buffer.readUInt16LE(offset + 32);
        const size = buffer.readUInt32LE(offset + 20);
        const name = buffer.toString('utf8', offset + 46, offset + 46 + nameLen);
        out.push({ name, size });
        offset += 46 + nameLen + extra + comment;
    }
    return out;
}
