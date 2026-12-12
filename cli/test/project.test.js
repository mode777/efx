import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {
    resolveProject,
    ensureMain,
    matchesExclude,
    globToRegExp,
    sanitizeName,
} from '../lib/project.js';
import { tempDir, rm, writeTree } from './helpers.js';

test('manifest root and defaults', () => {
    const dir = tempDir();
    try {
        writeTree(dir, {
            'efx.json': JSON.stringify({ name: 'my-game', root: 'game', version: '2.0.0' }),
            'game/main.js': '// entry\n',
        });
        const p = resolveProject(dir);
        assert.equal(p.name, 'my-game');
        assert.equal(p.version, '2.0.0');
        assert.equal(p.root, path.join(dir, 'game'));
        assert.equal(p.mainExists, true);
    } finally {
        rm(dir);
    }
});

test('bare directory with main.js is a project', () => {
    const dir = tempDir();
    try {
        writeTree(dir, { 'main.js': '// bare\n' });
        const p = resolveProject(dir);
        assert.equal(p.root, dir);
        assert.equal(p.name, path.basename(dir));
    } finally {
        rm(dir);
    }
});

test('game/main.js is detected without a manifest', () => {
    const dir = tempDir();
    try {
        writeTree(dir, { 'game/main.js': '// nested\n' });
        const p = resolveProject(dir);
        assert.equal(p.root, path.join(dir, 'game'));
    } finally {
        rm(dir);
    }
});

test('missing main.js and escaping roots are rejected', () => {
    const dir = tempDir();
    try {
        writeTree(dir, { 'efx.json': JSON.stringify({ root: 'game' }) });
        assert.throws(() => resolveProject(dir), /no main\.js/);
        const p = resolveProject(dir, { requireMain: false });
        assert.equal(p.mainExists, false);
        assert.throws(() => ensureMain(p), /no main\.js/);
    } finally {
        rm(dir);
    }

    const other = tempDir();
    try {
        writeTree(other, { 'efx.json': JSON.stringify({ root: '../escape' }) });
        assert.throws(() => resolveProject(other), /inside the project|escapes/);
    } finally {
        rm(other);
    }
});

test('name sanitisation and exclusion globs', () => {
    assert.equal(sanitizeName('My Game!'), 'My-Game');
    assert.equal(sanitizeName('..'), 'game');
    assert.equal(globToRegExp('**/*.psd').test('art/hero.psd'), true);
    assert.equal(matchesExclude('art/hero.psd', ['**/*.psd']), true);
    assert.equal(matchesExclude('data/keep.json', ['**/*.psd']), false);
    assert.equal(matchesExclude('tmp/a.txt', ['tmp/']), true);
    assert.equal(matchesExclude('src/main.js', ['*.js']), true);
});
