// EFX starter: a clear color and the frame hooks. Replace this with your game.

efx.graphics.setClearColor([0.03, 0.04, 0.09, 1]);

let elapsed = 0;

function update(dt) {
    elapsed += dt;
}

function render() {
    // Record draw calls here; the renderer replays them.
    void elapsed;
}
