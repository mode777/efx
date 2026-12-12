#!/usr/bin/env node
// Copy the Emscripten web player sidecars into the CLI package. The release
// job provides build-em/; a local build-web/ works too.

import fs from 'node:fs';
import path from 'node:path';
import url from 'node:url';

const here = path.dirname(url.fileURLToPath(import.meta.url));
const cliRoot = path.resolve(here, '..');
const repoRoot = path.resolve(cliRoot, '..');
const envDir = process.env.EFX_WEB_BUILD || path.join('build-web');
const source = path.isAbsolute(envDir) ? envDir : path.resolve(repoRoot, envDir);
const dest = path.join(cliRoot, 'web');
const files = ['player_web.js', 'player_web.wasm', 'player_web.data'];

if (!fs.existsSync(source)) {
    console.error(`prepare-web: build directory not found: ${source}`);
    process.exit(1);
}
const missing = files.filter((f) => !fs.existsSync(path.join(source, f)));
if (missing.length) {
    console.error(`prepare-web: missing build output(s): ${missing.join(', ')}`);
    process.exit(1);
}
fs.mkdirSync(dest, { recursive: true });
for (const file of files) {
    fs.copyFileSync(path.join(source, file), path.join(dest, file));
}
console.log(
    `prepare-web: copied ${files.join(', ')} from ${path.relative(repoRoot, source)} -> ${path.relative(repoRoot, dest)}`
);
