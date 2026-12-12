// Run a project natively or start the browser development server.

import path from 'node:path';
import { spawn } from 'node:child_process';
import { hostTarget } from './platform.js';
import { resolveProject, ensureMain } from './project.js';
import { runBuild } from './build.js';
import { resolveRuntime } from './runtime.js';
import { startDevServer } from './web.js';
import { playerVersion } from './info.js';
import { CliError, log } from './log.js';

function signalExitCode(signal) {
    const numbers = {
        SIGHUP: 1,
        SIGINT: 2,
        SIGQUIT: 3,
        SIGILL: 4,
        SIGTRAP: 5,
        SIGABRT: 6,
        SIGBUS: 7,
        SIGFPE: 8,
        SIGKILL: 9,
        SIGUSR1: 10,
        SIGSEGV: 11,
        SIGUSR2: 12,
        SIGPIPE: 13,
        SIGALRM: 14,
        SIGTERM: 15,
    };
    return 128 + (numbers[signal] || 1);
}

function windowedDisplayError(env) {
    if (process.platform === 'linux' && !env.DISPLAY) {
        return new CliError(
            'no X11 display (DISPLAY is not set); use --script for headless runs ' +
                'or start an X server'
        );
    }
    return null;
}

export function playerArgs(project, opts) {
    const extra = opts.passthrough || [];
    if (opts.script) {
        const script = path.resolve(project.dir, opts.script);
        return ['--script', script, '--root', project.root, ...extra];
    }
    if (opts.repl) {
        return ['--repl', project.root, ...extra];
    }
    return [project.root, ...extra];
}

export function runNative(opts = {}) {
    const project = resolveProject(path.resolve(opts.cwd || process.cwd(), opts.dir || '.'), {
        requireMain: false,
    });
    runBuild(project, { skip: opts.noBuild, env: opts.env });
    ensureMain(project);

    if (!opts.script && !opts.repl) {
        const displayError = windowedDisplayError(opts.env || process.env);
        if (displayError) throw displayError;
    }

    const target = hostTarget();
    if (!target) {
        throw new CliError(`unsupported host platform ${process.platform}-${process.arch}`);
    }
    const version = project.player || playerVersion(opts.env);
    const runtime = resolveRuntime({
        target,
        version,
        project,
        playerOverride: opts.player || (opts.env && opts.env.EFX_PLAYER_BIN) || null,
        cache: opts.cache,
        env: opts.env,
    });

    const args = playerArgs(project, opts);
    const shell =
        process.platform === 'win32' && /\.(cmd|bat)$/i.test(runtime.path);
    log.info(`[efx] ${runtime.path} ${args.map((a) => JSON.stringify(a)).join(' ')}`);

    return new Promise((resolve, reject) => {
        const child = spawn(runtime.path, args, {
            cwd: project.dir,
            env: opts.env || process.env,
            stdio: 'inherit',
            shell,
            windowsHide: true,
        });
        const forward = (signal) => {
            try {
                child.kill(signal);
            } catch {}
        };
        const signals = ['SIGINT', 'SIGTERM'];
        for (const signal of signals) process.on(signal, forward);
        const cleanup = () => {
            for (const signal of signals) process.off(signal, forward);
        };
        child.once('error', (err) => {
            cleanup();
            reject(new CliError(`failed to start player: ${err.message}`));
        });
        child.once('exit', (code, signal) => {
            cleanup();
            resolve(code == null ? signalExitCode(signal) : code);
        });
    });
}

export async function runWeb(opts = {}) {
    if (opts.repl) {
        throw new CliError('the REPL is desktop-only; --repl cannot be combined with --web');
    }
    if (opts.script) {
        throw new CliError('--script is desktop-only; --script cannot be combined with --web');
    }
    const project = resolveProject(path.resolve(opts.cwd || process.cwd(), opts.dir || '.'), {
        requireMain: false,
    });
    runBuild(project, { skip: opts.noBuild, env: opts.env });
    ensureMain(project);

    const port = opts.port == null ? 5173 : Number(opts.port);
    if (!Number.isInteger(port) || port < 0 || port > 65535) {
        throw new CliError(`invalid port: ${opts.port}`);
    }
    const host = opts.host || '127.0.0.1';
    if (host !== '127.0.0.1' && host !== 'localhost' && host !== '::1') {
        log.warn(`[efx] warning: binding to ${host} exposes the dev server on the network`);
    }

    const env = opts.env || process.env;
    const server = await startDevServer({
        project,
        webDir: opts.webDir || (env.EFX_WEB_DIR ? path.resolve(env.EFX_WEB_DIR) : undefined),
        port,
        host,
        open: !opts.noOpen,
        watch: opts.watch !== false,
        log,
    });
    log.info(`[efx] dev server: ${server.url} (Ctrl-C to stop)`);

    return new Promise((resolve) => {
        const stop = async (signal) => {
            process.off('SIGINT', onInt);
            process.off('SIGTERM', onTerm);
            await server.close();
            resolve(signal ? 0 : 0);
        };
        const onInt = () => stop('SIGINT');
        const onTerm = () => stop('SIGTERM');
        process.on('SIGINT', onInt);
        process.on('SIGTERM', onTerm);
    });
}
