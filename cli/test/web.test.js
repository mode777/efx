import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import net from 'node:net';
import path from 'node:path';
import { startDevServer } from '../lib/web.js';
import { resolveProject } from '../lib/project.js';
import { readZipEntries, tempDir, rm, writeTree } from './helpers.js';

function webAssets(dir) {
    writeTree(dir, {
        'dev.html': fs.readFileSync(new URL('../web/dev.html', import.meta.url)),
        'play.html': fs.readFileSync(new URL('../web/play.html', import.meta.url)),
        'player_web.js': 'console.log("fake player");',
        'player_web.wasm': 'fake wasm',
        'player_web.data': 'fake data',
    });
    return dir;
}

function makeProject(dir) {
    writeTree(dir, {
        'efx.json': JSON.stringify({ root: 'game' }),
        'game/main.js': '// entry\n',
        'game/data.txt': 'hello\n',
    });
    return resolveProject(dir);
}

async function freePort() {
    return await new Promise((resolve) => {
        const s = net.createServer();
        s.listen(0, '127.0.0.1', () => {
            const port = s.address().port;
            s.close(() => resolve(port));
        });
    });
}

test('dev server serves the page, player, archive and health', async () => {
    const dir = tempDir();
    try {
        const project = makeProject(path.join(dir, 'game-root'));
        const webDir = webAssets(path.join(dir, 'web'));
        const server = await startDevServer({
            project,
            webDir,
            port: 0,
            watch: false,
            open: false,
            log: { info() {}, warn() {}, error() {} },
        });
        try {
            const base = `http://127.0.0.1:${server.port}`;
            const page = await (await fetch(base + '/')).text();
            assert.match(page, /\/game\.zip/);
            assert.match(page, /\/player\/player_web\.js/);
            const health = await (await fetch(base + '/__efx/health')).json();
            assert.equal(health.ok, true);
            const zip = Buffer.from(await (await fetch(base + '/game.zip')).arrayBuffer());
            assert.deepEqual(
                readZipEntries(zip).map((e) => e.name),
                ['data.txt', 'main.js']
            );
            const player = await (await fetch(base + '/player/player_web.js')).text();
            assert.match(player, /fake player/);
            assert.equal((await fetch(base + '/nope')).status, 404);
            assert.equal((await fetch(base + '/player/../secret')).status, 404);
        } finally {
            await server.close();
        }
    } finally {
        rm(dir);
    }
});

test('a rebuild changes the archive revision', async () => {
    const dir = tempDir();
    try {
        const project = makeProject(path.join(dir, 'game-root'));
        const webDir = webAssets(path.join(dir, 'web'));
        const server = await startDevServer({
            project,
            webDir,
            port: 0,
            watch: false,
            open: false,
            log: { info() {}, warn() {}, error() {} },
        });
        try {
            const before = server.buffer;
            fs.writeFileSync(path.join(project.root, 'data.txt'), 'changed\n');
            assert.equal(server.rebuild('test'), true);
            assert.notDeepEqual(server.buffer, before);
            assert.equal(server.rebuild('test'), false);
        } finally {
            await server.close();
        }
    } finally {
        rm(dir);
    }
});

test('watch mode emits a reload event', async () => {
    const dir = tempDir();
    try {
        const project = makeProject(path.join(dir, 'game-root'));
        const webDir = webAssets(path.join(dir, 'web'));
        const server = await startDevServer({
            project,
            webDir,
            port: 0,
            watch: true,
            open: false,
            log: { info() {}, warn() {}, error() {} },
        });
        try {
            const controller = new AbortController();
            const response = await fetch(`http://127.0.0.1:${server.port}/__efx/events`, {
                signal: controller.signal,
            });
            const reader = response.body.getReader();
            const decoder = new TextDecoder();
            let text = '';
            const read = (async () => {
                while (!text.includes('event: reload')) {
                    const { value, done } = await reader.read();
                    if (done) break;
                    text += decoder.decode(value, { stream: true });
                }
            })();
            await new Promise((r) => setTimeout(r, 100));
            fs.writeFileSync(path.join(project.root, 'data.txt'), 'changed again\n');
            await Promise.race([read, new Promise((_, reject) => setTimeout(() => reject(new Error('timeout')), 5000))]);
            controller.abort();
            assert.match(text, /event: reload/);
        } finally {
            await server.close();
        }
    } finally {
        rm(dir);
    }
});

test('port collisions are reported', async () => {
    const dir = tempDir();
    try {
        const project = makeProject(path.join(dir, 'game-root'));
        const webDir = webAssets(path.join(dir, 'web'));
        const port = await freePort();
        const blocker = net.createServer();
        await new Promise((r) => blocker.listen(port, '127.0.0.1', r));
        try {
            await assert.rejects(
                startDevServer({
                    project,
                    webDir,
                    port,
                    watch: false,
                    open: false,
                    log: { info() {}, warn() {}, error() {} },
                }),
                /already in use/
            );
        } finally {
            await new Promise((r) => blocker.close(r));
        }
    } finally {
        rm(dir);
    }
});
