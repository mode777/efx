import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { cliRoot, runCli, tempDir, rm, writeTree } from './helpers.js';

test('TypeScript template typechecks and emits game/main.js', () => {
    const dir = tempDir();
    try {
        const target = path.join(dir, 'ts-game');
        const created = runCli(['new', target, '--template', 'ts', '--no-install']);
        assert.equal(created.status, 0, created.stderr);

        // A game project installs efx-cli; the test only needs its ambient
        // type document, so create the minimal package shape instead of
        // touching the network.
        const packageDir = path.join(target, 'node_modules', 'efx-cli');
        fs.mkdirSync(packageDir, { recursive: true });
        fs.writeFileSync(
            path.join(packageDir, 'package.json'),
            JSON.stringify({ name: 'efx-cli', version: '0.1.0', types: 'efx.d.ts' })
        );
        fs.copyFileSync(
            path.join(cliRoot, '..', 'gallery', 'src', 'api', 'efx.d.ts'),
            path.join(packageDir, 'efx.d.ts')
        );

        const tsc = path.join(cliRoot, 'node_modules', 'typescript', 'bin', 'tsc');
        const result = spawnSync(process.execPath, [tsc, '-p', target], {
            cwd: target,
            encoding: 'utf8',
        });
        assert.equal(result.status, 0, result.stdout + result.stderr);
        const main = path.join(target, 'game', 'main.js');
        assert.ok(fs.existsSync(main));
        assert.match(fs.readFileSync(main, 'utf8'), /efx\.graphics\.drawMesh/);
    } finally {
        rm(dir);
    }
});
