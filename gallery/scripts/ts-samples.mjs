#!/usr/bin/env node
// Compiles the curated TypeScript samples and checks that the committed
// JavaScript is byte-for-byte current. The sample directory stays the
// player's resource root; only the compiled JavaScript ships in its pack.
//
// Usage:
//   node scripts/ts-samples.mjs --write   compile in place
//   node scripts/ts-samples.mjs --check   compile to a temp dir and compare
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import url from 'node:url';
import { spawnSync } from 'node:child_process';
import { createRequire } from 'node:module';

const here = path.dirname(url.fileURLToPath(import.meta.url));
const galleryDir = path.resolve(here, '..');
const curatedDir = path.join(galleryDir, 'samples', 'curated');
const tscBin = createRequire(import.meta.url).resolve('typescript/bin/tsc');

const modes = process.argv.slice(2).filter((arg) => arg === '--write' || arg === '--check');
if (modes.length !== 1 || process.argv.length !== 3) {
    console.error('usage: node scripts/ts-samples.mjs --write|--check');
    process.exit(2);
}
const write = modes[0] === '--write';

function sampleDirs() {
    if (!fs.existsSync(curatedDir)) return [];
    return fs
        .readdirSync(curatedDir, { withFileTypes: true })
        .filter((entry) => entry.isDirectory() && !entry.name.startsWith('.'))
        .map((entry) => path.join(curatedDir, entry.name))
        .filter((dir) => fs.existsSync(path.join(dir, 'tsconfig.json')))
        .sort();
}

/** Recursively list files under `root` as sorted posix relative paths. */
function listFiles(root, rel = '') {
    const out = [];
    const abs = rel ? path.join(root, rel) : root;
    const entries = fs
        .readdirSync(abs, { withFileTypes: true })
        .sort((a, b) => (a.name < b.name ? -1 : a.name > b.name ? 1 : 0));
    for (const entry of entries) {
        if (entry.name.startsWith('.') || entry.name === 'node_modules') continue;
        const childRel = rel ? `${rel}/${entry.name}` : entry.name;
        if (entry.isDirectory()) {
            out.push(...listFiles(root, childRel));
        } else if (entry.isFile()) {
            out.push(childRel);
        }
    }
    return out;
}

function jsFiles(root) {
    return listFiles(root).filter((name) => name.endsWith('.js'));
}

function runTsc(dir, outDir) {
    const args = [tscBin, '-p', dir, '--pretty', 'false'];
    if (outDir) args.push('--outDir', outDir);
    const result = spawnSync(process.execPath, args, {
        cwd: galleryDir,
        encoding: 'utf8',
    });
    if (result.status !== 0) {
        process.stdout.write(result.stdout ?? '');
        process.stderr.write(result.stderr ?? '');
        return false;
    }
    return true;
}

const dirs = sampleDirs();
if (dirs.length === 0) {
    console.log('ts-samples: no TypeScript samples found');
    process.exit(0);
}

if (write) {
    let failed = false;
    for (const dir of dirs) {
        const name = path.relative(galleryDir, dir);
        if (!runTsc(dir)) {
            console.error(`ts-samples: FAIL ${name}`);
            failed = true;
        } else {
            console.log(`ts-samples: wrote ${name}`);
        }
    }
    process.exit(failed ? 1 : 0);
}

const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'efx-ts-samples-'));
const failures = [];
try {
    for (const dir of dirs) {
        const name = path.relative(galleryDir, dir);
        const outDir = path.join(tmp, path.basename(dir));
        if (!runTsc(dir, outDir)) {
            failures.push(name);
            console.error(`ts-samples: FAIL ${name} (compile error)`);
            continue;
        }

        const emitted = jsFiles(outDir);
        const committed = jsFiles(dir);
        const emittedSet = new Set(emitted);
        let ok = true;

        for (const rel of emitted) {
            const actual = path.join(outDir, rel);
            const expected = path.join(dir, rel);
            if (!fs.existsSync(expected)) {
                console.error(`ts-samples: ${name}/${rel} is missing (run build:ts-samples)`);
                ok = false;
            } else if (!fs.readFileSync(actual).equals(fs.readFileSync(expected))) {
                console.error(`ts-samples: ${name}/${rel} is stale (run build:ts-samples)`);
                ok = false;
            }
        }
        for (const rel of committed) {
            if (!emittedSet.has(rel)) {
                console.error(`ts-samples: ${name}/${rel} has no TypeScript source`);
                ok = false;
            }
        }

        if (ok) {
            console.log(`ts-samples: ok ${name}`);
        } else {
            failures.push(name);
        }
    }
} finally {
    fs.rmSync(tmp, { recursive: true, force: true });
}

if (failures.length > 0) {
    console.error(`ts-samples: ${failures.length} sample(s) need regeneration`);
    process.exit(1);
}
