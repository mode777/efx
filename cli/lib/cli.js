// Command dispatch and argument parsing. Each command returns an exit code
// (or a promise resolving to one); user-facing failures are CliErrors.

import { parseArgs } from 'node:util';
import { CliError, EXIT_ERROR, EXIT_OK, EXIT_USAGE, formatError } from './log.js';
import { cliVersion, playerVersion } from './info.js';
import { newCommand } from './commands/new.js';
import { initCommand } from './commands/init.js';
import { runCommand } from './commands/run.js';
import { packCommand } from './commands/pack.js';
import { exportCommand } from './commands/export.js';
import { doctorCmd } from './commands/doctor.js';

export const HELP = `efx-cli ${cliVersion()} — EFX development tool

usage:
  efx new <dir> [--template blank|3d|ts] [--no-install]
  efx init [dir]
  efx run [dir] [--script <file> | --repl] [--player <file>] [--no-build] [-- <args>]
  efx run [dir] --web [--port <n>] [--host <addr>] [--open|--no-open] [--no-watch]
  efx pack [dir] [--out <file|dir>] [--name <name>] [--no-build]
  efx export [dir] --platform <target|all> [--arch <arch>] [--out <dir>]
             [--name <name>] [--version <version>] [--player <file>] [--no-build]
  efx doctor [dir] [--json] [--port <n>]

targets:
  host, linux-x64, linux-arm64, win32-x64, win32-arm64,
  darwin-x64, darwin-arm64, macos, web, all

The CLI is a development tool. Games remain plain resource roots with a
main.js; the player is a prebuilt native binary and is never compiled by the
CLI. See cli/README.md.
`;

function usageError(message) {
    return new CliError(`${message}\n\n${HELP}`, EXIT_USAGE);
}

function parse(command, args, options) {
    try {
        return parseArgs({
            args,
            options,
            allowPositionals: true,
            strict: true,
        });
    } catch (err) {
        throw usageError(`${command}: ${err.message}`);
    }
}

export async function main(argv = process.argv.slice(2), io = {}) {
    const stdout = io.stdout || ((...args) => console.log(...args));
    const stderr = io.stderr || ((...args) => console.error(...args));
    const cwd = io.cwd || process.cwd();
    const env = io.env || process.env;

    if (argv.length === 0 || argv[0] === 'help' || argv[0] === '--help' || argv[0] === '-h') {
        stdout(HELP);
        return EXIT_OK;
    }
    if (argv[0] === '--version' || argv[0] === '-v' || argv[0] === 'version') {
        stdout(`efx-cli ${cliVersion()} (player ${playerVersion(env)})`);
        return EXIT_OK;
    }

    const command = argv[0];
    const rest = argv.slice(1);

    try {
        switch (command) {
            case 'new': {
                const { values, positionals } = parse(command, rest, {
                    template: { type: 'string' },
                    'no-install': { type: 'boolean' },
                    help: { type: 'boolean' },
                });
                if (values.help) {
                    stdout(HELP);
                    return EXIT_OK;
                }
                return newCommand({
                    dir: positionals[0],
                    template: values.template || 'blank',
                    install: !values['no-install'],
                    cwd,
                    env,
                    cliVersion: cliVersion(),
                });
            }
            case 'init': {
                const { values, positionals } = parse(command, rest, {
                    help: { type: 'boolean' },
                });
                if (values.help) {
                    stdout(HELP);
                    return EXIT_OK;
                }
                return initCommand({
                    dir: positionals[0] || '.',
                    cwd,
                    cliVersion: cliVersion(),
                });
            }
            case 'run': {
                const split = rest.indexOf('--');
                const before = split >= 0 ? rest.slice(0, split) : rest;
                const passthrough = split >= 0 ? rest.slice(split + 1) : [];
                const { values, positionals } = parse(command, before, {
                    web: { type: 'boolean' },
                    script: { type: 'string' },
                    repl: { type: 'boolean' },
                    port: { type: 'string' },
                    host: { type: 'string' },
                    open: { type: 'boolean' },
                    'no-open': { type: 'boolean' },
                    'no-watch': { type: 'boolean' },
                    'no-build': { type: 'boolean' },
                    player: { type: 'string' },
                    help: { type: 'boolean' },
                });
                if (values.help) {
                    stdout(HELP);
                    return EXIT_OK;
                }
                return runCommand({
                    dir: positionals[0] || '.',
                    web: !!values.web,
                    script: values.script,
                    repl: !!values.repl,
                    port: values.port,
                    host: values.host,
                    open: !!values.open,
                    noOpen: !!values['no-open'],
                    watch: !values['no-watch'],
                    noBuild: !!values['no-build'],
                    player: values.player,
                    passthrough,
                    cwd,
                    env,
                });
            }
            case 'pack': {
                const { values, positionals } = parse(command, rest, {
                    out: { type: 'string' },
                    name: { type: 'string' },
                    'no-build': { type: 'boolean' },
                    help: { type: 'boolean' },
                });
                if (values.help) {
                    stdout(HELP);
                    return EXIT_OK;
                }
                return packCommand({
                    dir: positionals[0] || '.',
                    out: values.out,
                    name: values.name,
                    noBuild: !!values['no-build'],
                    cwd,
                    env,
                });
            }
            case 'export': {
                const { values, positionals } = parse(command, rest, {
                    platform: { type: 'string' },
                    arch: { type: 'string' },
                    out: { type: 'string' },
                    name: { type: 'string' },
                    version: { type: 'string' },
                    player: { type: 'string' },
                    'no-build': { type: 'boolean' },
                    help: { type: 'boolean' },
                });
                if (values.help) {
                    stdout(HELP);
                    return EXIT_OK;
                }
                return exportCommand({
                    dir: positionals[0] || '.',
                    platform: values.platform,
                    arch: values.arch,
                    out: values.out,
                    name: values.name,
                    version: values.version,
                    player: values.player,
                    noBuild: !!values['no-build'],
                    cwd,
                    env,
                });
            }
            case 'doctor': {
                const { values, positionals } = parse(command, rest, {
                    json: { type: 'boolean' },
                    port: { type: 'string' },
                    help: { type: 'boolean' },
                });
                if (values.help) {
                    stdout(HELP);
                    return EXIT_OK;
                }
                return doctorCmd({
                    dir: positionals[0] || '.',
                    env,
                    port: values.port ? Number(values.port) : 5173,
                    json: !!values.json,
                    playerOverride: env.EFX_PLAYER_BIN || null,
                    stdout,
                });
            }
            default:
                throw usageError(`unknown command '${command}'`);
        }
    } catch (err) {
        if (err instanceof CliError) {
            stderr(`efx: ${err.message}`);
            return err.code || EXIT_ERROR;
        }
        stderr(`efx: ${formatError(err)}`);
        return EXIT_ERROR;
    }
}
