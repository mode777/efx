// Optional project build hook (for TypeScript and other source formats).
// Runs before run/run --web/pack/export; a non-zero result stops the command.

import { spawnSync } from 'node:child_process';
import { CliError } from './log.js';

export function runBuild(project, opts = {}) {
    if (opts.skip || !project.build) {
        return { ran: false };
    }
    const result = spawnSync(project.build, {
        cwd: project.dir,
        env: opts.env || process.env,
        stdio: opts.stdio || 'inherit',
        shell: true,
        windowsHide: true,
    });
    if (result.error) {
        throw new CliError(`build hook failed to start: ${result.error.message}`);
    }
    if (result.status !== 0) {
        const detail = result.signal
            ? `terminated by ${result.signal}`
            : `exit status ${result.status}`;
        throw new CliError(`build hook failed (${detail}): ${project.build}`);
    }
    return { ran: true };
}
