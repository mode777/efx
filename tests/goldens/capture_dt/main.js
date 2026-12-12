// B2 determinism scene: the quad's x position is a high-sensitivity function
// of accumulated `dt`. Under wall-clock frame pacing the accumulated time (and
// therefore the position) differs between runs; under capture mode's fixed
// frame duration the position is exact. The scene is captured at frame 6, so
// five fixed 1/60 steps have accumulated (5/60 s).
//
// No randomness, no wall-clock reads: byte identity across runs is entirely a
// property of the player's capture clock.

efx.graphics.setClearColor([0.02, 0.03, 0.05, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });

var elapsed = 0;

function update(dt) {
    elapsed += dt;
}

function render() {
    // 6000 px/s makes a sub-millisecond pacing difference visible; the wrap
    // keeps the quad on screen for any plausible frame duration.
    var x = (Math.round(elapsed * 6000) % 480) + 80;
    efx.graphics.drawQuad(efx.graphics.whiteTexture, x, 200, {
        size: [96, 96],
        color: [0.95, 0.55, 0.15, 1],
    });
}
