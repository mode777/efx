// Fetch a platform runtime package through the npm CLI. Using npm (rather
// than a hand-written registry/tar client) inherits registry selection,
// authentication, proxies, and integrity verification.

import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { binaryName, cacheDir, isPosix, runtimePackage } from './platform.js';
import { CliError } from './log.js';

export function runtimeCachePath(cacheRoot, target, version) {
    const pkg = runtimePackage(target);
    return path.join(cacheRoot, version, target, 'node_modules', pkg, binaryName(target));
}

function ensureExecutable(file) {
    if (!isPosix()) return;
    try {
        fs.accessSync(file, fs.constants.X_OK);
    } catch {
        try {
            fs.chmodSync(file, 0o755);
            fs.accessSync(file, fs.constants.X_OK);
        } catch {
            throw new CliError(`runtime binary is not executable: ${file}`);
        }
    }
}

export function readInstalledRuntime(pkgDir, target, expectedVersion) {
    const pkgJsonPath = path.join(pkgDir, 'package.json');
    let pkg;
    try {
        pkg = JSON.parse(fs.readFileSync(pkgJsonPath, 'utf8'));
    } catch (err) {
        throw new CliError(`cannot read runtime metadata ${pkgJsonPath}: ${err.message}`);
    }
    if (expectedVersion && pkg.version !== expectedVersion) {
        throw new CliError(
            `runtime version mismatch: expected ${expectedVersion}, found ${pkg.version}`
        );
    }
    const format =
        pkg.efx && typeof pkg.efx.payloadFormat === 'number'
            ? pkg.efx.payloadFormat
            : null;
    if (format !== null && format !== 1) {
        throw new CliError(
            `runtime ${pkg.name || pkgDir} uses unsupported payload format ${format}`
        );
    }
    const bin = path.join(pkgDir, binaryName(target));
    if (!fs.existsSync(bin)) {
        throw new CliError(`runtime package has no ${binaryName(target)}: ${pkgDir}`);
    }
    ensureExecutable(bin);
    return {
        path: bin,
        version: pkg.version || expectedVersion || 'unknown',
        source: 'installed',
        packageName: pkg.name || path.basename(pkgDir),
    };
}

export function fetchRuntime({
    target,
    version,
    cache = cacheDir(),
    env = process.env,
    npmBin = env.EFX_NPM_BIN || (process.platform === 'win32' ? 'npm.cmd' : 'npm'),
    log = console,
} = {}) {
    if (!target || !version) {
        throw new CliError('fetchRuntime requires a target and version');
    }
    const pkg = runtimePackage(target);
    const dest = path.join(cache, version, target);
    const cached = runtimeCachePath(cache, target, version);
    if (fs.existsSync(cached)) {
        return readInstalledRuntime(path.join(dest, 'node_modules', pkg), target, version);
    }

    fs.mkdirSync(path.dirname(dest), { recursive: true });
    const tmp = `${dest}.tmp-${process.pid}-${Date.now()}-${Math.random()
        .toString(36)
        .slice(2)}`;
    try {
        const args = [
            'install',
            '--prefix',
            tmp,
            '--no-save',
            '--ignore-scripts',
            '--no-audit',
            '--no-fund',
            `${pkg}@${version}`,
        ];
        const result = spawnSync(npmBin, args, {
            cwd: path.dirname(dest),
            env,
            stdio: 'inherit',
            shell: process.platform === 'win32' && /\.(cmd|bat)$/i.test(npmBin),
            windowsHide: true,
        });
        if (result.error) {
            throw new Error(result.error.message);
        }
        if (result.status !== 0) {
            throw new Error(`npm exited with status ${result.status}`);
        }
        const fetched = path.join(tmp, 'node_modules', pkg);
        const runtime = readInstalledRuntime(fetched, target, version);
        fs.rmSync(dest, { recursive: true, force: true });
        fs.renameSync(tmp, dest);
        const finalBin = runtimeCachePath(cache, target, version);
        ensureExecutable(finalBin);
        return {
            path: finalBin,
            version,
            source: 'fetched',
            packageName: pkg,
        };
    } catch (err) {
        fs.rmSync(tmp, { recursive: true, force: true });
        throw new CliError(
            `could not fetch ${pkg}@${version} for ${target}: ${err.message}. ` +
                `Install it explicitly or check the npm registry configuration.`
        );
    }
}
