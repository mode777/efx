import test from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import {
    artifactName,
    binaryName,
    cacheDir,
    hostTarget,
    resolveTarget,
    runtimePackage,
} from '../lib/platform.js';

test('host targets map npm platform/arch spellings', () => {
    assert.equal(hostTarget('linux', 'x64'), 'linux-x64');
    assert.equal(hostTarget('linux', 'arm64'), 'linux-arm64');
    assert.equal(hostTarget('win32', 'x64'), 'win32-x64');
    assert.equal(hostTarget('darwin', 'arm64'), 'darwin-arm64');
    assert.equal(hostTarget('freebsd', 'x64'), null);
});

test('resolveTarget handles host, macos, web and rejects unknown ids', () => {
    assert.equal(resolveTarget('host', { platform: 'linux', arch: 'x64' }), 'linux-x64');
    assert.equal(resolveTarget('web'), 'web');
    assert.equal(
        resolveTarget('macos', { platform: 'linux', arch: 'arm64' }),
        'darwin-arm64'
    );
    assert.equal(
        resolveTarget('macos', { platform: 'darwin', arch: 'x64' }),
        'darwin-x64'
    );
    assert.throws(() => resolveTarget('plan9-x64'), /unknown target/);
});

test('runtime and artifact naming', () => {
    assert.equal(runtimePackage('linux-x64'), 'efx-player-linux-x64');
    assert.equal(binaryName('win32-x64'), 'player.exe');
    assert.equal(binaryName('linux-x64'), 'player');
    assert.equal(artifactName('MyGame', 'win32-x64'), 'MyGame.exe');
    assert.equal(artifactName('MyGame', 'linux-x64'), 'MyGame');
    assert.equal(artifactName('MyGame', 'darwin-arm64'), 'MyGame.app');
});

test('cache directory follows the platform and honours EFX_CACHE_DIR', () => {
    const linux = cacheDir({
        env: { XDG_CACHE_HOME: '/cache with spaces' },
        platform: 'linux',
        home: '/home/user',
    });
    assert.equal(linux, path.join('/cache with spaces', 'efx'));
    assert.equal(
        cacheDir({ env: { EFX_CACHE_DIR: '/explicit' }, platform: 'linux', home: '/home/u' }),
        path.resolve('/explicit')
    );
    assert.match(
        cacheDir({ env: { LOCALAPPDATA: 'C:\\Users\\u\\AppData\\Local' }, platform: 'win32', home: 'C:\\Users\\u' }),
        /efx/
    );
    assert.match(
        cacheDir({ env: {}, platform: 'darwin', home: '/Users/u' }),
        /Library[\\/]Caches[\\/]efx/
    );
});
