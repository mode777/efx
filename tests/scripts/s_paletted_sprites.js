// paletted sprites: indexed ImageData/texture format rules, fixed palette
// table, per-draw palette options, indexed PNG loader, and material rejection.
// Runs identically on the desktop --script runtime and the web bridge.
function kind(fn) {
    try {
        fn();
        return 'none';
    } catch (e) {
        if (e instanceof TypeError) return 'TypeError';
        if (e instanceof RangeError) return 'RangeError';
        if (e instanceof Error) return 'Error';
        return 'other';
    }
}

// Indexed image format and texture sampling rules.
const idx = efx.graphics.createImageData(2, 2, new Uint8Array([0, 1, 2, 3]),
                                          { format: 'indexed8' });
if (idx.width !== 2 || idx.height !== 2) throw new Error('indexed dims');
if (kind(() => efx.graphics.createImageData(2, 2, new Uint8Array(3),
                                             { format: 'indexed8' })) !== 'RangeError')
    throw new Error('indexed length');
if (kind(() => efx.graphics.createImageData(1, 1, new Uint8Array(4),
                                             { format: 'rgb565' })) !== 'RangeError')
    throw new Error('bad format');

const tex = efx.graphics.createTexture(idx);
if (tex.width !== 2 || tex.height !== 2) throw new Error('indexed tex dims');
if (kind(() => efx.graphics.createTexture(idx, { filter: 'linear' })) !== 'TypeError')
    throw new Error('linear indexed accepted');
if (kind(() => efx.graphics.createTexture(idx, { mipmaps: true })) !== 'TypeError')
    throw new Error('mipmapped indexed accepted');
const dyn = efx.graphics.createTexture(idx, { dynamic: true });
dyn.update(efx.graphics.createImageData(2, 2, new Uint8Array([3, 2, 1, 0]),
                                         { format: 'indexed8' }));
if (kind(() => dyn.update(efx.graphics.createImageData(2, 2, new Uint8Array(16))))
    !== 'TypeError') throw new Error('format-mismatched update accepted');

// Fixed palette table validation.
const colors = [];
for (let i = 0; i < 256; i++) colors.push([i / 255, (255 - i) / 255, 0.25, 1]);
efx.graphics.setPalette(1, colors);
if (kind(() => efx.graphics.setPalette(-1, colors)) !== 'RangeError')
    throw new Error('palette index range');
if (kind(() => efx.graphics.setPalette(256, colors)) !== 'RangeError')
    throw new Error('palette index range 2');
if (kind(() => efx.graphics.setPalette(0, colors.slice(0, 255))) !== 'RangeError')
    throw new Error('palette length');
if (kind(() => efx.graphics.setPalette(0, 'nope')) !== 'TypeError')
    throw new Error('palette colors type');
if (efx.setPalette !== undefined) throw new Error('root alias');

// Per-draw palette option validation on every draw path.
if (kind(() => efx.graphics.drawQuad(tex, 0, 0, { palette: 1.5 })) !== 'RangeError')
    throw new Error('drawQuad palette fraction');
if (kind(() => efx.graphics.drawQuad(tex, 0, 0, { palette: 'x' })) !== 'TypeError')
    throw new Error('drawQuad palette type');
if (kind(() => efx.graphics.drawSprites(tex, [{ x: 0, y: 0 }], { palette: 256 }))
    !== 'RangeError') throw new Error('drawSprites palette range');
if (kind(() => efx.graphics.drawBillboard(tex, [0, 0, 0], { palette: -1 }))
    !== 'RangeError') throw new Error('drawBillboard palette range');
if (kind(() => efx.graphics.createParticleSystem(tex, 4, 1, { palette: 2.5 }))
    !== 'RangeError') throw new Error('particle palette fraction');
const ps = efx.graphics.createParticleSystem(tex, 4, 1, { palette: 3 });
if (kind(() => ps.set({ palette: 300 })) !== 'RangeError')
    throw new Error('particle set palette range');
ps.emit(1);
efx.graphics.drawParticles(ps);

// Indexed PNG loader and its error behavior.
const loaded = efx.graphics.loadIndexedImage('indexed.png');
if (loaded.image.width !== 5 || loaded.image.height !== 5)
    throw new Error('loadIndexedImage dims');
if (loaded.palette.length !== 256 ||
    Math.abs(loaded.palette[1][3] - 128 / 255) > 1e-5)
    throw new Error('loadIndexedImage palette');
efx.graphics.setPalette(0, loaded.palette);
const loadedTex = efx.graphics.createTexture(loaded.image);
efx.graphics.drawQuad(loadedTex, 0, 0, { palette: 0 });
if (kind(() => efx.graphics.loadIndexedImage('test_rgba.png')) !== 'Error')
    throw new Error('non-indexed PNG accepted');
if (kind(() => efx.graphics.loadIndexedImage('indexed_interlaced.png')) !== 'Error')
    throw new Error('interlaced PNG accepted');
if (kind(() => efx.graphics.loadIndexedImage('indexed_truncated.png')) !== 'Error')
    throw new Error('truncated PNG accepted');
if (kind(() => efx.graphics.loadIndexedImage('missing.png')) !== 'Error')
    throw new Error('missing image not Error');
if (kind(() => efx.graphics.loadIndexedImage(5)) !== 'TypeError')
    throw new Error('bad path not TypeError');

// Indexed textures are rejected as 3D material maps/alpha masks.
const surf = { positions: [0, 0, 0, 1, 0, 0, 0, 1, 0], indices: [0, 1, 2] };
if (kind(() => efx.graphics.createMeshData([surf],
        [{ diffuse: { color: [1, 1, 1, 1], map: tex } }])) !== 'TypeError')
    throw new Error('indexed diffuse map accepted');
if (kind(() => efx.graphics.createMeshData([surf], [{ alphaMask: tex }]))
    !== 'TypeError') throw new Error('indexed alphaMask accepted');

dyn.destroy();
loadedTex.destroy();
loaded.image.destroy();
tex.destroy();
idx.destroy();
ps.destroy();
efx.log('s-paletted-sprites-ok');
