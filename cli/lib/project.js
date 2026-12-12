// Project discovery and the optional `efx.json` manifest. The manifest is
// CLI metadata only; the engine still sees a plain resource root with a
// `main.js` entry.

import fs from 'node:fs';
import path from 'node:path';
import { CliError } from './log.js';

const SAFE_NAME = /^[A-Za-z0-9._-]+$/;

export function sanitizeName(value) {
    const raw = String(value == null ? '' : value).trim();
    let out = raw.replace(/[^A-Za-z0-9._-]+/g, '-').replace(/^[.-]+|[.-]+$/g, '');
    if (!out || out === '.' || out === '..') out = 'game';
    return out;
}

export function isInside(root, target) {
    const rel = path.relative(path.resolve(root), path.resolve(target));
    return rel === '' || (!rel.startsWith('..') && !path.isAbsolute(rel));
}

function readJson(file, what) {
    let text;
    try {
        text = fs.readFileSync(file, 'utf8');
    } catch (err) {
        throw new CliError(`cannot read ${what} (${file}): ${err.message}`);
    }
    try {
        return JSON.parse(text);
    } catch (err) {
        throw new CliError(`invalid JSON in ${what} (${file}): ${err.message}`);
    }
}

function validateManifest(manifest, file) {
    if (manifest === null || typeof manifest !== 'object' || Array.isArray(manifest)) {
        throw new CliError(`invalid manifest ${file}: expected a JSON object`);
    }
    const fail = (msg) => {
        throw new CliError(`invalid manifest ${file}: ${msg}`);
    };
    if (manifest.name !== undefined && typeof manifest.name !== 'string') {
        fail('"name" must be a string');
    }
    if (manifest.root !== undefined && typeof manifest.root !== 'string') {
        fail('"root" must be a string');
    }
    if (manifest.build !== undefined && typeof manifest.build !== 'string') {
        fail('"build" must be a string');
    }
    if (manifest.version !== undefined && typeof manifest.version !== 'string') {
        fail('"version" must be a string');
    }
    if (manifest.player !== undefined && typeof manifest.player !== 'string') {
        fail('"player" must be a string');
    }
    if (manifest.exclude !== undefined) {
        if (!Array.isArray(manifest.exclude) ||
            manifest.exclude.some((p) => typeof p !== 'string')) {
            fail('"exclude" must be an array of strings');
        }
    }
    if (manifest.name !== undefined && !SAFE_NAME.test(manifest.name)) {
        fail('"name" may contain only letters, digits, ".", "_" and "-"');
    }
    if (manifest.root !== undefined) {
        const r = manifest.root;
        if (!r || path.isAbsolute(r) || r.split(/[\\/]+/).includes('..')) {
            fail('"root" must be a relative path inside the project');
        }
    }
}

function packageVersion(dir) {
    try {
        const pkg = readJson(path.join(dir, 'package.json'), 'package.json');
        return typeof pkg.version === 'string' ? pkg.version : null;
    } catch {
        return null;
    }
}

/**
 * Resolve a project directory into its manifest, resource root, entry script,
 * and artifact defaults. `requireMain` is false for commands that run the
 * build hook before the generated `main.js` exists.
 */
export function resolveProject(dir = process.cwd(), opts = {}) {
    const absolute = path.resolve(dir || process.cwd());
    const manifestPath = path.join(absolute, 'efx.json');
    let manifest = null;
    if (fs.existsSync(manifestPath)) {
        manifest = readJson(manifestPath, 'efx.json');
        validateManifest(manifest, manifestPath);
    }

    let root;
    if (manifest && typeof manifest.root === 'string' && manifest.root) {
        root = path.resolve(absolute, manifest.root);
        if (!isInside(absolute, root)) {
            throw new CliError(
                `efx.json root escapes the project directory: ${manifest.root}`
            );
        }
    } else if (fs.existsSync(path.join(absolute, 'main.js'))) {
        root = absolute;
    } else if (fs.existsSync(path.join(absolute, 'game', 'main.js'))) {
        root = path.join(absolute, 'game');
    } else if (manifest) {
        root = path.join(absolute, 'game');
    } else {
        root = absolute;
    }

    const mainPath = path.join(root, 'main.js');
    const mainExists = fs.existsSync(mainPath);
    if (opts.requireMain !== false && !mainExists) {
        throw new CliError(
            `no main.js in resource root: ${root}` +
                (manifest && manifest.build
                    ? ' (run the build hook or check efx.json "root")'
                    : '')
        );
    }

    const pkgVersion = packageVersion(absolute);
    const name = sanitizeName(manifest && manifest.name ? manifest.name : path.basename(absolute));
    const version =
        (manifest && manifest.version) ||
        pkgVersion ||
        '1.0.0';

    return {
        dir: absolute,
        manifestPath: fs.existsSync(manifestPath) ? manifestPath : null,
        manifest,
        root,
        mainPath,
        mainExists,
        name,
        version,
        build: manifest && manifest.build ? manifest.build : null,
        exclude: manifest && Array.isArray(manifest.exclude) ? manifest.exclude.slice() : [],
        player: manifest && manifest.player ? manifest.player : null,
    };
}

export function ensureMain(project) {
    if (!fs.existsSync(project.mainPath)) {
        throw new CliError(`no main.js in resource root: ${project.root}`);
    }
    project.mainExists = true;
    return project;
}

/** Convert a small gitignore-like glob into a regular expression. */
export function globToRegExp(pattern) {
    let p = String(pattern).replace(/\\/g, '/').replace(/^\.\//, '');
    if (p.endsWith('/')) p += '**';
    let re = '';
    for (let i = 0; i < p.length; i++) {
        const c = p[i];
        if (c === '*') {
            if (p[i + 1] === '*') {
                i++;
                if (p[i + 1] === '/') {
                    i++;
                    re += '(?:.*/)?';
                } else {
                    re += '.*';
                }
            } else {
                re += '[^/]*';
            }
        } else if (c === '?') {
            re += '[^/]';
        } else if ('\\.^$+()[]{}|'.includes(c)) {
            re += `\\${c}`;
        } else {
            re += c;
        }
    }
    return new RegExp(`^${re}$`);
}

export function matchesExclude(rel, patterns) {
    const normalized = String(rel).replace(/\\/g, '/');
    const base = normalized.split('/').pop();
    for (const pattern of patterns || []) {
        const regex = globToRegExp(pattern);
        if (regex.test(normalized)) return true;
        if (!String(pattern).includes('/') && regex.test(base)) return true;
    }
    return false;
}
