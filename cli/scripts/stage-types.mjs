#!/usr/bin/env node
// Copy the canonical script-facing type document into the CLI package. The
// gallery declaration is the single source of truth; --check fails on drift
// so the packaged types cannot silently diverge.

import fs from 'node:fs';
import path from 'node:path';
import url from 'node:url';

const here = path.dirname(url.fileURLToPath(import.meta.url));
const cliRoot = path.resolve(here, '..');
const repoRoot = path.resolve(cliRoot, '..');
function arg(name, fallback) {
    const i = process.argv.indexOf(name);
    return i >= 0 && i + 1 < process.argv.length ? process.argv[i + 1] : fallback;
}
const source = path.resolve(
    arg('--source', path.join(repoRoot, 'gallery', 'src', 'api', 'efx.d.ts'))
);
const dest = path.resolve(arg('--dest', path.join(cliRoot, 'efx.d.ts')));
const check = process.argv.includes('--check');

if (!fs.existsSync(source)) {
    console.error(`stage-types: canonical declaration not found: ${source}`);
    process.exit(1);
}
const wanted = fs.readFileSync(source);
if (check) {
    if (!fs.existsSync(dest)) {
        console.error(`stage-types: missing ${dest} (run stage-types without --check)`);
        process.exit(1);
    }
    const current = fs.readFileSync(dest);
    if (!current.equals(wanted)) {
        console.error(`stage-types: ${dest} is out of date; run npm --prefix cli run stage:types`);
        process.exit(1);
    }
    console.error(`stage-types: ${dest} is current`);
    process.exit(0);
}
fs.copyFileSync(source, dest);
console.error(`stage-types: copied ${path.relative(repoRoot, source)} -> ${path.relative(repoRoot, dest)}`);
