// F17: portable 2D clip smoke (desktop + web). The exact pixel cut and the
// record snapshots are covered by the unit and golden suites; this script
// pins the script-level contract: validation, replacement/clear, every 2D
// verb, camera interaction, render-target interaction, and the 3D exclusions.
function expectThrow(name, kind, fn) {
    try { fn(); efx.log('FAIL no-throw ' + name); efx.quit(1); }
    catch (e) {
        if (!(e instanceof kind)) {
            efx.log('FAIL kind ' + name + ': ' + e); efx.quit(2);
        }
    }
}
const TE = TypeError, RE = RangeError;

// one active rect, null clears, zero extents are valid empty clips
efx.graphics.setClipRect({ x: 0, y: 0, w: 0, h: 10 });
efx.graphics.setClipRect({ x: 10, y: 20, w: 30, h: 40 });
efx.graphics.setClipRect(null);

// validation matrix
expectThrow('noargs', TE, () => efx.graphics.setClipRect());
expectThrow('undefined', TE, () => efx.graphics.setClipRect(undefined));
expectThrow('nonobject', TE, () => efx.graphics.setClipRect(5));
expectThrow('missing', TE, () => efx.graphics.setClipRect({ x: 0, y: 0, w: 8 }));
expectThrow('unknown', TE, () => efx.graphics.setClipRect({ x: 0, y: 0, w: 8, h: 8, radius: 2 }));
expectThrow('string', TE, () => efx.graphics.setClipRect({ x: 0, y: 0, w: '8', h: 8 }));
expectThrow('nan', RE, () => efx.graphics.setClipRect({ x: NaN, y: 0, w: 8, h: 8 }));
expectThrow('inf', RE, () => efx.graphics.setClipRect({ x: 0, y: 0, w: Infinity, h: 8 }));
expectThrow('negative', RE, () => efx.graphics.setClipRect({ x: 0, y: 0, w: 8, h: -1 }));

const tex = efx.graphics.whiteTexture;
const rt = efx.graphics.createRenderTarget(64, 64);
const mesh = efx.graphics.createMesh(efx.graphics.createMeshData([{
    positions: [0, 0, 0, 1, 0, 0, 0, 1, 0],
    uvs: [0, 0, 1, 0, 0, 1],
    indices: [0, 1, 2],
}]));
efx.graphics.setCamera3D([0, 0, 5], [0, 0, 0], 60);

// every covered 2D verb records under the clip
const clip = { x: 10, y: 20, w: 30, h: 40 };
efx.graphics.setClipRect(clip);
clip.x = 999; clip.w = 1; // the engine copied the rect
efx.graphics.drawQuad(tex, 0, 0, { size: [100, 100] });
efx.graphics.drawSprites(tex, [{ x: 0, y: 0, size: [16, 16] }]);
efx.graphics.drawRect(0, 0, 100, 100);
efx.graphics.drawCircle(50, 50, 20);
efx.graphics.drawPolygon([[0, 0], [80, 0], [0, 80]]);
efx.graphics.drawLine([[0, 0], [100, 100]]);

// camera pan/zoom/rotation moves content under a fixed clip window
efx.graphics.setCamera2D({ frame: [640, 480], x: 100, y: 120, zoom: 2, rotation: 30 });
efx.graphics.drawQuad(tex, 0, 0, { size: [32, 32] });

// replacement and clear
efx.graphics.setClipRect({ x: 50, y: 60, w: 7, h: 8 });
efx.graphics.drawQuad(tex, 0, 0, { size: [32, 32] });
efx.graphics.setClipRect({ x: 0, y: 0, w: 0, h: 0 });
efx.graphics.drawQuad(tex, 0, 0, { size: [32, 32] });
efx.graphics.setClipRect(null);

// render targets: draws into a target are clipped in target pixels, and the
// target sampled as a texture is clipped in the drawing frame
efx.graphics.setCamera2D({ frame: [640, 480] });
efx.graphics.beginRenderTarget(rt);
efx.graphics.setClipRect({ x: 4, y: 8, w: 16, h: 32 });
efx.graphics.drawQuad(tex, 0, 0, { size: [64, 64] });
efx.graphics.setClipRect(null);
efx.graphics.endRenderTarget();
efx.graphics.setClipRect({ x: 20, y: 20, w: 40, h: 40 });
efx.graphics.drawQuad(rt, 0, 0);
efx.graphics.setClipRect(null);

// the 3D exclusion: mesh, billboard, and particle draws still succeed under
// a clip (they are not cut; the golden scene pins the visual result)
efx.graphics.setClipRect({ x: 0, y: 0, w: 16, h: 16 });
efx.graphics.drawMesh(mesh);
efx.graphics.drawBillboard(tex, [0, 0, 0], { size: 0.5, color: [0.4, 1, 0.5, 1] });
efx.graphics.setClipRect(null);

rt.destroy();
mesh.destroy();
efx.log('s-17-clip-ok');
efx.quit(0);
