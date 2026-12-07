// 2D shape strokes golden: a rotated mitered rectangle, a concave spike
// polygon mixing mitered and beveled corners, a multi-point polyline with
// square caps, and translucent wide strokes over filled background shapes.
efx.graphics.setClearColor([0.04, 0.05, 0.08, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });

function update() {}

function render() {
    // line-mode rectangle: closed miter joins, rotated about its center
    efx.graphics.drawRect(40, 40, 170, 100, {
        mode: 'line',
        lineWidth: 6,
        color: [0.2, 0.8, 1, 1],
        rotation: -8,
        origin: [85, 50],
    });

    // concave polygon: 90-degree corners miter while the downward spike
    // (about 24 degrees) exceeds the default limit of 4 and bevels
    efx.graphics.drawPolygon([
        [300, 40], [470, 40], [470, 170], [442, 170],
        [425, 250], [408, 170], [300, 170],
    ], {
        mode: 'line',
        lineWidth: 6,
        color: [1, 0.55, 0.2, 1],
    });

    // open polyline: joins at the interior vertices, square caps at the ends
    efx.graphics.drawLine([[40, 300], [140, 260], [240, 330], [340, 280]], {
        lineWidth: 8,
        color: [1, 0.8, 0.25, 1],
        cap: 'square',
    });

    // background fills for the translucent strokes to blend onto
    efx.graphics.drawRect(370, 280, 230, 160, { color: [0.12, 0.25, 0.5, 1] });
    efx.graphics.drawCircle(500, 360, 55, {
        color: [0.2, 0.75, 0.5, 1],
        segments: 48,
    });
    efx.graphics.drawPolygon([[390, 420], [470, 330], [560, 430]], {
        color: [0.65, 0.2, 0.45, 1],
    });

    // translucent wide closed stroke over the background: the mitered and
    // concave joins must not darken from overlapping geometry
    efx.graphics.drawPolygon([
        [400, 300], [580, 300], [580, 420], [500, 380], [430, 420], [400, 350],
    ], {
        mode: 'line',
        lineWidth: 18,
        miterLimit: 10,
        color: [1, 1, 1, 0.35],
    });

    // translucent open stroke with square caps over the same background
    efx.graphics.drawLine([[380, 430], [500, 390], [600, 450]], {
        lineWidth: 12,
        color: [0.3, 1, 0.9, 0.4],
        cap: 'square',
    });
}
