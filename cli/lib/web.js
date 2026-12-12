// Local browser development server. It packs the resource root into the same
// zip the player consumes, serves the bundled web player, and reloads the
// page when the archive changes. A reload is the reset: the engine has no
// live teardown path (ADR 0030).

import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import crypto from 'node:crypto';
import { spawn } from 'node:child_process';
import { packProject } from './pack.js';
import { CliError } from './log.js';
import { cliRoot } from './info.js';

const PLAYER_FILES = new Set(['player_web.js', 'player_web.wasm', 'player_web.data']);

export function checkWebAssets(dir = path.join(cliRoot, 'web')) {
    const missing = [...PLAYER_FILES].filter((f) => !fs.existsSync(path.join(dir, f)));
    if (missing.length) {
        throw new CliError(
            `web player assets are missing from ${dir}: ${missing.join(', ')}. ` +
                `Run "npm --prefix cli run stage:web" or use a released CLI package.`
        );
    }
    return dir;
}

function send(res, status, type, body) {
    res.writeHead(status, {
        'content-type': type,
        'cache-control': 'no-store',
        'content-length': Buffer.byteLength(body),
    });
    res.end(body);
}

export function startDevServer({
    project,
    webDir = path.join(cliRoot, 'web'),
    port = 5173,
    host = '127.0.0.1',
    open = false,
    watch = true,
    log = console,
    pack = packProject,
} = {}) {
    if (!project) throw new CliError('startDevServer requires a project');
    checkWebAssets(webDir);

    const first = pack(project);
    let state = {
        buffer: first.buffer,
        hash: crypto.createHash('sha1').update(first.buffer).digest('hex'),
        rev: 1,
    };
    const clients = new Set();
    let closed = false;
    let rebuildTimer = null;
    let watchers = [];
    let pollTimer = null;

    const rebuild = (reason = 'change') => {
        if (closed) return false;
        try {
            const packed = pack(project);
            const hash = crypto.createHash('sha1').update(packed.buffer).digest('hex');
            if (state && state.hash === hash) return false;
            state = { buffer: packed.buffer, hash, rev: state ? state.rev + 1 : 1 };
            log.info(`[efx] ${reason}: ${packed.size} bytes (rev ${state.rev})`);
            for (const res of clients) {
                try {
                    res.write(`event: reload\ndata: ${state.rev}\n\n`);
                } catch {
                    clients.delete(res);
                }
            }
            return true;
        } catch (err) {
            log.error(`[efx] rebuild failed: ${err.message}`);
            for (const res of clients) {
                try {
                    res.write(`event: error\ndata: ${JSON.stringify(err.message)}\n\n`);
                } catch {
                    clients.delete(res);
                }
            }
            return false;
        }
    };

    const schedule = () => {
        if (rebuildTimer) clearTimeout(rebuildTimer);
        rebuildTimer = setTimeout(() => {
            rebuildTimer = null;
            rebuild('change');
        }, 120);
    };

    const server = http.createServer((req, res) => {
        const url = new URL(req.url || '/', `http://${req.headers.host || 'localhost'}`);
        const pathname = decodeURIComponent(url.pathname);

        if (pathname === '/__efx/events') {
            res.writeHead(200, {
                'content-type': 'text/event-stream',
                'cache-control': 'no-cache',
                connection: 'keep-alive',
            });
            res.write('retry: 1000\n\n');
            clients.add(res);
            req.on('close', () => clients.delete(res));
            return;
        }

        if (pathname === '/__efx/log') {
            if (req.method !== 'POST') {
                send(res, 405, 'text/plain;charset=utf-8', 'method not allowed\n');
                return;
            }
            let body = '';
            req.setEncoding('utf8');
            req.on('data', (chunk) => {
                if (body.length < 64 * 1024) body += chunk;
            });
            req.on('end', () => {
                const text = body.trim();
                if (text) log.error(`[efx] ${text}`);
                res.writeHead(204, { 'cache-control': 'no-store' });
                res.end();
            });
            return;
        }

        if (pathname === '/__efx/health') {
            send(
                res,
                200,
                'application/json',
                JSON.stringify({ ok: true, rev: state ? state.rev : 0 }) + '\n'
            );
            return;
        }

        if (pathname === '/' || pathname === '/index.html') {
            const page = path.join(webDir, 'dev.html');
            if (!fs.existsSync(page)) {
                send(res, 500, 'text/plain;charset=utf-8', 'dev page missing\n');
                return;
            }
            send(res, 200, 'text/html;charset=utf-8', fs.readFileSync(page));
            return;
        }

        if (pathname === '/game.zip') {
            const buffer = state ? state.buffer : Buffer.alloc(0);
            res.writeHead(200, {
                'content-type': 'application/zip',
                'cache-control': 'no-store',
                'content-length': buffer.length,
            });
            res.end(buffer);
            return;
        }

        if (pathname.startsWith('/player/')) {
            const name = path.basename(pathname.slice('/player/'.length));
            if (!PLAYER_FILES.has(name)) {
                send(res, 404, 'text/plain;charset=utf-8', 'not found\n');
                return;
            }
            const file = path.join(webDir, name);
            if (!fs.existsSync(file)) {
                send(res, 404, 'text/plain;charset=utf-8', 'not found\n');
                return;
            }
            const type =
                name.endsWith('.wasm')
                    ? 'application/wasm'
                    : name.endsWith('.js')
                      ? 'text/javascript;charset=utf-8'
                      : 'application/octet-stream';
            send(res, 200, type, fs.readFileSync(file));
            return;
        }

        send(res, 404, 'text/plain;charset=utf-8', 'not found\n');
    });

    const startWatching = () => {
        if (!watch) return;
        const onWatchError = (err) => {
            log.warn(`[efx] file watching unavailable (${err.message}); falling back to polling`);
            for (const w of watchers) {
                try {
                    w.close();
                } catch {}
            }
            watchers = [];
            if (!pollTimer) {
                pollTimer = setInterval(() => rebuild('poll'), 750);
            }
        };
        try {
            watchers.push(fs.watch(project.root, { recursive: true }, schedule));
            if (project.manifestPath) {
                watchers.push(fs.watch(project.manifestPath, schedule));
            }
        } catch (err) {
            onWatchError(err);
        }
    };

    log.info(`[efx] initial archive: ${first.size} bytes`);
    startWatching();

    return new Promise((resolve, reject) => {
        const onError = (err) => {
            if (err && err.code === 'EADDRINUSE') {
                reject(
                    new CliError(
                        `port ${port} is already in use on ${host}; pass --port <n>`
                    )
                );
            } else {
                reject(err);
            }
        };
        server.once('error', onError);
        server.listen(port, host, () => {
            server.removeListener('error', onError);
            const address = server.address();
            const actualPort = typeof address === 'object' && address ? address.port : port;

            if (open) {
                openBrowser(`http://${host === '0.0.0.0' ? '127.0.0.1' : host}:${actualPort}/`, log);
            }

            resolve({
                port: actualPort,
                host,
                url: `http://${host}:${actualPort}/`,
                server,
                get rev() {
                    return state ? state.rev : 0;
                },
                get buffer() {
                    return state ? state.buffer : Buffer.alloc(0);
                },
                rebuild,
                async close() {
                    if (closed) return;
                    closed = true;
                    if (rebuildTimer) clearTimeout(rebuildTimer);
                    if (pollTimer) clearInterval(pollTimer);
                    for (const w of watchers) {
                        try {
                            w.close();
                        } catch {}
                    }
                    for (const res of clients) {
                        try {
                            res.end();
                        } catch {}
                    }
                    clients.clear();
                    await new Promise((done) => server.close(done));
                },
            });
        });
    });
}

export function openBrowser(url, log = console) {
    const platform = process.platform;
    let command;
    let args;
    if (platform === 'darwin') {
        command = 'open';
        args = [url];
    } else if (platform === 'win32') {
        command = 'cmd';
        args = ['/c', 'start', '', url];
    } else {
        command = 'xdg-open';
        args = [url];
    }
    try {
        const child = spawn(command, args, {
            stdio: 'ignore',
            detached: true,
            windowsHide: true,
        });
        child.on('error', () => log.info(`Open ${url} in your browser.`));
        child.unref();
    } catch {
        log.info(`Open ${url} in your browser.`);
    }
}
