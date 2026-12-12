import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { exportProject, resolveExportTargets } from '../lib/export.js';
import { packProject } from '../lib/pack.js';
import { resolveProject } from '../lib/project.js';
import { readFooter, FOOTER_SIZE } from '../lib/payload.js';
import { runtimePackage, tempDir, rm, writeTree, readZipEntries } from './helpers.js';

function project(dir) {
    writeTree(dir, {
        'efx.json': JSON.stringify({ name: 'demo', root: 'game', version: '2.0.0' }),
        'game/main.js': '// entry\n',
        'game/data.txt': 'hello\n',
    });
    return resolveProject(dir);
}

function webAssets(dir) {
    writeTree(dir, {
        'play.html': fs.readFileSync(new URL('../web/play.html', import.meta.url)),
        'player_web.js': '// fake player\n',
        'player_web.wasm': 'fake wasm',
        'player_web.data': 'fake data',
    });
    return dir;
}

test('host export writes the player + zip + footer', () => {
    const dir = tempDir();
    try {
        const p = project(path.join(dir, 'project'));
        const player = Buffer.from('FAKE-PLAYER-BYTES');
        const out = path.join(dir, 'dist');
        const cache = path.join(dir, 'cache');
        runtimePackage(path.join(cache, '1.2.3', 'linux-x64'), 'linux-x64', '1.2.3', {
            binary: player,
        });
        const result = exportProject({
            project: p,
            targets: ['linux-x64'],
            outDir: out,
            playerVersion: '1.2.3',
            cache,
            pack: (x) => packProject(x),
        });
        const artifact = fs.readFileSync(path.join(out, 'linux-x64', 'demo'));
        assert.ok(artifact.subarray(0, player.length).equals(player));
        const footer = readFooter(artifact.subarray(-FOOTER_SIZE), artifact.length);
        assert.equal(footer.size, artifact.length - player.length - FOOTER_SIZE);
        const zip = artifact.subarray(player.length, artifact.length - FOOTER_SIZE);
        assert.deepEqual(readZipEntries(zip).map((e) => e.name), ['data.txt', 'main.js']);
        assert.equal(result.outputs[0].target, 'linux-x64');
        if (process.platform !== 'win32') {
            assert.ok(fs.statSync(path.join(out, 'linux-x64', 'demo')).mode & 0o100);
        }
    } finally {
        rm(dir);
    }
});

function writeTempPlayer(dir, bytes) {
    const file = path.join(dir, 'local-player');
    fs.writeFileSync(file, bytes);
    if (process.platform !== 'win32') fs.chmodSync(file, 0o755);
    return file;
}

test('macOS export uses a cache runtime and a minimal app bundle', () => {
    const dir = tempDir();
    try {
        const p = project(path.join(dir, 'project'));
        const cache = path.join(dir, 'cache');
        runtimePackage(path.join(cache, '1.2.3', 'darwin-arm64'), 'darwin-arm64', '1.2.3');
        const out = path.join(dir, 'dist');
        exportProject({
            project: p,
            targets: ['darwin-arm64'],
            outDir: out,
            playerVersion: '1.2.3',
            cache,
            pack: (x) => packProject(x),
        });
        const app = path.join(out, 'darwin-arm64', 'demo.app');
        const exe = path.join(app, 'Contents', 'MacOS', 'demo');
        const plist = path.join(app, 'Contents', 'Info.plist');
        assert.ok(fs.existsSync(exe));
        if (process.platform !== 'win32') {
            assert.ok(fs.statSync(exe).mode & 0o100);
        }
        const text = fs.readFileSync(plist, 'utf8');
        assert.match(text, /CFBundleExecutable/);
        assert.match(text, /<string>demo<\/string>/);
        assert.match(text, /CFBundleIdentifier/);
        assert.match(text, /org\.efx\.demo/);
        assert.match(text, /CFBundleShortVersionString/);
        assert.match(text, /2\.0\.0/);
    } finally {
        rm(dir);
    }
});

test('web export writes a static directory', () => {
    const dir = tempDir();
    try {
        const p = project(path.join(dir, 'project'));
        const out = path.join(dir, 'dist');
        const webDir = webAssets(path.join(dir, 'web'));
        exportProject({
            project: p,
            targets: ['web'],
            outDir: out,
            playerVersion: '1.2.3',
            webDir,
            pack: (x) => packProject(x),
        });
        const web = path.join(out, 'web');
        assert.ok(fs.existsSync(path.join(web, 'index.html')));
        assert.ok(fs.existsSync(path.join(web, 'player_web.js')));
        assert.ok(fs.existsSync(path.join(web, 'game.zip')));
        assert.match(fs.readFileSync(path.join(web, 'index.html'), 'utf8'), /game\.zip/);
    } finally {
        rm(dir);
    }
});

test('target selection handles all and rejects unknown targets', () => {
    assert.deepEqual(
        resolveExportTargets({ platform: 'all', published: ['linux-x64', 'win32-x64'] }),
        ['linux-x64', 'win32-x64']
    );
    assert.throws(() => resolveExportTargets({ platform: 'all', published: [] }), /no published/);
    assert.throws(() => resolveExportTargets({ platform: 'plan9-x64' }), /unknown target/);
});

test('a failed multi-target export leaves no partial artifact', () => {
    const dir = tempDir();
    try {
        const p = project(path.join(dir, 'project'));
        const out = path.join(dir, 'dist');
        assert.throws(
            () =>
                exportProject({
                    project: p,
                    targets: ['linux-x64', 'win32-x64'],
                    outDir: out,
                    playerVersion: '1.2.3',
                    playerOverride: writeTempPlayer(dir, Buffer.from('x')),
                    pack: (x) => packProject(x),
                }),
            /only one native target/
        );
        assert.equal(fs.existsSync(path.join(out, 'linux-x64')), false);
        assert.equal(fs.existsSync(path.join(out, 'win32-x64')), false);
    } finally {
        rm(dir);
    }
});
