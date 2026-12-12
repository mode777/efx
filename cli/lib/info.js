// Resolves the CLI package location and its release-stamped metadata. The
// source package.json carries a placeholder player version; the release
// staging script replaces it before `npm pack`.

import fs from 'node:fs';
import path from 'node:path';
import url from 'node:url';

export const cliRoot = path.resolve(
    path.dirname(url.fileURLToPath(import.meta.url)),
    '..'
);

export function readCliPackage() {
    return JSON.parse(
        fs.readFileSync(path.join(cliRoot, 'package.json'), 'utf8')
    );
}

export function cliVersion() {
    return readCliPackage().version;
}

export function playerVersion(env = process.env) {
    if (env.EFX_PLAYER_VERSION) {
        return env.EFX_PLAYER_VERSION;
    }
    const pkg = readCliPackage();
    const v = pkg.efx && pkg.efx.playerVersion;
    return typeof v === 'string' && v ? v : '0.0.0';
}

export function publishedTargets(env = process.env) {
    if (env.EFX_TARGETS) {
        return env.EFX_TARGETS.split(',')
            .map((s) => s.trim())
            .filter(Boolean);
    }
    const pkg = readCliPackage();
    const list = pkg.efx && pkg.efx.targets;
    return Array.isArray(list) ? list.slice() : [];
}

export function webDir(env = process.env) {
    return path.join(cliRoot, 'web');
}
