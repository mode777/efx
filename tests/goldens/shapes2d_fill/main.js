// 2D shape fills golden: one filled rectangle (default and explicit pivots),
// circle tessellation at the default and a custom segment count, a concave
// star, and overlapping painter-order shapes over a tinted background.
efx.graphics.setClearColor([0.04, 0.05, 0.08, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });

function update() {}

function render() {
    // rectangle: default center pivot, rotation + uniform scale
    efx.graphics.drawRect(24, 28, 120, 64, {
        color: [1, 0.45, 0.15, 1],
        rotation: -12,
        scale: 0.9,
    });

    // rectangle: top-left pivot via origin
    efx.graphics.drawRect(174, 36, 96, 44, {
        color: [0.2, 0.75, 1, 1],
        rotation: 24,
        origin: [0, 0],
    });

    // circles: default 32 segments and a finer custom fan
    efx.graphics.drawCircle(360, 76, 48, { color: [0.95, 0.25, 0.35, 1] });
    efx.graphics.drawCircle(468, 76, 48, {
        color: [0.25, 0.9, 0.55, 0.85],
        segments: 64,
    });

    // concave star: outer/inner points around (104, 214)
    const star = [];
    for (let i = 0; i < 10; i++) {
        const a = -Math.PI * 0.5 + i * Math.PI / 5;
        const r = (i % 2 === 0) ? 54 : 22;
        star.push([104 + Math.cos(a) * r, 214 + Math.sin(a) * r]);
    }
    efx.graphics.drawPolygon(star, { color: [1, 0.82, 0.2, 1] });

    // convex triangle to the right of the star
    efx.graphics.drawPolygon([[196, 268], [300, 268], [248, 174]], {
        color: [0.7, 0.5, 1, 1],
    });

    // painter's order: a circle covers the rectangle it overlaps, and a
    // translucent rectangle is drawn last over both
    efx.graphics.drawRect(336, 180, 150, 104, { color: [0.16, 0.35, 0.8, 1] });
    efx.graphics.drawCircle(418, 232, 42, { color: [0.95, 0.75, 0.2, 1] });
    efx.graphics.drawRect(360, 298, 210, 70, { color: [0.9, 0.2, 0.45, 0.55] });

    // polygon fill with rotation + explicit origin: the pivot is relative to
    // the point-set bounding-box center
    efx.graphics.drawPolygon([[80, 380], [220, 380], [220, 420], [80, 420]], {
        color: [0.3, 0.9, 0.8, 0.9],
        rotation: 8,
        origin: [0, 0],
    });
}
