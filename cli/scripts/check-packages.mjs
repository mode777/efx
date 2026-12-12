#!/usr/bin/env node
// Structural verification of staged npm package directories. This is
// intentionally dependency-free and checks the exact files the release job
// is about to publish.

import fs from 'node:fs';
import path from 'node:path';
import url from 'node:url';

const here = path.dirname(url.fileURLToPath(import.meta.url));
const cliRoot = path.resolve(here, '..');
const args = process.argv.slice(2);
const dirIndex = args.indexOf('--dir');
const root = path.resolve(
    cliRoot,
    dirIndex >= 0 && args[dirIndex + 1] ? args[dirIndex + 1] : path.join('dist', 'npm')
);

const problems = [];
function need(file, what) {
    if (!fs.existsSync(file)) problems.push(`missing ${what}: ${path.relative(root, file)}`);
}
function forbid(file, what) {
    if (fs.existsSync(file)) problems.push(`unexpected ${what}: ${path.relative(root, file)}`);
}

function checkRuntime(dir, name) {
    const pkgPath = path.join(dir, 'package.json');
    need(pkgPath, `${name} package.json`);
    if (!fs.existsSync(pkgPath)) return;
    let pkg;
    try {
        pkg = JSON.parse(fs.readFileSync(pkgPath, 'utf8'));
    } catch (err) {
        problems.push(`${name}: invalid package.json: ${err.message}`);
        return;
    }
    if (pkg.name !== name) problems.push(`${name}: package name is ${pkg.name}`);
    if (!Array.isArray(pkg.os) || pkg.os.length !== 1) problems.push(`${name}: missing os`);
    if (!Array.isArray(pkg.cpu) || pkg.cpu.length !== 1) problems.push(`${name}: missing cpu`);
    if (pkg.scripts && Object.keys(pkg.scripts).length) {
        problems.push(`${name}: should not ship lifecycle scripts`);
    }
    const binary = pkg.os && pkg.os[0] === 'win32' ? 'player.exe' : 'player';
    need(path.join(dir, binary), `${name} player binary`);
    if (process.platform !== 'win32') {
        try {
            fs.accessSync(path.join(dir, binary), fs.constants.X_OK);
        } catch {
            problems.push(`${name}: player binary is not executable`);
        }
    }
    for (const file of ['LICENSE', 'NOTICE']) need(path.join(dir, file), `${name} ${file}`);
    const allowed = new Set(['package.json', binary, 'LICENSE', 'NOTICE']);
    for (const entry of fs.readdirSync(dir)) {
        if (!allowed.has(entry)) problems.push(`${name}: unexpected file ${entry}`);
    }
}

function checkCli(dir) {
    need(path.join(dir, 'package.json'), 'efx-cli package.json');
    let pkg = {};
    try {
        pkg = JSON.parse(fs.readFileSync(path.join(dir, 'package.json'), 'utf8'));
    } catch (err) {
        problems.push(`efx-cli: invalid package.json: ${err.message}`);
    }
    if (pkg.name !== 'efx-cli') problems.push(`efx-cli: package name is ${pkg.name}`);
    if (!pkg.bin || pkg.bin.efx !== './bin/efx.js') problems.push('efx-cli: bin.efx is missing');
    for (const file of [
        'bin/efx.js',
        'lib/cli.js',
        'templates/blank/game/main.js',
        'templates/3d/game/main.js',
        'templates/ts/src/main.ts',
        'web/dev.html',
        'web/play.html',
        'web/player_web.js',
        'web/player_web.wasm',
        'web/player_web.data',
        'efx.d.ts',
        'README.md',
        'LICENSE',
        'NOTICE',
    ]) {
        need(path.join(dir, file), `efx-cli ${file}`);
    }
    if (!pkg.efx || !pkg.efx.playerVersion) problems.push('efx-cli: efx.playerVersion is missing');
    if (!pkg.efx || !Array.isArray(pkg.efx.targets)) problems.push('efx-cli: efx.targets is missing');
    const allowed = new Set([
        'package.json',
        'bin',
        'lib',
        'templates',
        'web',
        'efx.d.ts',
        'README.md',
        'LICENSE',
        'NOTICE',
    ]);
    for (const entry of fs.readdirSync(dir)) {
        if (!allowed.has(entry)) problems.push(`efx-cli: unexpected file ${entry}`);
    }
    for (const file of ['node_modules', 'dist', '.git', 'scripts', 'test']) {
        forbid(path.join(dir, file), file);
    }
}

if (!fs.existsSync(root)) {
    console.error(`check-packages: directory not found: ${root}`);
    process.exit(1);
}
for (const entry of fs.readdirSync(root, { withFileTypes: true })) {
    if (!entry.isDirectory()) continue;
    if (entry.name === 'efx-cli') {
        checkCli(path.join(root, entry.name));
    } else if (entry.name.startsWith('efx-player-')) {
        checkRuntime(path.join(root, entry.name), entry.name);
    } else {
        problems.push(`unexpected package directory: ${entry.name}`);
    }
}

if (problems.length) {
    console.error('check-packages: FAILED');
    for (const p of problems) console.error(`  - ${p}`);
    process.exit(1);
}
console.log(`check-packages: OK (${root})`);
