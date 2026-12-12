import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {
    artifactName,
    hostTarget,
} from '../lib/platform.js';
import {
    fakePlayer,
    readZipEntries,
    runCli,
    tempDir,
    rm,
    writeTree,
} from './helpers.js';

test('help, version and unknown commands', () => {
    const help = runCli(['--help']);
    assert.equal(help.status, 0);
    assert.match(help.stdout, /usage:/);
    const version = runCli(['--version']);
    assert.equal(version.status, 0);
    assert.match(version.stdout, /efx-cli \d/);
    const unknown = runCli(['frobnicate']);
    assert.equal(unknown.status, 2);
    assert.match(unknown.stderr, /unknown command/);
});

test('new scaffolds the blank, 3d and TypeScript templates', () => {
    const dir = tempDir();
    try {
        for (const [template, file] of [
            ['blank', 'game/main.js'],
            ['3d', 'game/main.js'],
            ['ts', 'src/main.ts'],
        ]) {
            const target = path.join(dir, template);
            const result = runCli(['new', target, '--template', template, '--no-install']);
            assert.equal(result.status, 0, result.stderr);
            assert.ok(fs.existsSync(path.join(target, file)));
            assert.ok(fs.existsSync(path.join(target, 'efx.json')));
            const pkg = fs.readFileSync(path.join(target, 'package.json'), 'utf8');
            assert.ok(!pkg.includes('{{'));
            assert.match(pkg, new RegExp(path.basename(target)));
        }
        const tsconfig = fs.readFileSync(
            path.join(dir, 'ts', 'tsconfig.json'),
            'utf8'
        );
        assert.match(tsconfig, /"types": \["efx-cli"\]/);
    } finally {
        rm(dir);
    }
});

test('new refuses a non-empty directory', () => {
    const dir = tempDir();
    try {
        writeTree(dir, { 'existing/x': 'x' });
        const result = runCli(['new', dir, '--no-install']);
        assert.notEqual(result.status, 0);
        assert.match(result.stderr, /non-empty/);
    } finally {
        rm(dir);
    }
});

test('init preserves an existing main.js and adds metadata', () => {
    const dir = tempDir();
    try {
        writeTree(dir, { 'main.js': 'KEEP-ME\n' });
        const result = runCli(['init', dir]);
        assert.equal(result.status, 0, result.stderr);
        assert.equal(fs.readFileSync(path.join(dir, 'main.js'), 'utf8'), 'KEEP-ME\n');
        assert.ok(fs.existsSync(path.join(dir, 'efx.json')));
        const pkg = JSON.parse(fs.readFileSync(path.join(dir, 'package.json'), 'utf8'));
        assert.equal(pkg.scripts.start, 'efx run');
        assert.ok(pkg.devDependencies['efx-cli']);
    } finally {
        rm(dir);
    }
});

test('pack command writes a deterministic archive', () => {
    const dir = tempDir();
    try {
        writeTree(dir, {
            'efx.json': JSON.stringify({ name: 'demo', root: 'game' }),
            'game/main.js': '// entry\n',
            'game/data.txt': 'hello\n',
            'game/package.json': '{}',
        });
        const first = runCli(['pack', dir]);
        assert.equal(first.status, 0, first.stderr);
        const zip = path.join(dir, 'dist', 'demo.zip');
        assert.ok(fs.existsSync(zip));
        const before = fs.readFileSync(zip);
        const second = runCli(['pack', dir]);
        assert.equal(second.status, 0, second.stderr);
        assert.deepEqual(fs.readFileSync(zip), before);
        assert.deepEqual(
            readZipEntries(before).map((e) => e.name),
            ['data.txt', 'main.js']
        );
    } finally {
        rm(dir);
    }
});

function projectForRun(dir) {
    writeTree(dir, {
        'efx.json': JSON.stringify({ root: 'game' }),
        'game/main.js': '// entry\n',
        'tests/boot.js': '// script\n',
    });
}

