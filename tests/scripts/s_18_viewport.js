// F18: portable 3D viewport smoke (desktop + web). The exact pixels and
// aspect are covered by the unit and golden suites; this pins the script
// contract: validation, persistence/replace/clear, all 3D draw types versus
// 2D unaffected, render-target mapping, empty viewports, and screenRay.
function expectThrow(name, kind, fn) {
    try { fn(); efx.log('FAIL no-throw ' + name); efx.quit(1); }
    catch (e) {
        if (!(e instanceof kind)) {
            efx.log('FAIL kind ' + name + ': ' + e); efx.quit(2);
        }
    }
}
const TE = TypeError, RE = RangeError;

// one active rect; null restores the full surface; zero extents are valid
efx.graphics.setViewport3D({ x: 0, y: 0, w: 0, h: 10 });
efx.graphics.setViewport3D({ x: 10, y: 20, w: 300, h: 200 });
efx.graphics.setViewport3D(null);

// validation matrix
expectThrow('noargs', TE, () => efx.graphics.setViewport3D());
expectThrow('undefined', TE, () => efx.graphics.setViewport3D(undefined));
expectThrow('nonobject', TE, () => efx.graphics.setViewport3D(5));
expectThrow('missing', TE, () => efx.graphics.setViewport3D({ x: 0, y: 0, w: 8 }));
expectThrow('unknown', TE, () => efx.graphics.setViewport3D({ x: 0, y: 0, w: 8, h: 8, aspect: 2 }));
expectThrow('string', TE, () => efx.graphics.setViewport3D({ x: 0, y: 0, w: '8', h: 8 }));
expectThrow('nan', RE, () => efx.graphics.setViewport3D({ x: NaN, y: 0, w: 8, h: 8 }));
expectThrow('inf', RE, () => efx.graphics.setViewport3D({ x: 0, y: 0, w: Infinity, h: 8 }));
expectThrow('negative', RE, () => efx.graphics.setViewport3D({ x: 0, y: 0, w: 8, h: -1 }));

const white = efx.graphics.whiteTexture;
const mesh = efx.graphics.createMesh(efx.graphics.createMeshData([{
    positions: [0, 0, 0, 1, 0, 0, 0, 1, 0],
    uvs: [0, 0, 1, 0, 0, 1],
    indices: [0, 1, 2],
}]));
const particles = efx.graphics.createParticleSystem(white, 8, 1000, {
    emissionRate: 0,
    position: [0, 0, 0],
    speed: 0,
    sizes: [0.2],
    colors: [1, 1, 1, 1],
    blend: 'additive',
    facing: 'view',
    emissionShape: { shape: 'box', size: [1, 1, 1] },
});
particles.emit(4);
efx.graphics.setCamera3D([0, 0, 5], [0, 0, 0], 60);
efx.graphics.setCamera2D({ frame: [640, 480] });

// all 3D scene draws accept an active viewport; 2D draws are unaffected
const rect = { x: 40, y: 40, w: 320, h: 240 };
efx.graphics.setViewport3D(rect);
rect.x = 999; rect.w = 1; // the engine copied the rect
efx.graphics.drawMesh(mesh, { cull: false });
efx.graphics.drawBillboard(white, [0, 0, 0], { size: 0.5 });
efx.graphics.drawParticles(particles);
efx.graphics.drawQuad(white, 0, 0, { size: [640, 480] });
efx.graphics.drawSprites(white, [{ x: 0, y: 0, size: [16, 16] }]);
efx.graphics.drawRect(0, 0, 640, 480);
efx.graphics.setViewport3D(null);

// sequential viewports in one frame
efx.graphics.setViewport3D({ x: 0, y: 0, w: 320, h: 240 });
efx.graphics.drawMesh(mesh, { cull: false });
efx.graphics.setViewport3D({ x: 320, y: 240, w: 320, h: 240 });
efx.graphics.drawMesh(mesh, { cull: false });
efx.graphics.setViewport3D(null);

// render-target mapping: draw into a target under a viewport, then sample it
const rt = efx.graphics.createRenderTarget(128, 128);
efx.graphics.beginRenderTarget(rt);
efx.graphics.setViewport3D({ x: 8, y: 8, w: 96, h: 112 });
efx.graphics.drawMesh(mesh, { cull: false });
efx.graphics.setViewport3D(null);
efx.graphics.endRenderTarget();
efx.graphics.drawQuad(rt, 0, 0, { size: [128, 128] });

// screenRay maps through the viewport; an empty viewport has no pick
efx.graphics.setViewport3D({ x: 0, y: 0, w: 320, h: 240 });
efx.log('ray1-start');
const center = efx.graphics.screenRay(160, 120);
efx.log('ray1-ok ' + center.direction.join(','));
if (Math.abs(center.direction[0]) > 1e-5 ||
    Math.abs(center.direction[1]) > 1e-5 || center.direction[2] >= 0) {
    efx.log('FAIL viewport screenRay center');
    efx.quit(3);
}
efx.log('ray2-start');
let emptyThrew = false;
try {
    efx.graphics.setViewport3D({ x: 0, y: 0, w: 0, h: 10 });
    efx.graphics.screenRay(1, 1);
} catch (e) {
    if (!(e instanceof Error) || e instanceof TypeError || e instanceof RangeError) throw e;
    emptyThrew = true;
}
efx.log('ray2-done ' + emptyThrew);
if (!emptyThrew) { efx.log('FAIL empty viewport screenRay'); efx.quit(4); }
efx.graphics.setViewport3D(null);

rt.destroy();
mesh.destroy();
particles.destroy();
efx.log('s-18-viewport-ok');
efx.quit(0);
