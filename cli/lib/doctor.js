// Diagnostic report for the CLI, runtime packages, cache, project, display,
// and dev-server port.

import fs from 'node:fs';
import net from 'node:net';
import path from 'node:path';
import { cliVersion, playerVersion as defaultPlayerVersion } from './info.js';
import { hostTarget, cacheDir, isPosix } from './platform.js';
import { resolveProject } from './project.js';
import { resolveRuntime } from './runtime.js';
import { CliError } from './log.js';

function checkPort(host, port) {
    return new Promise((resolve) => {
        const server = net.createServer();
        server.once('error', (err) => {
            resolve({ ok: false, detail: err.code || err.message });
        });
        server.listen(port, host, () => {
            server.close(() => resolve({ ok: true, detail: `free on ${host}:${port}` }));
        });
    });
}

export async function diagnose({
    dir = process.cwd(),
    env = process.env,
    platform = process.platform,
    arch = process.arch,
    port = 5173,
    playerOverride = env.EFX_PLAYER_BIN || null,
    cache = cacheDir({ env, platform }),
} = {}) {
    const checks = [];
    const add = (name, ok, detail, fatal = false) => {
        checks.push({ name, ok, detail, fatal: !ok && fatal });
    };

    const major = Number(process.versions.node.split('.')[0]);
    add('node', major >= 20, `${process.version} (requires >=20)`, true);

    const host = hostTarget(platform, arch);
    add('host', !!host, host || `${platform}-${arch} is not a published target`, true);

    let project = null;
    try {
        project = resolveProject(dir);
        add('project', true, `${project.name} -> ${project.root}`, true);
    } catch (err) {
        add('project', false, err.message, true);
    }

    const version =
        (project && project.player) || defaultPlayerVersion(env);
    add('player version', !!version, version || 'not configured', true);

    if (host && version) {
        try {
            const runtime = resolveRuntime({
                target: host,
                version,
                project,
                playerOverride,
                cache,
                env,
                allowFetch: false,
            });
            const executable = (() => {
                if (!isPosix(platform)) return true;
                try {
                    fs.accessSync(runtime.path, fs.constants.X_OK);
                    return true;
                } catch {
                    return false;
                }
            })();
            add(
                'player binary',
                executable,
                `${runtime.path} (${runtime.source})` +
                    (executable ? '' : ' — not executable'),
                true
            );
        } catch (err) {
            add('player binary', false, err.message, true);
        }
    } else if (host) {
        add('player binary', false, 'no runtime version configured', true);
    }

    try {
        fs.mkdirSync(cache, { recursive: true });
        fs.accessSync(cache, fs.constants.W_OK);
        add('cache', true, cache);
    } catch (err) {
        add('cache', false, `${cache}: ${err.message}`);
    }

    if (platform === 'linux') {
        add(
            'display',
            !!env.DISPLAY,
            env.DISPLAY ? `DISPLAY=${env.DISPLAY}` : 'DISPLAY is not set (windowed runs need X11)'
        );
    }

    const portCheck = await checkPort('127.0.0.1', port);
    add('dev port', portCheck.ok, portCheck.detail);

    return {
        checks,
        ok: checks.every((c) => !c.fatal),
        project,
        version,
    };
}

export async function doctorCommand({
    dir = process.cwd(),
    env = process.env,
    port = 5173,
    json = false,
    playerOverride = env.EFX_PLAYER_BIN || null,
    stdout = console.log,
} = {}) {
    const report = await diagnose({ dir, env, port, playerOverride });
    if (json) {
        stdout(JSON.stringify(report, null, 2));
    } else {
        for (const check of report.checks) {
            const mark = check.ok ? '[ok]' : check.fatal ? '[!!]' : '[  ]';
            stdout(`${mark} ${check.name}: ${check.detail}`);
        }
        stdout(`efx-cli ${cliVersion()} (nodes ${process.versions.node})`);
    }
    return report.ok ? 0 : 1;
}

export { CliError };
