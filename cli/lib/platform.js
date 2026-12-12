// Target ids, runtime package names, artifact names, and cache locations.
// Target ids use npm's process.platform/process.arch spellings so the same
// value works as a package suffix, an os/cpu check, and a CLI argument.

import os from 'node:os';
import path from 'node:path';
import { CliError } from './log.js';

export const NATIVE_TARGETS = Object.freeze({
    'linux-x64': { os: 'linux', cpu: 'x64' },
    'linux-arm64': { os: 'linux', cpu: 'arm64' },
    'win32-x64': { os: 'win32', cpu: 'x64' },
    'win32-arm64': { os: 'win32', cpu: 'arm64' },
    'darwin-x64': { os: 'darwin', cpu: 'x64' },
    'darwin-arm64': { os: 'darwin', cpu: 'arm64' },
});

export const WEB_TARGET = 'web';

export function isNativeTarget(id) {
    return Object.prototype.hasOwnProperty.call(NATIVE_TARGETS, id);
}

export function nativeTargetIds() {
    return Object.keys(NATIVE_TARGETS);
}

export function hostTarget(platform = process.platform, arch = process.arch) {
    const id = `${platform}-${arch}`;
    return isNativeTarget(id) ? id : null;
}

export function resolveTarget(id, opts = {}) {
    const value = id == null || id === '' ? 'host' : String(id);
    if (value === WEB_TARGET) {
        return WEB_TARGET;
    }
    if (value === 'host') {
        const host = hostTarget(opts.platform, opts.arch);
        if (!host) {
            throw new CliError(
                `unsupported host platform ${opts.platform || process.platform}-` +
                    `${opts.arch || process.arch}`
            );
        }
        return host;
    }
    if (value === 'macos' || value === 'mac') {
        // Friendly alias: honour --arch when given, otherwise prefer the host
        // architecture on macOS and Apple Silicon elsewhere.
        if (opts.arch && opts.arch !== 'universal') {
            const id = `darwin-${opts.arch}`;
            if (isNativeTarget(id)) return id;
        }
        if (opts.platform === 'darwin' && opts.arch === 'x64') {
            return 'darwin-x64';
        }
        if (opts.platform === 'darwin' && opts.arch === 'arm64') {
            return 'darwin-arm64';
        }
        return 'darwin-arm64';
    }
    if (isNativeTarget(value)) {
        return value;
    }
    throw new CliError(
        `unknown target '${value}'; expected host, ${nativeTargetIds().join(', ')}, ` +
            `macos, or ${WEB_TARGET}`
    );
}

export function runtimePackage(target) {
    if (!isNativeTarget(target)) {
        throw new CliError(`target '${target}' has no native runtime package`);
    }
    return `efx-player-${target}`;
}

export function binaryName(target) {
    if (!isNativeTarget(target)) {
        throw new CliError(`target '${target}' has no native runtime binary`);
    }
    return target.startsWith('win32-') ? 'player.exe' : 'player';
}

export function artifactName(name, target) {
    if (target === WEB_TARGET) {
        return name;
    }
    if (!isNativeTarget(target)) {
        throw new CliError(`target '${target}' has no artifact shape`);
    }
    if (target.startsWith('win32-')) return `${name}.exe`;
    if (target.startsWith('darwin-')) return `${name}.app`;
    return name;
}

export function platformLabel(target) {
    if (target === WEB_TARGET) return 'web';
    return `${NATIVE_TARGETS[target].os}-${NATIVE_TARGETS[target].cpu}`;
}

export function cacheDir({
    env = process.env,
    platform = process.platform,
    home = os.homedir(),
} = {}) {
    if (env.EFX_CACHE_DIR) {
        return path.resolve(env.EFX_CACHE_DIR);
    }
    if (platform === 'win32') {
        const base = env.LOCALAPPDATA || path.join(home, 'AppData', 'Local');
        return path.join(base, 'efx', 'Cache');
    }
    if (platform === 'darwin') {
        return path.join(home, 'Library', 'Caches', 'efx');
    }
    const base = env.XDG_CACHE_HOME || path.join(home, '.cache');
    return path.join(base, 'efx');
}

export function isPosix(platform = process.platform) {
    return platform !== 'win32';
}
