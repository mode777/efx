// F2 smoke: argument validation of the 2D API (headless — throws must be
// standard ES6 errors; draw calls that need a GPU surface are covered by
// windowed/golden tests)
function expectThrow(name, fn) {
    try { fn(); efx.log('FAIL no-throw ' + name); efx.quit(1); }
    catch (e) {
        if (!(e instanceof TypeError) && !(e instanceof RangeError)) {
            efx.log('FAIL type ' + name + ': ' + e); efx.quit(2);
        }
    }
}
expectThrow('clearColor-wrongtype', () => efx.graphics.setClearColor('red'));
expectThrow('clearColor-short', () => efx.graphics.setClearColor([1, 2]));
expectThrow('camera-noargs', () => efx.graphics.setCamera2D());
expectThrow('camera-zoom', () => efx.graphics.setCamera2D({ x: 0, y: 0, zoom: 0 }));
expectThrow('camera-frame', () => efx.graphics.setCamera2D({ frame: [0, 0] }));
expectThrow('camera-frame3', () => efx.graphics.setCamera2D({ frame: [10, 10, 10] }));
expectThrow('blend-unknown', () => efx.graphics.setBlendMode('nope'));
expectThrow('blend-missing', () => efx.graphics.setBlendMode());
expectThrow('img-short', () => efx.graphics.createImageData(2, 2, [1, 2, 3]));
expectThrow('img-fmt', () => efx.graphics.createImageData(1, 1, [0, 0, 0, 0], { format: 'bgr' }));
expectThrow('img-unknown', () => efx.graphics.createImageData(1, 1, [0, 0, 0, 0], { pixles: 1 }));
expectThrow('img-size', () => efx.graphics.createImageData(0, 8, []));

// drawQuad(texture, x, y, opts?): texture required live; size/origin
// validation; created textures and the engine whiteTexture both work
// headless as CPU-only resources (ADR 0052)
const img = efx.graphics.createImageData(8, 4, new Uint8Array(8 * 4 * 4));
const tex = efx.graphics.createTexture(img);
const white = efx.graphics.whiteTexture;
if (white.width !== 1 || white.height !== 1) { efx.log('FAIL white dims'); efx.quit(4); }
efx.graphics.drawQuad(white, 0, 0, { size: [4, 4] });
if (tex.width !== 8 || tex.height !== 4) { efx.log('FAIL texture size getters'); efx.quit(3); }
expectThrow('quad-few', () => efx.graphics.drawQuad(tex, 0));
expectThrow('quad-nontexture', () => efx.graphics.drawQuad({}, 0, 0));
// a finite size component <= 0 is a tolerated no-op (health bars at 0)
try { efx.graphics.drawQuad(tex, 0, 0, { size: [0, 10] }); }
catch (e) { efx.log('FAIL no-throw quad-size-zero'); efx.quit(3); }
expectThrow('quad-size-short', () => efx.graphics.drawQuad(tex, 0, 0, { size: [10] }));
expectThrow('quad-size-type', () => efx.graphics.drawQuad(tex, 0, 0, { size: 'big' }));
expectThrow('quad-size-nan', () => efx.graphics.drawQuad(tex, 0, 0, { size: [NaN, 1] }));
expectThrow('quad-origin-nan', () => efx.graphics.drawQuad(tex, 0, 0, { origin: [NaN, 0] }));
expectThrow('quad-origin-type', () => efx.graphics.drawQuad(tex, 0, 0, { origin: 'center' }));
expectThrow('quad-src-zero', () => efx.graphics.drawQuad(tex, 0, 0, { sourceRect: { x: 0, y: 0, w: 0, h: 2 } }));
expectThrow('quad-src-oob', () => efx.graphics.drawQuad(tex, 0, 0, { sourceRect: { x: 0, y: 0, w: 9, h: 2 } }));
expectThrow('quad-unknown-opt', () => efx.graphics.drawQuad(tex, 0, 0, { colour: [1, 1, 1, 1] }));
expectThrow('quad-blend-unknown', () => efx.graphics.drawQuad(tex, 0, 0, { blend: 'multiply' }));
// dynamic textures: create option validation and update() (headless CPU-only:
// update validates and succeeds without an upload, ADR 0052)
expectThrow('create-dynamic-type', () => efx.graphics.createTexture(img, { dynamic: 5 }));
expectThrow('create-dynamic-mipmaps', () => efx.graphics.createTexture(img, { dynamic: true, mipmaps: true }));
const dynImg = efx.graphics.createImageData(4, 4, new Uint8Array(4 * 4 * 4));
const dyn = efx.graphics.createTexture(dynImg, { dynamic: true });
try { dyn.update(efx.graphics.createImageData(4, 4, new Uint8Array(4 * 4 * 4))); }
catch (e) { efx.log('FAIL no-throw dynamic-update'); efx.quit(3); }
try { dyn.update(dynImg); }
catch (e) { efx.log('FAIL no-throw dynamic-update-reuse'); efx.quit(3); }
expectThrow('dyn-update-nonimage', () => dyn.update(5));
expectThrow('dyn-update-size', () => dyn.update(efx.graphics.createImageData(2, 2, new Uint8Array(16))));
expectThrow('dyn-update-plain', () => tex.update(dynImg));
const patch = efx.graphics.createImageData(2, 2, new Uint8Array(2 * 2 * 4));
const atlas = efx.graphics.createImageData(4, 4, new Uint8Array(4 * 4 * 4));
try { dyn.update(patch, 1, 1); }
catch (e) { efx.log('FAIL no-throw dyn-region-update'); efx.quit(3); }
try { dyn.update(atlas, 0, 0, { sourceRect: { x: 1, y: 1, w: 2, h: 2 } }); }
catch (e) { efx.log('FAIL no-throw dyn-region-crop'); efx.quit(3); }
expectThrow('dyn-region-missing', () => dyn.update(patch, 1));
expectThrow('dyn-region-fractional', () => dyn.update(patch, 0.5, 0));
expectThrow('dyn-region-oob', () => dyn.update(patch, 3, 3));
expectThrow('dyn-region-options', () => dyn.update(patch, 0, 0, { nope: 1 }));
expectThrow('dyn-region-source', () => dyn.update(atlas, 0, 0, { sourceRect: { x: 0, y: 0, w: 5, h: 1 } }));
expectThrow('dyn-region-plain', () => tex.update(patch, 0, 0));
try { efx.graphics.drawQuad(dyn, 0, 0, { size: [4, 4] }); }
catch (e) { efx.log('FAIL no-throw quad-dynamic-texture: ' + e); efx.quit(3); }
tex.destroy();
expectThrow('quad-destroyed-texture', () => efx.graphics.drawQuad(tex, 0, 0));
expectThrow('getter-destroyed-texture', () => tex.width);
expectThrow('getter-destroyed-texture-h', () => tex.height);
expectThrow('update-destroyed-texture', () => tex.update(dynImg));
dyn.destroy();
expectThrow('update-destroyed-dynamic', () => dyn.update(dynImg));

