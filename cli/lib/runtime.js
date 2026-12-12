// Resolve the player binary for a target: explicit local override, installed
// host optional dependency, per-user cache, then an exact-version npm fetch.

import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
import { binaryName, cacheDir, runtimePackage } from './platform.js';
import { CliError } from './log.js';
import { fetchRuntime, readInstalledRuntime, runtimeCachePath } from './fetch.js';

const require = createRequire(import.meta.url);

export function resolveRuntime({
    target,
    version,
    project = null,
    playerOverride = null,
    searchPaths = null,
    cache = cacheDir(),
    env = process.env,
    allowFetch = true,
    fetchImpl = fetchRuntime,
} = {}) {
    if (!target) {
        throw new CliError('resolveRuntime requires a target');
    }
    if (!version) {
        throw new CliError('resolveRuntime requires a runtime version');
    }
    const override = playerOverride || env.EFX_PLAYER_BIN || null;
    if (override) {
        const file = path.resolve(override);
        if (!fs.existsSync(file)) {
            throw new CliError(`player binary not found: ${file}`);
        }
        try {
            if (process.platform !== 'win32') {
                fs.accessSync(file, fs.constants.X_OK);
            }
        } catch {
            throw new CliError(`player binary is not executable: ${file}`);
        }
        return { path: file, version: 'local', source: 'override', packageName: null };
    }

    const pkg = runtimePackage(target);
    const libDir = path.dirname(fileURLToPath(import.meta.url));
    const paths =
        searchPaths ||
        [libDir, project && project.dir].filter(Boolean);

    try {
        const pkgJson = require.resolve(`${pkg}/package.json`, { paths });
        const runtime = readInstalledRuntime(path.dirname(pkgJson), target, version);
        runtime.source = 'installed';
        return runtime;
    } catch (err) {
        // Not installed, or installed at another version. Fall through to the
        // exact-version cache/fetch path; do not hide a real format error.
        if (err instanceof CliError && /unsupported payload format/.test(err.message)) {
            throw err;
        }
    }

    const cached = runtimeCachePath(cache, target, version);
    if (fs.existsSync(cached)) {
        return readInstalledRuntime(
            path.join(cache, version, target, 'node_modules', pkg),
            target,
            version
        );
    }

    if (!allowFetch) {
        throw new CliError(
            `player runtime ${pkg}@${version} is not installed or cached for ${target}. ` +
                `Run without --no-fetch or install ${pkg}@${version}.`
        );
    }

    return fetchImpl({ target, version, cache, env });
}

export { runtimeCachePath, binaryName };