test('the manifest build hook runs before packing and stops on failure', () => {
    const dir = tempDir();
    try {
        writeTree(dir, {
            'efx.json': JSON.stringify({
                name: 'demo',
                root: 'game',
                build: 'node build.mjs',
            }),
            'game/main.js': '// entry\n',
            'build.mjs': "import fs from 'node:fs'; fs.writeFileSync('game/generated.txt','ok\\n');\n",
        });
        const first = runCli(['pack', dir]);
        assert.equal(first.status, 0, first.stderr);
        const zip = fs.readFileSync(path.join(dir, 'dist', 'demo.zip'));
        assert.ok(readZipEntries(zip).some((e) => e.name === 'generated.txt'));

        fs.writeFileSync(path.join(dir, 'build.mjs'), 'process.exit(4);\n');
        const second = runCli(['pack', dir]);
        assert.notEqual(second.status, 0);
        assert.match(second.stderr, /build hook failed/);
    } finally {
        rm(dir);
    }
});

test('run launches the player directly and passes native modes', () => {
    const dir = tempDir();
    try {
        const project = path.join(dir, 'project');
        projectForRun(project);
        const player = fakePlayer(path.join(dir, 'player'));
        const env = { EFX_PLAYER_BIN: player, DISPLAY: ':0' };

        const windowed = runCli(['run', project, '--no-build'], { env });
        assert.equal(windowed.status, 0, windowed.stderr);
        assert.match(windowed.stdout, /FAKE_PLAYER/);
        assert.match(windowed.stdout, /game/);

        const script = runCli(
            ['run', project, '--script', 'tests/boot.js', '--no-build'],
            { env }
        );
        assert.equal(script.status, 0, script.stderr);
        assert.match(script.stdout, /--script/);
        assert.match(script.stdout, /tests[\\/]boot\.js/);
        assert.match(script.stdout, /--root/);

        const repl = runCli(['run', project, '--repl', '--no-build'], { env });
        assert.equal(repl.status, 0, repl.stderr);
        assert.match(repl.stdout, /--repl/);

        const extra = runCli(['run', project, '--no-build', '--', '--foo', 'bar'], {
            env,
        });
        assert.equal(extra.status, 0, extra.stderr);
        assert.match(extra.stdout, /--foo/);
        assert.match(extra.stdout, /bar/);
    } finally {
        rm(dir);
    }
});

test('web/native mode conflicts are rejected before launching', () => {
    const dir = tempDir();
    try {
        const project = path.join(dir, 'project');
        projectForRun(project);
        const player = fakePlayer(path.join(dir, 'player'));
        const env = { EFX_PLAYER_BIN: player, DISPLAY: ':0' };
        for (const args of [
            ['run', project, '--web', '--repl'],
            ['run', project, '--web', '--script', 'tests/boot.js'],
        ]) {
            const result = runCli(args, { env });
            assert.notEqual(result.status, 0);
            assert.match(result.stderr, /desktop-only/);
        }
    } finally {
        rm(dir);
    }
});

test('export writes the host artifact through the CLI', () => {
    const dir = tempDir();
    try {
        const project = path.join(dir, 'project');
        writeTree(project, {
            'efx.json': JSON.stringify({ name: 'demo', root: 'game' }),
            'game/main.js': '// entry\n',
        });
        const player = fakePlayer(path.join(dir, 'player'));
        const target = hostTarget();
        const out = path.join(dir, 'out');
        const result = runCli(
            ['export', project, '--platform', 'host', '--player', player, '--out', out],
            { env: { DISPLAY: ':0' } }
        );
        assert.equal(result.status, 0, result.stderr);
        assert.ok(fs.existsSync(path.join(out, target, artifactName('demo', target))));
    } finally {
        rm(dir);
    }
});

test('web export writes a static site', () => {
    const dir = tempDir();
    try {
        const project = path.join(dir, 'project');
        writeTree(project, {
            'efx.json': JSON.stringify({ name: 'demo', root: 'game' }),
            'game/main.js': '// entry\n',
        });
        const web = path.join(dir, 'web');
        writeTree(web, {
            'play.html': '<script src="./player_web.js"></script>',
            'player_web.js': '// fake',
            'player_web.wasm': 'fake',
            'player_web.data': 'fake',
        });
        const out = path.join(dir, 'out');
        const result = runCli(
            ['export', project, '--platform', 'web', '--out', out],
            { env: { EFX_WEB_DIR: web } }
        );
        assert.equal(result.status, 0, result.stderr);
        assert.ok(fs.existsSync(path.join(out, 'web', 'index.html')));
        assert.ok(fs.existsSync(path.join(out, 'web', 'game.zip')));
    } finally {
        rm(dir);
    }
});
