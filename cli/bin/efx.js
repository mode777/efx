#!/usr/bin/env node
import { main } from '../lib/cli.js';

main(process.argv.slice(2)).then(
    (code) => {
        process.exitCode = code;
    },
    (err) => {
        console.error(`efx: ${err && err.message ? err.message : String(err)}`);
        process.exitCode = 1;
    }
);
