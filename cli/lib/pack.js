// Deterministic resource-root packing. Tooling metadata, npm data, source
// formats, and editor noise are excluded; the archive contains the files the
// player would see in the directory root.

import fs from 'node:fs';
import path from 'node:path';
import { makeZip } from './zip.js';
import { isInside, matchesExclude, sanitizeName } from './project.js';
import { MAX_ARCHIVE_BYTES } from './payload.js';
import { CliError } from './log.js';

const SKIP_DIRS = new Set([
    '.git',
    '.hg',
    '.svn',
    'node_modules',
    'dist',
    '.tmp',
    '__pycache__',
    '.cache',
]);

const SKIP_FILES = new Set([
    'efx.json',
    'package.json',
    'package-lock.json',
    'npm-shrinkwrap.json',
    'tsconfig.json',
    'README.md',
    'CREDITS.md',
    '.gitignore',
    '.gitattributes',
    '.DS_Store',
    'Thumbs.db',
    'desktop.ini',
]);

const SKIP_EXTENSIONS = ['.ts', '.tsx', '.map', '.pyc', '.tsbuildinfo'];

function shouldSkipName(name, isDir) {
    if (name.startsWith('.')) return true;
    if (isDir) return SKIP_DIRS.has(name);
    return SKIP_FILES.has(name) || SKIP_EXTENSIONS.some((ext) => name.endsWith(ext));
}

export function collectProjectFiles(project, opts = {}) {
    const maxBytes = opts.maxBytes || MAX_ARCHIVE_BYTES;
    const root = path.resolve(project.root);
    const entries = [];
    const seenDirs = new Set();
    let total = 0;

    const walk = (dir, rel) => {
        const realDir = fs.realpathSync(dir);
        if (seenDirs.has(realDir)) return;
        seenDirs.add(realDir);

        const dirents = fs.readdirSync(dir, { withFileTypes: true }).sort((a, b) =>
            a.name < b.name ? -1 : a.name > b.name ? 1 : 0
        );
        for (const dirent of dirents) {
            const abs = path.join(dir, dirent.name);
            const childRel = rel ? `${rel}/${dirent.name}` : dirent.name;
            const isDir = dirent.isDirectory();
            if (shouldSkipName(dirent.name, isDir)) continue;
            if (matchesExclude(childRel, project.exclude)) continue;
            if (opts.skipAbsolute && opts.skipAbsolute.has(path.resolve(abs))) continue;

            let stat;
            try {
                stat = dirent.isSymbolicLink() ? fs.statSync(abs) : null;
            } catch {
                continue;
            }

            if (dirent.isSymbolicLink()) {
                const real = fs.realpathSync(abs);
                if (!isInside(root, real)) {
                    throw new CliError(
                        `refusing to pack a symlink outside the resource root: ${childRel}`
                    );
                }
                if (stat.isDirectory()) {
                    walk(real, childRel);
                } else if (stat.isFile()) {
                    total += stat.size;
                    if (total > maxBytes) {
                        throw new CliError(
                            `resource root exceeds the ${maxBytes}-byte archive cap`
                        );
                    }
                    entries.push({ name: childRel, data: fs.readFileSync(real) });
                }
                continue;
            }

            if (isDir) {
                walk(abs, childRel);
                continue;
            }
            if (!dirent.isFile()) continue;

            const size = fs.statSync(abs).size;
            total += size;
            if (total > maxBytes) {
                throw new CliError(
                    `resource root exceeds the ${maxBytes}-byte archive cap`
                );
            }
            entries.push({ name: childRel, data: fs.readFileSync(abs) });
        }
    };

    walk(root, '');
    if (!entries.some((e) => e.name === 'main.js')) {
        throw new CliError(`no main.js in resource root: ${root}`);
    }
    return { entries, total };
}

export function packProject(project, opts = {}) {
    const { entries, total } = collectProjectFiles(project, opts);
    const buffer = makeZip(entries);
    if (buffer.length > (opts.maxBytes || MAX_ARCHIVE_BYTES)) {
        throw new CliError(
            `packed archive exceeds the ${opts.maxBytes || MAX_ARCHIVE_BYTES}-byte cap`
        );
    }
    return { buffer, entries, size: buffer.length, total };
}

export function packOutputPath(project, opts = {}) {
    const name = sanitizeName(opts.name || project.name);
    if (!opts.out) {
        return path.join(project.dir, 'dist', `${name}.zip`);
    }
    const out = path.resolve(opts.out);
    if (out.toLowerCase().endsWith('.zip')) return out;
    return path.join(out, `${name}.zip`);
}

export function packToFile(project, opts = {}) {
    const file = packOutputPath(project, opts);
    const skipAbsolute = new Set([path.resolve(file)]);
    const packed = packProject(project, { ...opts, skipAbsolute });
    fs.mkdirSync(path.dirname(file), { recursive: true });
    const tmp = `${file}.tmp-${process.pid}-${Date.now()}`;
    try {
        fs.writeFileSync(tmp, packed.buffer);
        fs.renameSync(tmp, file);
    } catch (err) {
        fs.rmSync(tmp, { force: true });
        throw new CliError(`cannot write ${file}: ${err.message}`);
    }
    return { ...packed, path: file };
}
