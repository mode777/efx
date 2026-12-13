/*
 * F19: per-clip animation metadata. Verifies source order, duration/track
 * counts, empty clips and libraries, fresh snapshots, and destroyed-library
 * rejection. Runs with the glTF fixture root (desktop --root or web assets).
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

var doc = efx.graphics.loadGltf('animation_meta.gltf');
var lib = doc.createAnimationLibrary();
doc.destroy();

if (lib.clipNames.join(',') !== 'mixed,two,empty') {
    throw new Error('clipNames');
}
if (lib.clipInfo.length !== 3) throw new Error('clipInfo length');
if (lib.clipInfo.length !== lib.clipNames.length) {
    throw new Error('clipInfo parallel');
}

var mixed = lib.clipInfo[0];
if (mixed.name !== 'mixed' || mixed.duration !== 1.5 ||
    mixed.trackCount !== 1) {
    throw new Error('mixed metadata: ' + JSON.stringify(mixed));
}
var two = lib.clipInfo[1];
if (two.name !== 'two' || two.duration !== 2.5 || two.trackCount !== 2) {
    throw new Error('two metadata: ' + JSON.stringify(two));
}
var emptyClip = lib.clipInfo[2];
if (emptyClip.name !== 'empty' || emptyClip.duration !== 0 ||
    emptyClip.trackCount !== 0) {
    throw new Error('empty clip metadata: ' + JSON.stringify(emptyClip));
}

/* every read is a fresh snapshot */
var snapshot = lib.clipInfo;
snapshot[0].name = 'changed';
snapshot[0].duration = 99;
snapshot.length = 0;
var again = lib.clipInfo;
if (again.length !== 3 || again[0].name !== 'mixed' ||
    again[0].duration !== 1.5) {
    throw new Error('clipInfo snapshot');
}

/* an animation-less asset yields an empty, readable metadata array */
var emptyLib = efx.graphics.loadAnimationLibrary('triangle.gltf');
if (emptyLib.clipNames.length !== 0 || emptyLib.clipInfo.length !== 0) {
    throw new Error('empty library');
}
emptyLib.destroy();

lib.destroy();
if (kind(function () { return lib.clipInfo; }) !== 'TypeError') {
    throw new Error('destroyed library');
}

efx.log('s-19-clip-metadata-ok');
