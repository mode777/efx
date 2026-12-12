import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { CliError, log } from '../log.js';
import { sanitizeName } from '../project.js';
import { cliRoot } from '../info.js';

const TEMPLATES = new Set(['blank', '3d', 'ts']);

function substitute(dir, vars) {
    const entries = fs.readdirSync(dir, { withFileTypes: true });
    for (const entry of entries) {
        const abs = path.join(dir, entry.name);
        if (entry.isDirectory()) {
            substitute(abs, vars);
            continue;
        }
        if (!entry.isFile()) continue;
        let text;
        try {
            text = fs.readFileSync(abs, 'utf8');
        } catch {
            continue;
        }
        if (!text.includes('{{')) continue;
        for (const [key, value] of Object.entries(vars)) {
            text = text.split(`{{${key}}}`).join(value);
        }
        fs.writeFileSync(abs, text);
    }
}

export function newCommand({
    dir,
    template = 'blank',
    install = true,
    cwd = process.cwd(),
    env = process.env,
    cliVersion = '0.1.0',
} = {}) {
    if (!dir) {
        throw new CliError('usage: efx new <dir> [--template blank|3d|ts] [--no-install]');
    }
    const target = path.resolve(cwd, dir);
    if (fs.existsSync(target)) {
        if (!fs.statSync(target).isDirectory()) {
            throw new CliError(`not a directory: ${target}`);
        }
        if (fs.readdirSync(target).length > 0) {
            throw new CliError(`refusing to overwrite a non-empty directory: ${target}`);
        }
    }
    if (!TEMPLATES.has(template)) {
        throw new CliError(
            `unknown template '${template}'; expected ${[...TEMPLATES].join(', ')}`
        );
    }
    const source = path.join(cliRoot, 'templates', template);
    if (!fs.existsSync(source)) {
        throw new CliError(`template is missing: ${source}`);
    }
    const name = sanitizeName(path.basename(target));
    fs.mkdirSync(target, { recursive: true });
    fs.cpSync(source, target, { recursive: true });
    substitute(target, { name, cliVersion });

    log.info(`[efx] created ${target} (${template} template)`);
    if (install) {
        const npm = process.platform === 'win32' ? 'npm.cmd' : 'npm';
        const result = spawnSync(npm, ['install'], {
            cwd: target,
            env,
            stdio: 'inherit',
            shell: process.platform === 'win32',
            windowsHide: true,
        });
        if (result.error || result.status !== 0) {
            throw new CliError(
                `project created, but npm install failed: ` +
                    `${result.error ? result.error.message : `exit status ${result.status}`}`
            );
        }
    }
    log.info(`[efx] next: cd ${dir} && ${install ? 'npm start' : 'npm install && npm start'}`);
    return 0;
}