// shape fills: defaults, degenerate no-ops, and option/point validation
try {
    efx.graphics.drawRect(0, 0, 10, 10);
    efx.graphics.drawRect(0, 0, 10, 10, {
        color: [1, 0, 0, 1], rotation: 45, scale: 2, origin: [0, 0],
        blend: 'additive',
    });
    efx.graphics.drawCircle(10, 10, 5);
    efx.graphics.drawCircle(10, 10, 5, { segments: 3 });
    efx.graphics.drawPolygon([[0, 0], [10, 0], [10, 10], [5, 5]]);
} catch (e) {
    efx.log('FAIL shape-draw: ' + e);
    efx.quit(3);
}
// finite degenerate values are tolerated no-ops
try {
    efx.graphics.drawRect(0, 0, 0, 10);
    efx.graphics.drawRect(0, 0, -1, 10);
    efx.graphics.drawCircle(0, 0, 0);
    efx.graphics.drawCircle(0, 0, -1);
    efx.graphics.drawPolygon([[0, 0], [1, 0], [2, 0]]);
} catch (e) {
    efx.log('FAIL shape-degenerate: ' + e);
    efx.quit(3);
}
expectThrow('shape-rect-few', () => efx.graphics.drawRect(0, 0, 10));
expectThrow('shape-rect-type', () => efx.graphics.drawRect(0, 0, 'x', 10));
expectThrow('shape-rect-inf', () => efx.graphics.drawRect(0, 0, Infinity, 10));
expectThrow('shape-rect-unknown', () => efx.graphics.drawRect(0, 0, 10, 10, { colour: [1, 1, 1, 1] }));
expectThrow('shape-rect-scale', () => efx.graphics.drawRect(0, 0, 10, 10, { scale: 0 }));
expectThrow('shape-rect-segments', () => efx.graphics.drawRect(0, 0, 10, 10, { segments: 8 }));
expectThrow('shape-rect-origin', () => efx.graphics.drawRect(0, 0, 10, 10, { origin: [NaN, 0] }));
expectThrow('shape-rect-blend', () => efx.graphics.drawRect(0, 0, 10, 10, { blend: 'multiply' }));
expectThrow('shape-circle-few', () => efx.graphics.drawCircle(0, 0));
expectThrow('shape-circle-inf', () => efx.graphics.drawCircle(0, 0, Infinity));
expectThrow('shape-circle-seg-low', () => efx.graphics.drawCircle(0, 0, 5, { segments: 2 }));
expectThrow('shape-circle-seg-type', () => efx.graphics.drawCircle(0, 0, 5, { segments: '8' }));
expectThrow('shape-polygon-few', () => efx.graphics.drawPolygon([[0, 0], [1, 1]]));
expectThrow('shape-polygon-point', () => efx.graphics.drawPolygon([[0, 0], [1], [2, 2]]));
expectThrow('shape-polygon-inf', () => efx.graphics.drawPolygon([[0, 0], [1, 1], [2, Infinity]]));
expectThrow('shape-polygon-type', () => efx.graphics.drawPolygon('nope'));

