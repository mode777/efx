import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { cliRoot, tempDir, rm, writeTree } from './helpers.js';

function have(command) {
    return spawnSync(command, ['--version'], { stdio: 'ignore' }).status === 0;
}

test('a real exported artifact boots without arguments', (t) => {
    const player = process.env.EFX_E2E_PLAYER;
    if (!player || !fs.existsSync(player)) {
        t.skip('EFX_E2E_PLAYER is not set');
        return;
    }
    if (process.platform !== 'linux') {
        t.skip('the boot e2e is gated on Linux + Xvfb');
        return;
    }
    const dir = tempDir();
    try {
        const project = path.join(dir, 'game');
        const fixture = path.join(cliRoot, '..', 'tests', 'fixtures', 'standalone_game');
        fs.mkdirSync(path.join(project, 'game'), { recursive: true });
        for (const file of ['main.js', 'data.txt']) {
            fs.copyFileSync(
                path.join(fixture, file),
                path.join(project, 'game', file)
            );
        }
        writeTree(project, {
            'efx.json': JSON.stringify({ name: 'standalone', root: 'game' }),
        });

        const out = path.join(dir, 'out');
        const exported = spawnSync(
            process.execPath,
            [
                path.join(cliRoot, 'bin', 'efx.js'),
                'export',
                project,
                '--platform',
                'host',
                '--player',
                player,
                '--out',
                out,
            ],
            { encoding: 'utf8', timeout: 30000 }
        );
        assert.equal(exported.status, 0, exported.stderr + exported.stdout);

        const artifact = path.join(out, 'linux-x64', 'standalone');
        assert.ok(fs.existsSync(artifact));
        const work = path.join(dir, 'unrelated');
        fs.mkdirSync(work);
        const args = fs.existsSync('/usr/bin/xvfb-run') || have('xvfb-run')
            ? ['xvfb-run', '-a', artifact]
            : process.env.DISPLAY
              ? [artifact]
              : null;
        if (!args) {
            t.skip('no display and no xvfb-run');
            return;
        }
        const run = spawnSync(args[0], args.slice(1), {
            cwd: work,
            encoding: 'utf8',
            timeout: 30000,
            env: { ...process.env, LIBGL_ALWAYS_SOFTWARE: '1' },
        });
        assert.equal(run.status, 0, run.stdout + run.stderr);
        assert.match(run.stdout, /standalone-game-ok/);

        const packed = spawnSync(
            process.execPath,
            [path.join(cliRoot, 'bin', 'efx.js'), 'pack', project],
            { encoding: 'utf8', timeout: 30000 }
        );
        assert.equal(packed.status, 0, packed.stderr + packed.stdout);
        const zip = path.join(project, 'dist', 'standalone.zip');
        assert.ok(fs.existsSync(zip));
        const zipArgs = fs.existsSync('/usr/bin/xvfb-run') || have('xvfb-run')
            ? ['xvfb-run', '-a', player, zip]
            : process.env.DISPLAY
              ? [player, zip]
              : null;
        if (zipArgs) {
            const zipRun = spawnSync(zipArgs[0], zipArgs.slice(1), {
                cwd: work,
                encoding: 'utf8',
                timeout: 30000,
                env: { ...process.env, LIBGL_ALWAYS_SOFTWARE: '1' },
            });
            assert.equal(zipRun.status, 0, zipRun.stdout + zipRun.stderr);
            assert.match(zipRun.stdout, /standalone-game-ok/);
        }
    } finally {
        rm(dir);
    }
});

test('a real player runs a script through efx run --script', (t) => {
    const player = process.env.EFX_E2E_PLAYER;
    if (!player || !fs.existsSync(player)) {
        t.skip('EFX_E2E_PLAYER is not set');
        return;
    }
    const dir = tempDir();
    try {
        writeTree(dir, {
            'game/main.js': '// entry\n',
            'tests/boot.js': 'efx.log("e2e-script-ok"); efx.quit(0);\n',
        });
        const result = spawnSync(
            process.execPath,
            [
                path.join(cliRoot, 'bin', 'efx.js'),
                'run',
                dir,
                '--script',
                'tests/boot.js',
                '--player',
                player,
                '--no-build',
            ],
            { encoding: 'utf8', timeout: 30000 }
        );
        assert.equal(result.status, 0, result.stderr + result.stdout);
        assert.match(result.stdout, /e2e-script-ok/);
    } finally {
        rm(dir);
    }
});
