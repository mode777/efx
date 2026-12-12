// Small logging and error types shared by the commands. The CLI is a
// developer tool: user-facing failures are one-line diagnostics, not stacks.

export const EXIT_OK = 0;
export const EXIT_ERROR = 1;
export const EXIT_USAGE = 2;

export class CliError extends Error {
    constructor(message, code = EXIT_ERROR) {
        super(message);
        this.name = 'CliError';
        this.code = code;
    }
}

export function fail(message, code = EXIT_ERROR) {
    throw new CliError(message, code);
}

export function formatError(err) {
    if (err instanceof CliError) {
        return err.message;
    }
    if (err && typeof err.message === 'string' && err.message) {
        return err.message;
    }
    return String(err);
}

export const log = {
    info(...args) {
        console.log(...args);
    },
    warn(...args) {
        console.warn(...args);
    },
    error(...args) {
        console.error(...args);
    },
};
