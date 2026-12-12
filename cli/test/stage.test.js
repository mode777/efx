import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { cliRoot, tempDir, rm, fakePlayer } from './helpers.js';

const cli = path.join(cliRoot, 'scripts', 'stage-types.mjs');
const stage = path.join(cliRoot, 'scripts', 'stage-packages.mjs');
const check = path.join(cliRoot, 'scripts', 'check-packages.mjs');

test('stage-types --check detects drift and restores', () => {
    const dir = tempDir();
    try {
        const source = path.join(dir, 'source.d.ts');
        const dest = path.join(dir, 'dest.d.ts');
        fs.writeFileSync(source, '// canonical\n');
        const copy = spawnSync(
            process.execPath,
            [cli, '--source', source, '--dest', dest],
            { encoding: 'utf8' }
        );
        assert.equal(copy.status, 0, copy.stderr);
        const ok = spawnSync(
            process.execPath,
            [cli, '--source', source, '--dest', dest, '--check'],
            { encoding: 'utf8' }
        );
        assert.equal(ok.status, 0, ok.stderr);
        fs.appendFileSync(dest, '\n// drift\n');
        const bad = spawnSync(
            process.execPath,
            [cli, '--source', source, '--dest', dest, '--check'],
            { encoding: 'utf8' }
        );
        assert.notEqual(bad.status, 0);
        assert.match(bad.stderr, /out of date/);
    } finally {
        rm(dir);
    }
});

test('stage-packages builds publishable trees and check-packages rejects strays', () => {
    const dir = tempDir();
    try {
        const out = path.join(dir, 'npm');
        const web = path.join(dir, 'web');
        fs.mkdirSync(web, { recursive: true });
        for (const [file, body] of [
            ['dev.html', '<html></html>'],
            ['play.html', '<html></html>'],
            ['player_web.js', '// fake'],
            ['player_web.wasm', 'fake'],
            ['player_web.data', 'fake'],
        ]) {
            fs.writeFileSync(path.join(web, file), body);
        }
        const linux = fakePlayer(path.join(dir, 'players', 'linux'), { exitCode: 0 });
        const windows = fakePlayer(path.join(dir, 'players', 'win'), { exitCode: 0 });
        const staged = spawnSync(
            process.execPath,
            [
                stage,
                '--version',
                '1.2.3',
                '--out',
                out,
                '--web-dir',
                web,
                '--player',
                `linux-x64=${linux}`,
                '--player',
                `win32-x64=${windows}`,
            ],
            { encoding: 'utf8', cwd: cliRoot }
        );
        assert.equal(staged.status, 0, staged.stderr + staged.stdout);
        assert.ok(fs.existsSync(path.join(out, 'efx-cli', 'package.json')));
        assert.ok(fs.existsSync(path.join(out, 'efx-player-linux-x64', 'player')));
        assert.ok(fs.existsSync(path.join(out, 'efx-player-win32-x64', 'player.exe')));
        const pkg = JSON.parse(fs.readFileSync(path.join(out, 'efx-cli', 'package.json'), 'utf8'));
        assert.equal(pkg.efx.playerVersion, '1.2.3');
        assert.deepEqual(pkg.efx.targets, ['linux-x64', 'win32-x64']);
        assert.equal(pkg.optionalDependencies['efx-player-linux-x64'], '1.2.3');

        const good = spawnSync(process.execPath, [check, '--dir', out], { encoding: 'utf8' });
        assert.equal(good.status, 0, good.stderr);

        fs.writeFileSync(path.join(out, 'efx-cli', 'stray.txt'), 'oops');
        const bad = spawnSync(process.execPath, [check, '--dir', out], { encoding: 'utf8' });
        assert.notEqual(bad.status, 0);
        assert.match(bad.stderr, /unexpected file stray\.txt/);
    } finally {
        rm(dir);
    }
});
