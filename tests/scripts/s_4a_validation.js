// F4a smoke: argument validation of lights and Phong materials (portable —
// identical behavior on the desktop and web bindings; shading itself is
// covered by the unit/golden suites)
function expectThrow(name, kind, fn) {
    try { fn(); efx.log('FAIL no-throw ' + name); efx.quit(1); }
    catch (e) {
        if (!(e instanceof kind)) {
            efx.log('FAIL kind ' + name + ': ' + e); efx.quit(2);
        }
    }
}
const TE = TypeError, RE = RangeError;
const P = [0, 0, 0, 1, 0, 0, 0, 1, 0];

// setLight: valid + disabled by default + errors
efx.graphics.setLight(0, { pos: [1, 2, 3], color: [1, 0.5, 0.25, 1], range: 10 });
efx.graphics.setLight(1, { pos: [0, 1, 0], color: [1, 1, 1, 1] });
efx.graphics.setLight(1, null);
expectThrow('light-slot', RE, () => efx.graphics.setLight(4, { pos: [0, 0, 0], color: [1, 1, 1, 1] }));
expectThrow('light-slot-neg', RE, () => efx.graphics.setLight(-1, { pos: [0, 0, 0], color: [1, 1, 1, 1] }));
expectThrow('light-no-pos', TE, () => efx.graphics.setLight(0, { color: [1, 1, 1, 1] }));
expectThrow('light-no-color', TE, () => efx.graphics.setLight(0, { pos: [0, 0, 0] }));
expectThrow('light-pos-short', RE, () => efx.graphics.setLight(0, { pos: [0, 0], color: [1, 1, 1, 1] }));
expectThrow('light-range-type', TE, () => efx.graphics.setLight(0, { pos: [0, 0, 0], color: [1, 1, 1, 1], range: 'far' }));
expectThrow('light-range-neg', RE, () => efx.graphics.setLight(0, { pos: [0, 0, 0], color: [1, 1, 1, 1], range: -1 }));
expectThrow('light-unknown', TE, () => efx.graphics.setLight(0, { pos: [0, 0, 0], color: [1, 1, 1, 1], frobnicate: 1 }));

// setDirectionalLight: valid, null, errors
efx.graphics.setDirectionalLight({ dir: [-0.5, -1, -0.3], color: [0.2, 0.25, 0.35, 1] });
efx.graphics.setDirectionalLight(null);
expectThrow('dir-no-dir', TE, () => efx.graphics.setDirectionalLight({ color: [1, 1, 1, 1] }));
expectThrow('dir-zero', TE, () => efx.graphics.setDirectionalLight({ dir: [0, 0, 0], color: [1, 1, 1, 1] }));
expectThrow('dir-unknown', TE, () => efx.graphics.setDirectionalLight({ dir: [0, -1, 0], color: [1, 1, 1, 1], foo: 1 }));

// materials in createMeshData
const M = { diffuse: { color: [0.8, 0.3, 0.2, 1] }, specular: { color: [1, 1, 1, 1], shininess: 32 } };
const md = efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }, { positions: P, indices: [0, 1, 2] }], [M, null]);
if (md.surfaceCount !== 2) { efx.log('FAIL md materials count'); efx.quit(3); }
expectThrow('md-mat-length', RE, () => efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }], []));
expectThrow('md-mat-not-array', TE, () => efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }], M));
expectThrow('md-mat-bad-entry', TE, () => efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }], [42]));

// material channel validation
expectThrow('mat-map-f4b', TE, () => efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }], [{ diffuse: { color: [1, 1, 1, 1], map: 1 } }]));
expectThrow('mat-short-color', RE, () => efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }], [{ diffuse: { color: [1, 1] } }]));
expectThrow('mat-no-color', TE, () => efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }], [{ diffuse: {} }]));
expectThrow('mat-unknown', TE, () => efx.graphics.createMeshData([{ positions: P, indices: [0, 1, 2] }], [{ diffuse: { color: [1, 1, 1, 1] }, albedo: 1 }]));

// setSurfaceMaterial: bind, rebind, null reset, errors
const mesh = efx.graphics.createMesh(md);
mesh.setSurfaceMaterial(0, M);
mesh.setSurfaceMaterial(0, { emissive: { color: [1, 0, 0, 1] } });
mesh.setSurfaceMaterial(0, null);
mesh.setSurfaceMaterial(1, M);
expectThrow('smsm-nonmesh', TE, () => mesh.setSurfaceMaterial.call({}, 0, M));
expectThrow('smsm-index', RE, () => mesh.setSurfaceMaterial(2, M));
expectThrow('smsm-index-neg', RE, () => mesh.setSurfaceMaterial(-1, M));
expectThrow('smsm-bad-mat', TE, () => mesh.setSurfaceMaterial(0, 5));
expectThrow('smsm-shininess0', RE, () => mesh.setSurfaceMaterial(0, { specular: { color: [1, 1, 1, 1], shininess: 0 } }));
mesh.destroy();
expectThrow('smsm-destroyed', TE, () => mesh.setSurfaceMaterial(0, M));
md.destroy();

// setFog: valid (all modes), null, errors
efx.graphics.setFog({ color: [0.5, 0.6, 0.7, 1], near: 2, far: 20 });
efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'linear', near: 0, far: 5 });
efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'exp', density: 0.05 });
efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'exp2', density: 0.05 });
efx.graphics.setFog(null);
expectThrow('fog-no-color', TE, () => efx.graphics.setFog({ near: 0, far: 10 }));
expectThrow('fog-range-inverted', RE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], near: 10, far: 5 }));
expectThrow('fog-range-equal', RE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], near: 5, far: 5 }));
expectThrow('fog-near-neg', RE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], near: -1, far: 5 }));
expectThrow('fog-density-neg', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], density: -1 }));
expectThrow('fog-density-zero', RE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'exp', density: 0 }));
expectThrow('fog-density-type', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'exp2', density: 'hazy' }));
expectThrow('fog-linear-missing-range', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1] }));
expectThrow('fog-exp-missing-density', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'exp' }));
expectThrow('fog-density-in-linear', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'linear', density: 0.1 }));
expectThrow('fog-near-in-exp', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'exp2', density: 0.1, near: 1 }));
expectThrow('fog-bad-mode', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], mode: 'volumetric', density: 1 }));
expectThrow('fog-unknown', TE, () => efx.graphics.setFog({ color: [1, 1, 1, 1], near: 1, far: 2, fog: 1 }));

// setShadows: plain boolean state, no resource
efx.graphics.setShadows(true);
efx.graphics.setShadows(false);
expectThrow('shadows-missing', TE, () => efx.graphics.setShadows());
expectThrow('shadows-type', TE, () => efx.graphics.setShadows(1));
expectThrow('shadows-string', TE, () => efx.graphics.setShadows('true'));

efx.log('s-4a-validation-ok');
