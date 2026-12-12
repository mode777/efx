import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import { diagnose, doctorCommand } from '../lib/doctor.js';
import { tempDir, rm, writeTree, fakePlayer, runCli } from './helpers.js';

function project(dir) {
    writeTree(dir, {
        'efx.json': JSON.stringify({ root: 'game', player: '1.2.3' }),
        'game/main.js': '// entry\n',
    });
    return dir;
}

test('doctor reports a healthy project with a local player', async () => {
    const dir = tempDir();
    try {
        const root = project(path.join(dir, 'project'));
        const player = fakePlayer(path.join(dir, 'player'));
        const report = await diagnose({
            dir: root,
            playerOverride: player,
            env: { DISPLAY: ':0' },
            port: 0,
            cache: path.join(dir, 'cache'),
        });
        assert.equal(report.ok, true);
        const binary = report.checks.find((c) => c.name === 'player binary');
        assert.equal(binary.ok, true);
        assert.match(binary.detail, /override/);
        assert.equal(report.checks.find((c) => c.name === 'project').ok, true);
    } finally {
        rm(dir);
    }
});

test('doctor fails when the runtime is missing', async () => {
    const dir = tempDir();
    try {
        const root = project(path.join(dir, 'project'));
        const report = await diagnose({
            dir: root,
            env: { DISPLAY: ':0' },
            port: 0,
            cache: path.join(dir, 'cache'),
            playerOverride: null,
        });
        assert.equal(report.ok, false);
        assert.equal(report.checks.find((c) => c.name === 'player binary').fatal, true);
    } finally {
        rm(dir);
    }
});

test('doctor CLI emits JSON and uses the override environment', () => {
    const dir = tempDir();
    try {
        const root = project(path.join(dir, 'project'));
        const player = fakePlayer(path.join(dir, 'player'));
        const good = runCli(['doctor', root, '--json', '--port', '0'], {
            env: { EFX_PLAYER_BIN: player, DISPLAY: ':0', EFX_CACHE_DIR: path.join(dir, 'cache') },
        });
        assert.equal(good.status, 0, good.stderr);
        const parsed = JSON.parse(good.stdout);
        assert.equal(parsed.ok, true);
        const bad = runCli(['doctor', root, '--json', '--port', '0'], {
            env: { EFX_PLAYER_BIN: '', DISPLAY: ':0', EFX_CACHE_DIR: path.join(dir, 'cache') },
        });
        assert.notEqual(bad.status, 0);
    } finally {
        rm(dir);
    }
});
