/*
 * F15: explicit glTF document, external animation libraries, Godot-style
 * addressing, runtime slot replacement, and joint/skin matrix queries.
 * Runs with the glTF fixture root (desktop --root or web staged assets).
 */
function kind(fn) {
    try {
        fn();
    } catch (e) {
        if (e instanceof TypeError) return 'TypeError';
        if (e instanceof RangeError) return 'RangeError';
        if (e instanceof Error) return 'Error';
        return 'other';
    }
    return 'none';
}

var doc = efx.graphics.loadGltf('skin.gltf');
if (doc.meshNames.join(',') !== 'm') throw new Error('meshNames');
if (doc.animationNames.join(',') !== 'move,turn,clip2') {
    throw new Error('animationNames');
}

var md = doc.createMeshData({ mesh: 'm' });
var lib = doc.createAnimationLibrary();
if (lib.clipNames.join(',') !== 'move,turn,clip2') throw new Error('clipNames');
var mesh = efx.graphics.createMesh(md);
md.destroy();

mesh.setAnimationLibrary(lib, 'loco');
lib.destroy();
if (mesh.animationLibraryNames.join(',') !== ',loco') {
    throw new Error('library slots');
}
mesh.pose({ clip: 'loco/move', time: 0.25 });
if (mesh.jointCount !== 2 || mesh.jointNames[0] !== 'Mid') {
    throw new Error('joint names');
}
if (mesh.jointMatrix('Mid').length !== 16 ||
    mesh.skinMatrix(0).length !== 16) {
    throw new Error('matrix shape');
}

var lib2 = efx.graphics.loadAnimationLibrary('skin.gltf');
mesh.setAnimationLibrary(lib2);
if (mesh.animationLibraryNames.indexOf('') < 0) throw new Error('default slot');
mesh.pose({ clip: 'move', time: 0.1 });
mesh.pose([{ clip: 'loco/turn', time: 0.2, weight: 1 },
           { clip: 'move', time: 0.1, weight: 1 }]);

if (kind(function () { mesh.pose({ clip: 'loco/nope', time: 0 }); }) !== 'Error') {
    throw new Error('unknown named clip');
}
if (kind(function () { mesh.jointMatrix('nope'); }) !== 'Error') {
    throw new Error('unknown joint');
}
if (kind(function () { mesh.jointMatrix(9); }) !== 'RangeError') {
    throw new Error('joint index');
}
if (kind(function () { mesh.setAnimationLibrary(lib2, 'a/b'); }) !== 'TypeError') {
    throw new Error('slash slot');
}
if (kind(function () { mesh.setAnimationLibrary(lib); }) !== 'TypeError') {
    throw new Error('destroyed library');
}

var plain = efx.graphics.createMesh(efx.graphics.createMeshData([
    { positions: [0, 0, 0, 1, 0, 0, 0, 1, 0], indices: [0, 1, 2] },
]));
if (kind(function () { plain.setAnimationLibrary(lib2); }) !== 'TypeError') {
    throw new Error('static library');
}

doc.destroy();
if (kind(function () { doc.meshNames; }) !== 'TypeError') {
    throw new Error('destroyed document');
}

lib2.destroy();
plain.destroy();
mesh.destroy();
efx.log('s-15-animation-library-ok');
