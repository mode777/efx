// B1 regression: a large 2D text batch recorded around skinned-mesh 3D draws.
// The font is baked before any 3D draw on purpose, and the text is recorded
// before, after, and between mesh records (including two record-adjacent
// meshes that coalesce into one instanced run). If interleaving drops or
// corrupts 2D records, the on-screen text below shows missing/garbled glyphs.
//
// skin.gltf also carries a clip channel that targets a non-joint node above
// the highest joint node. Posing must ignore it; reading past the node->joint
// map corrupts heap memory (observed as a SIGSEGV on unfixed main), which is
// the B1 glyph/drop failure in miniature.
efx.graphics.setClearColor([0.06, 0.07, 0.1, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });
efx.graphics.setCamera3D([0, 0, 4], [0, 0, 0], 55);
efx.graphics.setDirectionalLight({ dir: [0, 0, -1], color: [1, 1, 1, 1] });

const font = efx.graphics.createFont(efx.graphics.loadFontData('font.ttf'), 16, {
    filter: 'nearest',
});
const skinned = efx.graphics.createMesh(efx.graphics.loadMeshData('skin.gltf'));

function at(x, y, z) {
    return efx.math.mat4.translate(efx.math.mat4.identity(), [x, y, z]);
}

function pose() {
    skinned.pose([
        { clip: 'move', time: 0.5, weight: 1 },
        { clip: 'turn', time: 0.75, weight: 1 },
    ]);
}

function drawLine(y, text, color) {
    efx.graphics.drawText(text, font, 24, y, { color: color });
}

// A deterministic text block large enough to grow the record pool, the 2D
// strip buffer, and the dynamic vertex buffer. Most lines are off-screen on
// purpose: they still record glyph quads and stress the batch.
function drawBlock(y0, tag, color) {
    for (let i = 0; i < 80; i++) {
        // Keep the triage image readable (10 lines) while the remaining 70
        // off-screen lines still record glyph quads and stress the buffers.
        const y = i < 10 ? y0 + i * 18 : y0 + 1000 + i * 18;
        drawLine(y,
            tag + ' ' + i +
            ': the quick brown fox jumps over the lazy dog 0123456789 ' +
            'ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz',
            color);
    }
}

const white = [0.9, 0.92, 0.95, 1];
const warm = [1, 0.75, 0.35, 1];
const cool = [0.45, 0.8, 1, 1];

function render() {
    pose();

    // Text recorded before any 3D draw.
    drawLine(8, 'panel 0: text before 3D', warm);

    // Two adjacent compatible mesh records coalesce into one instanced run,
    // then a large text batch follows the run.
    efx.graphics.drawMesh(skinned, {
        skinned: true,
        transform: at(-1.7, 1.2, 0),
    });
    efx.graphics.drawMesh(skinned, {
        skinned: true,
        transform: at(1.7, 1.2, 0),
    });
    drawBlock(32, 'panel A after run', white);

    // A single mesh record between two text batches: text below must not be
    // merged across it and the batch after it must stay intact.
    efx.graphics.drawMesh(skinned, {
        skinned: true,
        transform: at(0, -1.6, 0),
    });
    drawBlock(220, 'panel B after mesh', cool);

    // Another interleave: text, mesh, text.
    drawLine(430, 'panel C between meshes', warm);
    efx.graphics.drawMesh(skinned, {
        skinned: true,
        transform: at(2.4, -1.6, 0),
    });
    drawLine(450, 'panel D after second mesh', white);
}

efx.registerRenderHook(render);
