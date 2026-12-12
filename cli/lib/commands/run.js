import { runNative, runWeb } from '../run.js';

export function runCommand(opts = {}) {
    if (opts.web) {
        return runWeb(opts);
    }
    return runNative(opts);
}