// shape strokes and open polylines: defaults, all join/cap styles, and
// set transforms exercise the shared miter tessellator through the prelude
try {
    efx.graphics.drawRect(0, 0, 10, 10, { mode: 'line' });
    efx.graphics.drawRect(0, 0, 10, 10, {
        mode: 'line', lineWidth: 4, join: 'miter', miterLimit: 4,
        color: [1, 0, 0, 1], rotation: 30, scale: 1.5, origin: [0, 0],
        blend: 'additive',
    });
    efx.graphics.drawCircle(10, 10, 5, {
        mode: 'line', lineWidth: 3, join: 'bevel', segments: 16,
    });
    efx.graphics.drawPolygon([[0, 0], [10, 0], [10, 10], [5, 5]], {
        mode: 'line', lineWidth: 2, miterLimit: 10,
    });
    efx.graphics.drawLine([[0, 0], [10, 10]]);
    efx.graphics.drawLine([[0, 0], [10, 0], [10, 10]], {
        lineWidth: 4, join: 'bevel', miterLimit: 2, cap: 'square',
        color: [1, 1, 1, 0.5], blend: 'subtractive',
    });
} catch (e) {
    efx.log('FAIL stroke-draw: ' + e);
    efx.quit(3);
}
// finite degenerate stroke values are tolerated no-ops
try {
    efx.graphics.drawRect(0, 0, 10, 10, { mode: 'line', lineWidth: 0 });
    efx.graphics.drawRect(0, 0, 10, 10, { mode: 'line', lineWidth: -1 });
    efx.graphics.drawCircle(0, 0, 10, { mode: 'line', lineWidth: 0 });
    efx.graphics.drawPolygon([[0, 0], [10, 0], [20, 0]], {
        mode: 'line', lineWidth: 4,
    });
    efx.graphics.drawLine([[1, 1], [1, 1]], { lineWidth: 4 });
    efx.graphics.drawLine([[0, 0], [0, 0], [10, 0]], { lineWidth: 4 });
} catch (e) {
    efx.log('FAIL stroke-degenerate: ' + e);
    efx.quit(3);
}
expectThrow('shape-mode-unknown', () => efx.graphics.drawRect(0, 0, 10, 10, { mode: 'outline' }));
expectThrow('shape-mode-type', () => efx.graphics.drawRect(0, 0, 10, 10, { mode: 1 }));
expectThrow('shape-linewidth-type', () => efx.graphics.drawRect(0, 0, 10, 10, { lineWidth: '4' }));
expectThrow('shape-linewidth-inf', () => efx.graphics.drawRect(0, 0, 10, 10, { lineWidth: Infinity }));
expectThrow('shape-join-unknown', () => efx.graphics.drawRect(0, 0, 10, 10, { join: 'round' }));
expectThrow('shape-miter-type', () => efx.graphics.drawRect(0, 0, 10, 10, { miterLimit: '4' }));
expectThrow('shape-miter-inf', () => efx.graphics.drawRect(0, 0, 10, 10, { miterLimit: Infinity }));
expectThrow('shape-miter-low', () => efx.graphics.drawRect(0, 0, 10, 10, { miterLimit: 0 }));
expectThrow('shape-cap-unknown', () => efx.graphics.drawRect(0, 0, 10, 10, { cap: 'square' }));
expectThrow('shape-fill-miter-low', () => efx.graphics.drawCircle(0, 0, 5, { miterLimit: 0 }));
expectThrow('line-noargs', () => efx.graphics.drawLine());
expectThrow('line-one', () => efx.graphics.drawLine([[0, 0]]));
expectThrow('line-point', () => efx.graphics.drawLine([[0, 0], [1]]));
expectThrow('line-inf', () => efx.graphics.drawLine([[0, 0], [1, Infinity]]));
expectThrow('line-cap', () => efx.graphics.drawLine([[0, 0], [1, 1]], { cap: 'round' }));
expectThrow('line-linewidth-type', () => efx.graphics.drawLine([[0, 0], [1, 1]], { lineWidth: '4' }));
expectThrow('line-mode', () => efx.graphics.drawLine([[0, 0], [1, 1]], { mode: 'line' }));
const many = [];
for (let i = 0; i < 4097; i++) many.push([i, 0]);
expectThrow('line-many', () => efx.graphics.drawLine(many));

efx.log('2d-validation-ok');
efx.quit(0);
