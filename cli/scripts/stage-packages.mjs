#!/usr/bin/env node
// Stage the publishable npm tarball directories from prebuilt artifacts.
//
//   node scripts/stage-packages.mjs --version 1.2.3 \
//     --player linux-x64=/path/to/player-linux-x64 \
//     --player win32-x64=/path/to/player-win32-x64.exe
//
// The CLI package's optionalDependencies and player pin are generated from
// the staged targets; the source package.json is never rewritten.

import fs from 'node:fs';
import path from 'node:path';
import url from 'node:url';
import { execFileSync } from 'node:child_process';

const here = path.dirname(url.fileURLToPath(import.meta.url));
const cliRoot = path.resolve(here, '..');
const repoRoot = path.resolve(cliRoot, '..');
const cliPkg = JSON.parse(fs.readFileSync(path.join(cliRoot, 'package.json'), 'utf8'));

const args = process.argv.slice(2);
function value(name, fallback = null) {
    const i = args.indexOf(name);
    return i >= 0 && i + 1 < args.length ? args[i + 1] : fallback;
}
const version = String(value('--version', process.env.EFX_VERSION || '0.0.0')).replace(/^v/, '');
const cliVersion = value('--cli-version', cliPkg.version);
const out = path.resolve(cliRoot, value('--out', path.join('dist', 'npm')));
const webDir = path.resolve(cliRoot, value('--web-dir', 'web'));

const players = new Map();
for (let i = 0; i < args.length; i++) {
    if (args[i] !== '--player') continue;
    const spec = args[i + 1];
    if (!spec) continue;
    const eq = spec.indexOf('=');
    if (eq <= 0) {
        console.error(`stage-packages: bad --player '${spec}', expected <target>=<path>`);
        process.exit(1);
    }
    players.set(spec.slice(0, eq), path.resolve(spec.slice(eq + 1)));
}

const NATIVE = {
    'linux-x64': { os: 'linux', cpu: 'x64', binary: 'player' },
    'linux-arm64': { os: 'linux', cpu: 'arm64', binary: 'player' },
    'win32-x64': { os: 'win32', cpu: 'x64', binary: 'player.exe' },
    'win32-arm64': { os: 'win32', cpu: 'arm64', binary: 'player.exe' },
    'darwin-x64': { os: 'darwin', cpu: 'x64', binary: 'player' },
    'darwin-arm64': { os: 'darwin', cpu: 'arm64', binary: 'player' },
};

function copyCommon(dir) {
    for (const file of ['LICENSE', 'NOTICE']) {
        fs.copyFileSync(path.join(cliRoot, file), path.join(dir, file));
    }
}

function stageRuntime(target, playerPath) {
    const info = NATIVE[target];
    if (!info) {
        console.error(`stage-packages: unknown target '${target}'`);
        process.exit(1);
    }
    if (!fs.existsSync(playerPath)) {
        console.error(`stage-packages: player not found: ${playerPath}`);
        process.exit(1);
    }
    const dir = path.join(out, `efx-player-${target}`);
    fs.rmSync(dir, { recursive: true, force: true });
    fs.mkdirSync(dir, { recursive: true });
    const binary = path.join(dir, info.binary);
    fs.copyFileSync(playerPath, binary);
    if (process.platform !== 'win32') fs.chmodSync(binary, 0o755);
    fs.writeFileSync(
        path.join(dir, 'package.json'),
        JSON.stringify(
            {
                name: `efx-player-${target}`,
                version,
                description: `Prebuilt EFX player runtime for ${target}`,
                os: [info.os],
                cpu: [info.cpu],
                files: [info.binary, 'LICENSE', 'NOTICE'],
                license: 'MIT',
                homepage: 'https://github.com/mode777/efx',
                repository: {
                    type: 'git',
                    url: 'git+https://github.com/mode777/efx.git',
                    directory: 'cli',
                },
                efx: { payloadFormat: 1 },
            },
            null,
            2
        ) + '\n'
    );
    copyCommon(dir);
    return dir;
}

function stageCli(targets) {
    if (!fs.existsSync(path.join(cliRoot, 'efx.d.ts'))) {
        execFileSync(process.execPath, [path.join(here, 'stage-types.mjs')], {
            stdio: 'inherit',
        });
    }
    const dir = path.join(out, 'efx-cli');
    fs.rmSync(dir, { recursive: true, force: true });
    fs.mkdirSync(dir, { recursive: true });
    for (const entry of ['bin', 'lib', 'templates']) {
        fs.cpSync(path.join(cliRoot, entry), path.join(dir, entry), { recursive: true });
    }
    fs.cpSync(webDir, path.join(dir, 'web'), { recursive: true });
    for (const file of ['README.md', 'LICENSE', 'NOTICE', 'efx.d.ts']) {
        const source = path.join(cliRoot, file);
        if (!fs.existsSync(source)) {
            console.error(
                `stage-packages: missing ${path.relative(repoRoot, source)}; run stage:types`
            );
            process.exit(1);
        }
        fs.copyFileSync(source, path.join(dir, file));
    }
    const optionalDependencies = {};
    for (const target of targets) {
        optionalDependencies[`efx-player-${target}`] = version;
    }
    const pkg = {
        name: 'efx-cli',
        version: cliVersion,
        description: cliPkg.description,
        type: 'module',
        bin: { efx: './bin/efx.js' },
        engines: cliPkg.engines,
        files: ['bin', 'lib', 'templates', 'web', 'efx.d.ts', 'README.md', 'LICENSE', 'NOTICE'],
        keywords: cliPkg.keywords,
        homepage: cliPkg.homepage,
        repository: cliPkg.repository,
        license: 'MIT',
        optionalDependencies,
        efx: { playerVersion: version, targets: targets.slice() },
    };
    fs.writeFileSync(path.join(dir, 'package.json'), JSON.stringify(pkg, null, 2) + '\n');
    return dir;
}

if (!fs.existsSync(webDir)) {
    console.error(`stage-packages: web directory not found: ${webDir}`);
    process.exit(1);
}
for (const file of ['player_web.js', 'player_web.wasm', 'player_web.data', 'dev.html', 'play.html']) {
    if (!fs.existsSync(path.join(webDir, file))) {
        console.error(`stage-packages: missing web asset ${path.join(webDir, file)}`);
        process.exit(1);
    }
}

const targets = [...players.keys()].sort();
fs.mkdirSync(out, { recursive: true });
for (const target of targets) {
    const dir = stageRuntime(target, players.get(target));
    console.log(`stage-packages: ${path.relative(repoRoot, dir)}`);
}
const cliDir = stageCli(targets);
console.log(`stage-packages: ${path.relative(repoRoot, cliDir)}`);

// A quick structural check; the CI job also runs check-packages.mjs.
execFileSync(process.execPath, [path.join(here, 'check-packages.mjs'), '--dir', out], {
    stdio: 'inherit',
});
