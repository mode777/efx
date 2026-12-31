// Web bridge parity probe for paletted sprites (run by tools/run_web_harness.mjs).
function kind(fn) {
    try { fn(); return 'none'; } catch (e) {
        if (e instanceof TypeError) return 'TypeError';
        if (e instanceof RangeError) return 'RangeError';
        if (e instanceof Error) return 'Error';
        return 'other';
    }
}
const img = efx.graphics.createImageData(2, 2, new Uint8Array([0, 1, 2, 3]),
                                          { format: 'indexed8' });
const tex = efx.graphics.createTexture(img);
if (tex.width !== 2 || tex.height !== 2) throw new Error('tex');
if (kind(() => efx.graphics.createTexture(img, { filter: 'linear' })) !== 'TypeError')
    throw new Error('linear');
const colors = [];
for (let i = 0; i < 256; i++) colors.push([i / 255, 0.25, 0.5, 1]);
efx.graphics.setPalette(7, colors);
const loaded = efx.graphics.loadIndexedImage('indexed.png');
if (loaded.image.width !== 5 || loaded.image.height !== 5 ||
    loaded.palette.length !== 256 ||
    Math.abs(loaded.palette[1][3] - 128 / 255) > 1e-5)
    throw new Error('loadIndexedImage');
efx.graphics.setPalette(0, loaded.palette);
const lt = efx.graphics.createTexture(loaded.image);
efx.graphics.drawQuad(lt, 0, 0, { palette: 0 });
if (kind(() => efx.graphics.loadIndexedImage('test_rgba.png')) !== 'Error')
    throw new Error('rgba accepted');
if (kind(() => efx.graphics.loadIndexedImage('indexed_interlaced.png')) !== 'Error')
    throw new Error('interlaced accepted');
if (kind(() => efx.graphics.loadIndexedImage('indexed_truncated.png')) !== 'Error')
    throw new Error('truncated accepted');
if (kind(() => efx.graphics.drawQuad(tex, 0, 0, { palette: 1.5 })) !== 'RangeError')
    throw new Error('palette option');
lt.destroy(); loaded.image.destroy(); tex.destroy(); img.destroy();
efx.log('web-palette-ok');
efx.quit(0);
