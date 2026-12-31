# EFX API cheatsheet

Generated from `gallery/src/api/efx.d.ts` by `npm --prefix gallery run docs:markdown`. Do not edit.
One line per public symbol; full prose lives in `docs/api/`.
284 symbols.

## Start Here

- `efx` — The engine-provided script surface; the only global scripts use.
- `efx.args: string[]` — The host arguments passed to the script run (read-only).
- `efx.log(msg?: unknown): void` — Print a message to stdout followed by a newline and flush.
- `efx.quit(code?: number): never` — Request engine termination with an exit code.
- `efx.registerRenderHook(fn: () => void): () => void` — Register a per-frame render hook.
- `efx.registerUpdateHook(fn: (dt: number) => void): () => void` — Register a per-frame update hook.

## Graphics

- `efx.graphics` — Graphics drawing, state, and resources.
- `EfxAnimationLibrary.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxFont.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxFont.measure(text: string, opts?: { … }): TextBounds` — Lay out text against this font without drawing it.
- `EfxFontData.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxGltfDocument.createAnimationLibrary(): EfxAnimationLibrary` — Extract every animation into an independent library.
- `EfxGltfDocument.createMeshData(opts?: { … }): EfxMeshData` — Extract one mesh into an independent MeshData.
- `EfxGltfDocument.destroy(): void` — Release the parsed container deterministically and idempotently.
- `EfxImageData.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxMesh.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxMesh.jointMatrix(joint: string | number): Mat4` — Joint world transform after the last pose (or bind pose): joint-local to mesh space, as a fresh column-major `Mat4`.
- `EfxMesh.pose(pose: PoseSample | PoseSample[]): void` — CPU-pose this skinned mesh in place.
- `EfxMesh.removeAnimationLibrary(name?: string): void` — Remove a library slot (`''` = the default/imported clips).
- `EfxMesh.setAnimationLibrary(lib: EfxAnimationLibrary, name?: string): void` — Copy and bone-name-rebind an animation library into this mesh.
- `EfxMesh.setSurfaceMaterial(surfaceIndex: number, mat: Material | null): void` — Bind a Phong material to one surface of this mesh.
- `EfxMesh.skinMatrix(joint: string | number): Mat4` — Skin matrix after the last pose (or bind pose): bind space to posed mesh space (`jointMatrix · inverseBind`), as a fresh column-major `Mat4`.
- `EfxMeshData.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxParticleSystem.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxParticleSystem.emit(n: number): void` — Emit a burst of particles immediately.
- `EfxParticleSystem.pause(): void` — Pause simulation.
- `EfxParticleSystem.reset(): void` — Reset the system to its initial state.
- `EfxParticleSystem.set(opts: ParticleSystemSetOptions): void` — Apply a partial options update atomically.
- `EfxParticleSystem.start(): void` — Start continuous emission.
- `EfxParticleSystem.stop(): void` — Stop emitting (live particles keep simulating).
- `EfxRenderTarget.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxTexture.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxTexture.update(imageData: EfxImageData): void` — Replace the full texture contents with same-size pixel data.
- `efx.graphics.beginRenderTarget(rt: EfxRenderTarget): void` — Redirect subsequently recorded draws into a render target, clearing it on entry.
- `efx.graphics.createFont(fontData: EfxFontData, size: number, opts?: { … }): EfxFont` — Bake a fixed glyph atlas from FontData.
- `efx.graphics.createImageData(width: number, height: number, pixels: number[] | Uint8Array<ArrayBufferLike>, opts?: { … }): EfxImageData` — Build CPU pixels as an ImageData.
- `efx.graphics.createMesh(meshData: EfxMeshData): EfxMesh` — Upload all surfaces of MeshData to a GPU mesh.
- `efx.graphics.createMeshData(surfaces: MeshSurfaceData[], materials?: (Material | null)[], opts?: { … }): EfxMeshData` — Build multi-surface MeshData from a surface list.
- `efx.graphics.createParticleSystem(texture: EfxSample, max: number, lifetime: number | [number, number], opts?: ParticleSystemCreateOptions): EfxParticleSystem` — Create a native-backed CPU particle system.
- `efx.graphics.createRenderTarget(width: number, height: number): EfxRenderTarget` — Create a GPU render target with a color and depth attachment.
- `efx.graphics.createTexture(imageData: EfxImageData, opts?: { … }): EfxTexture` — Upload ImageData to a GPU texture.
- `efx.graphics.drawBillboard(texture: EfxSample, pos: Vec3, opts?: { … }): void` — Record one world-space billboard quad.
- `efx.graphics.drawCircle(x: number, y: number, radius: number, opts?: DrawCircleOptions): void` — Record one circle, filled by default or stroked in line mode.
- `efx.graphics.drawLine(points: Vec2[], opts?: DrawLineOptions): void` — Record one open polyline with miter/bevel joins and butt/square caps.
- `efx.graphics.drawMesh(mesh: EfxMesh, opts?: { … }): void` — Draw a whole mesh, depth-tested, under the recorded 3D camera.
- `efx.graphics.drawParticles(system: EfxParticleSystem): void` — Record one batch for a particle system's live particles.
- `efx.graphics.drawPolygon(points: Vec2[], opts?: DrawShapeOptions): void` — Record one simple polygon, filled by default or stroked closed in line mode.
- `efx.graphics.drawQuad(texture: EfxSample, x: number, y: number, opts?: { … }): void` — Record one textured quad.
- `efx.graphics.drawRect(x: number, y: number, width: number, height: number, opts?: DrawShapeOptions): void` — Record one rectangle, filled by default or stroked in line mode.
- `efx.graphics.drawSprites(texture: EfxSample, sprites: { … }[], opts?: { … }): void` — Record a batch of 2D sprite quads from one texture.
- `efx.graphics.drawText(text: string, font: EfxFont, x: number, y: number, opts?: { … }): TextBounds` — Lay out and record 2D text quads.
- `efx.graphics.endRenderTarget(): void` — Return to the default target.
- `efx.graphics.loadAnimationLibrary(path: string): EfxAnimationLibrary` — Load every animation in a glTF/GLB asset into an independent library.
- `efx.graphics.loadFontData(path: string): EfxFontData` — Parse a `.ttf`/`.otf` font into FontData.
- `efx.graphics.loadGltf(path: string): EfxGltfDocument` — Load a glTF/GLB container for extracting multiple resources.
- `efx.graphics.loadImage(path: string): EfxImageData` — Decode a PNG/JPEG image resource to RGBA8.
- `efx.graphics.loadIndexedImage(path: string): IndexedImage` — Decode an indexed PNG resource to raw palette indices and its palette.
- `efx.graphics.loadMeshData(path: string, opts?: { … }): EfxMeshData` — Import a glTF/GLB mesh (materials converted and bound per surface).
- `efx.graphics.makeCapsule(opts?: { … }): EfxMeshData` — Build single-surface vertical capsule MeshData.
- `efx.graphics.makeCube(opts?: { … }): EfxMeshData` — Build single-surface cube MeshData.
- `efx.graphics.makeHeightfield(image: EfxImageData, opts?: { … }): EfxMeshData` — Build single-surface heightfield MeshData from an image's per-pixel luminance: a grid in the XZ plane facing `+Y`, centered on the origin, where Rec.
- `efx.graphics.makePlane(opts?: { … }): EfxMeshData` — Build single-surface plane MeshData (on XZ, facing +Y).
- `efx.graphics.makeSphere(opts?: { … }): EfxMeshData` — Build single-surface UV sphere MeshData.
- `efx.graphics.screenRay(x: number, y: number): ScreenRay` — Cast a world-space ray through a frame-space screen point under the current 3D camera.
- `efx.graphics.setAmbientLight(color: Color | null): void` — Set the scene ambient light, the flat unshadowed fill used by lit mesh surfaces that do not supply their own `Material.ambient` colour.
- `efx.graphics.setBlendMode(mode: EfxBlendMode): void` — Set the frame-local blend render state.
- `efx.graphics.setCamera2D(opts: { … }): void` — Set the 2D virtual pixel frame and its projection state.
- `efx.graphics.setCamera3D(pos: Vec3, target: Vec3, fov: number, opts?: { … }): void` — Set the single 3D camera (separate from the 2D frame).
- `efx.graphics.setClearColor(color: Color): void` — Set the frame clear color.
- `efx.graphics.setClipRect(rect: ClipRect | null): void` — Set the single 2D rectangular clip, or clear it with `null`.
- `efx.graphics.setDirectionalLight(opts: { … } | null): void` — Set the single directional light.
- `efx.graphics.setFog(opts: { … } | null): void` — Set the engine-wide fog (mesh draws only; unlit materials are unaffected).
- `efx.graphics.setLight(slot: number, opts: { … } | null): void` — Set a point-light slot.
- `efx.graphics.setPalette(index: number, colors: Color[]): void` — Set one row of the fixed 256-palette table used by indexed textures.
- `efx.graphics.setPostEffects(list: EfxPostEffect[] | null): void` — Set the declarative post-effect chain.
- `efx.graphics.setRenderScale(scale: number, opts?: { … }): void` — Set the scene-resolution scale and final blit filter.
- `efx.graphics.setShadows(enabled: boolean): void` — Enable or disable the directional-light shadow map.
- `efx.graphics.setViewport3D(rect: ViewportRect | null): void` — Set the single 3D viewport, or restore the full surface with `null`.
- `efx.graphics.whiteTexture: EfxTexture` — Engine-owned 1×1 opaque-white texture usable in any draw (read-only; `destroy()` on it throws).
- `interface EfxAnimationLibrary` — Skeleton-free animation clips keyed by target bone name (opaque native-backed class).
- `interface EfxFont` — A baked glyph atlas plus layout metrics (opaque native-backed class).
- `interface EfxFontData` — A parsed TrueType/OpenType font, CPU only (opaque native-backed class).
- `interface EfxGltfDocument` — A parsed glTF container for extracting multiple independent resources (opaque native-backed class).
- `interface EfxImageData` — Raw CPU pixels plus size and format (opaque native-backed class).
- `interface EfxMesh` — A GPU mesh uploaded from MeshData (opaque native-backed class).
- `interface EfxMeshData` — CPU mesh data holding 1..16 surfaces (opaque native-backed class).
- `interface EfxParticleSystem` — A native-backed CPU particle system.
- `interface EfxRenderTarget` — A GPU render target with color and depth attachments (opaque native-backed class).
- `type EfxSample` — A live Texture or RenderTarget — accepted anywhere a texture is sampled.
- `interface EfxTexture` — A GPU texture (opaque native-backed class).
- `interface MeshBounds` — Axis-aligned mesh bounds as returned by `EfxMesh.bounds`.

## Math

- `efx.math` — Pure-JS math helpers, reached as `efx.math`.
- `EfxMat4.identity(): Mat4` — Build the identity matrix.
- `EfxMat4.multiply(a: Mat4, b: Mat4): Mat4` — Multiply two matrices.
- `EfxMat4.ortho(w: number, h: number, near: number, far: number): Mat4` — Build an orthographic projection.
- `EfxMat4.perspective(fovY: number, aspect: number, near: number, far: number): Mat4` — Build a perspective projection (column-major, GL convention).
- `EfxMat4.rotate(m: Mat4, deg: number, axis: Vec3): Mat4` — Rotate a matrix about an axis.
- `EfxMat4.scale(m: Mat4, v: Vec3): Mat4` — Scale a matrix.
- `EfxMat4.transform(pos: Vec3, yawDeg?: number, pitchDeg?: number, rollDeg?: number, scale?: number | Vec3): Mat4` — Build a model matrix in one call: translate, then yaw/pitch/roll (degrees about +Y/+X/+Z), then scale — `T(pos) · Ry(yaw) · Rx(pitch) · Rz(roll) · S(scale)`.
- `EfxMat4.translate(m: Mat4, v: Vec3): Mat4` — Translate a matrix.
- `EfxQuat.fromAxisAngle(deg: number, axis: Vec3): Quat` — Build a quaternion from an axis and an angle.
- `EfxQuat.identity(): Quat` — Build the identity quaternion.
- `EfxQuat.multiply(a: Quat, b: Quat): Quat` — Multiply two quaternions.
- `EfxQuat.toMat4(q: Quat): Mat4` — Convert a quaternion to a rotation matrix.
- `EfxVec3.add(a: Vec3, b: Vec3): Vec3` — Add two vectors.
- `EfxVec3.cross(a: Vec3, b: Vec3): Vec3` — Compute the cross product.
- `EfxVec3.dot(a: Vec3, b: Vec3): number` — Compute the dot product.
- `EfxVec3.normalize(v: Vec3): Vec3` — Normalize a vector.
- `EfxVec3.scale(v: Vec3, s: number): Vec3` — Scale a vector.
- `EfxVec3.sub(a: Vec3, b: Vec3): Vec3` — Subtract two vectors.
- `efx.math.clamp(v: number, lo: number, hi: number): number` — Clamp `v` into `[lo, hi]`.
- `efx.math.lerp(a: number, b: number, t: number): number` — Linearly interpolate from `a` to `b` by `t`.
- `efx.math.mat4: EfxMat4` — Pure-JS 4×4 matrix helpers.
- `efx.math.quat: EfxQuat` — Pure-JS quaternion helpers.
- `efx.math.vec3: EfxVec3` — Pure-JS 3-component vector helpers.
- `interface EfxMat4` — Pure-JS 4×4 matrix helpers (inputs are never mutated).
- `interface EfxQuat` — Pure-JS quaternion helpers (inputs are never mutated).
- `interface EfxVec3` — Pure-JS 3-component vector helpers (inputs are never mutated).

## Input

- `efx.gamepad` — Gamepad queries and connect/disconnect events over a fixed engine-owned bank of four pad slots, reported by index.
- `efx.keyboard` — Keyboard queries and event subscriptions.
- `efx.mouse` — Mouse queries and event subscriptions.
- `efx.window` — Read-only window metrics, in surface (framebuffer) pixels.
- `EfxGamepadView.axis(axis: EfxGamepadAxis): number` — Read a normalized axis value.
- `EfxGamepadView.isDown(button: EfxGamepadButton): boolean` — Test whether a semantic button is currently held.
- `EfxGamepadView.isPressed(button: EfxGamepadButton): boolean` — Test whether a semantic button transitioned down this frame.
- `EfxGamepadView.isReleased(button: EfxGamepadButton): boolean` — Test whether a semantic button transitioned up this frame.
- `EfxGamepadView.rawAxis(index: number): number` — Read a raw device axis value by index (for unmapped pads).
- `EfxGamepadView.rawButton(index: number): number` — Read a raw device button value by index (for unmapped pads).
- `efx.gamepad.count: number` — Number of currently connected pads.
- `efx.gamepad.get(index: number): EfxGamepadView | null` — Get the pad view for a slot.
- `efx.gamepad.onConnect(fn: (pad: EfxGamepadView) => void): () => void` — Subscribe to pad-connect events.
- `efx.gamepad.onDisconnect(fn: (pad: EfxGamepadView) => void): () => void` — Subscribe to pad-disconnect events.
- `efx.keyboard.isDown(key: EfxKey): boolean` — Test whether a key is currently held.
- `efx.keyboard.isPressed(key: EfxKey): boolean` — Test whether a key transitioned down this frame.
- `efx.keyboard.isReleased(key: EfxKey): boolean` — Test whether a key transitioned up this frame.
- `efx.keyboard.onChar(fn: (e: CharEvent) => void): () => void` — Subscribe to decoded text-input events.
- `efx.keyboard.onDown(fn: (e: KeyboardDownEvent) => void): () => void` — Subscribe to key-down events.
- `efx.keyboard.onUp(fn: (e: KeyboardUpEvent) => void): () => void` — Subscribe to key-up events.
- `efx.mouse.delta: Vec2` — Cursor movement `[dx, dy]` for the current frame, in frame pixels.
- `efx.mouse.isDown(button: EfxMouseButton): boolean` — Test whether a mouse button is currently held.
- `efx.mouse.isPressed(button: EfxMouseButton): boolean` — Test whether a mouse button transitioned down this frame.
- `efx.mouse.isReleased(button: EfxMouseButton): boolean` — Test whether a mouse button transitioned up this frame.
- `efx.mouse.onDown(fn: (e: MouseButtonEvent) => void): () => void` — Subscribe to button-down events.
- `efx.mouse.onMove(fn: (e: MouseMoveEvent) => void): () => void` — Subscribe to move events.
- `efx.mouse.onUp(fn: (e: MouseButtonEvent) => void): () => void` — Subscribe to button-up events.
- `efx.mouse.onWheel(fn: (e: MouseWheelEvent) => void): () => void` — Subscribe to wheel events.
- `efx.mouse.position: Vec2` — Cursor position `[x, y]` in frame pixels — the active 2D frame's space (surface pixels when no frame was ever set), the same space `drawQuad` uses.
- `efx.mouse.wheel: Vec2` — Wheel delta `[dx, dy]` for the current frame.
- `efx.mouse.x: number` — Cursor x in frame pixels (surface pixels when no 2D frame was set).
- `efx.mouse.y: number` — Cursor y in frame pixels (surface pixels when no 2D frame was set).
- `efx.window.dpiScale: number` — Surface-to-logical ratio on high-DPI displays (1.0 otherwise).
- `efx.window.height: number` — Window height in surface pixels.
- `efx.window.size: Vec2` — Window size `[width, height]` in surface pixels.
- `efx.window.width: number` — Window width in surface pixels.
- `interface EfxGamepadView` — A pad slot view: plain data plus query methods.

## Physics

- `efx.physics` — The single physics world.
- `EfxBody.applyForce(v: Vec3): void` — Apply a force for the next `step`.
- `EfxBody.applyImpulse(v: Vec3): void` — Apply an instantaneous impulse.
- `EfxBody.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxBody.setPosition(p: Vec3): void` — Teleport the body: place it at `p` immediately, clearing velocity.
- `EfxCharacter.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxCharacter.moveAndSlide(motion: Vec3): PhysicsMoveResult` — Sweep and slide the capsule.
- `EfxCharacter.setPosition(p: Vec3): void` — Teleport the character: place it at `p` immediately, clearing velocity.
- `efx.physics.clear(): void` — Remove every collider and character from the world (existing handles become destroyed).
- `efx.physics.createBody(shape: PhysicsShape, opts?: { … }): EfxBody` — Create a static, dynamic, or sensor body.
- `efx.physics.createCharacter(radius: number, height: number, opts?: { … }): EfxCharacter` — Create a kinematic capsule character controller.
- `efx.physics.createStaticMesh(mesh: EfxMesh, opts?: { … }): EfxBody` — Create a static triangle-mesh collider from a live Mesh.
- `efx.physics.debugDraw(opts?: { … }): void` — Record an unlit translucent hull for every live collider into the display list (call from a render hook).
- `efx.physics.gravity: Vec3` — World gravity `[x, y, z]` (read-write; default `[0, -9.81, 0]`).
- `efx.physics.iterations: number` — Solver iteration count (read-write positive integer; default 8).
- `efx.physics.overlap(shape: PhysicsShape, opts?: { … }): (EfxBody | EfxCharacter)[]` — Find bodies and characters intersecting a shape (including sensors).
- `efx.physics.raycast(origin: Vec3, direction: Vec3, maxDistance: number, opts?: { … }): PhysicsRayHit | null` — Cast a ray and return the nearest hit.
- `efx.physics.shapeCast(shape: PhysicsShape, from: Vec3, motion: Vec3, opts?: { … }): PhysicsShapeHit | null` — Sweep a shape and return the first hit.
- `efx.physics.step(dt: number): void` — Advance the world.
- `interface EfxBody` — A native-backed collider in the single physics world.
- `interface EfxCharacter` — A native-backed kinematic capsule character controller.

## Audio

- `efx.audio` — Audio playback.
- `EfxAudioData.destroy(): void` — Release the native storage deterministically and idempotently.
- `EfxAudioHandle.destroy(): void` — Stop and release the handle deterministically and idempotently.
- `EfxAudioHandle.pause(): void` — Pause this playback; `playing` becomes `false` and it can be resumed.
- `EfxAudioHandle.resume(): void` — Resume a paused playback.
- `EfxAudioHandle.stop(): void` — Stop this playback immediately (it cannot be resumed afterwards).
- `EfxAudioStream.destroy(): void` — Release the native storage deterministically and idempotently.
- `efx.audio.loadAudioData(path: string): EfxAudioData` — Decode a WAV or MP3 resource into fully-decoded PCM.
- `efx.audio.loadAudioStream(path: string): EfxAudioStream` — Open a WAV or MP3 resource as a streamed source.
- `efx.audio.playAudio(source: EfxAudioData | EfxAudioStream, opts?: { … }): EfxAudioHandle | null` — Start an `AudioData` or `AudioStream` playback.
- `efx.audio.volume: number` — Master output gain applied to all playback.
- `interface EfxAudioData` — Fully-decoded PCM loaded from the resource root (opaque native-backed class).
- `interface EfxAudioHandle` — One playing audio handle (opaque native-backed class).
- `interface EfxAudioStream` — A streamed audio resource; each `playAudio` opens an independent decoder (opaque native-backed class).

## IO

- `efx.io` — Synchronous resource loaders, reached as `efx.io`.
- `efx.io.loadData(path: string): Uint8Array` — Read a resource as raw bytes.
- `efx.io.loadText(path: string): string` — Read a UTF-8 text resource.

## Values

- `efx.color` — Named color constants, reached as `efx.color`: the CSS basic 16 plus `transparent`.
- `efx.color.aqua: Color` — `[0, 1, 1, 1]`.
- `efx.color.black: Color` — `[0, 0, 0, 1]`.
- `efx.color.blue: Color` — `[0, 0, 1, 1]`.
- `efx.color.fuchsia: Color` — `[1, 0, 1, 1]`.
- `efx.color.gray: Color` — `[0.5, 0.5, 0.5, 1]`.
- `efx.color.green: Color` — `[0, 0.5, 0, 1]`.
- `efx.color.lime: Color` — `[0, 1, 0, 1]`.
- `efx.color.maroon: Color` — `[0.5, 0, 0, 1]`.
- `efx.color.navy: Color` — `[0, 0, 0.5, 1]`.
- `efx.color.olive: Color` — `[0.5, 0.5, 0, 1]`.
- `efx.color.purple: Color` — `[0.5, 0, 0.5, 1]`.
- `efx.color.red: Color` — `[1, 0, 0, 1]`.
- `efx.color.silver: Color` — `[0.75, 0.75, 0.75, 1]`.
- `efx.color.teal: Color` — `[0, 0.5, 0.5, 1]`.
- `efx.color.transparent: Color` — `[0, 0, 0, 0]`.
- `efx.color.white: Color` — `[1, 1, 1, 1]`.
- `efx.color.yellow: Color` — `[1, 1, 0, 1]`.
- `type AmbientChannel` — An ambient channel: a base color and/or a sampled map plus channel, strength, and UV controls.
- `interface AmbientMapOptions` — The ambient material channel.
- `interface AnimationClipInfo` — Read-only metadata for one clip in an EfxAnimationLibrary.
- `interface BoxShape` — An axis-aligned box collider.
- `interface CapsuleShape` — A vertical capsule collider.
- `interface ClipRect` — A `{ x, y, w, h }` rectangle in 2D frame pixels for `setClipRect`.
- `type Color` — An RGBA color: four normalized floats in `0..1`, ordered `[r, g, b, a]`.
- `type FlatIndices` — Flat index arrays: a plain array or a typed array of unsigned integers.
- `type FlatNumbers` — Flat floating-point attribute arrays: a plain array or a typed array.
- `interface FontOutline` — A baked outline ring around glyphs.
- `interface FontShadow` — A baked blurred shadow behind glyphs.
- `type Mat4` — A column-major 4×4 matrix as a flat 16-number array.
- `interface Material` — A per-surface Phong material with an optional two-tone diffuse ramp.
- `interface MeshShape` — A static triangle-mesh collider built from a live Mesh.
- `interface MeshSurfaceData` — One mesh surface's attribute arrays (a Godot surface / glTF primitive).
- `interface PhongChannel` — A diffuse/emissive Phong channel.
- `type PhysicsShape` — A collision shape accepted by bodies and by the spatial queries.
- `interface PoseSample` — One pose sample: a clip sampled at `time` (seconds) with an optional blend `weight` (normalized engine-side across an array; a single sample ignores it).
- `type Quat` — A quaternion `[x, y, z, w]`.
- `interface SourceRect` — A `{ x, y, w, h }` rectangle in texture pixels.
- `interface SpecularChannel` — The specular Phong channel (adds a shininess exponent).
- `interface SphereShape` — A sphere collider.
- `interface ToonShading` — A two-tone diffuse ramp for a lit material.
- `type Vec2` — A 2-component vector `[x, y]` (frame pixels for 2D APIs, world units for 3D).
- `type Vec3` — A 3-component vector `[x, y, z]` in world units.
- `interface ViewportRect` — A `{ x, y, w, h }` rectangle in 2D frame pixels for `setViewport3D`.

## Configuration

- `interface BloomPostEffect` — A bloom post effect.
- `interface BlurPostEffect` — A separable gaussian blur post effect.
- `interface ColorFilterPostEffect` — A color-filter post effect (identity with all defaults).
- `interface DrawCircleOptions` — Options for `drawCircle`.
- `interface DrawLineOptions` — Options for `drawLine`.
- `interface DrawShapeOptions` — Options for the shape verbs `drawRect`, `drawCircle`, and `drawPolygon`.
- `type EfxPostEffect` — One entry of the declarative post-effect chain (`setPostEffects`).
- `interface EmissionShapeOptions` — Emission volume for a particle system.
- `interface ParticleSystemCreateOptions` — Options for `createParticleSystem` (`texture`, `max`, and `lifetime` are positional).
- `interface ParticleSystemOptions` — Full particle configuration; the creation inputs (`texture`, `max`, `lifetime`) are positional on `createParticleSystem`.
- `type ParticleSystemSetOptions` — Partial update bag for `ParticleSystem.set`.

## Events

- `interface CharEvent` — Payload of a text-input event.
- `interface KeyboardDownEvent` — Payload of a key-down event.
- `interface KeyboardUpEvent` — Payload of a key-up event.
- `interface MouseButtonEvent` — Payload of a mouse button event.
- `interface MouseMoveEvent` — Payload of a mouse move event.
- `interface MouseWheelEvent` — Payload of a mouse wheel event.

## Enums

- `type EfxBlendMode` — Blend mode for 2D quads, sprites, and particle batches.
- `type EfxFacing` — Quad render mode for world-space billboards and particles.
- `type EfxGamepadAxis` — The engine-owned semantic gamepad axis identifier set.
- `type EfxGamepadButton` — The engine-owned semantic gamepad button identifier set.
- `type EfxKey` — The engine-owned lowercase keyboard identifier set.
- `type EfxMod` — An active keyboard modifier name reported in an event's `mods`.
- `type EfxMouseButton` — The engine-owned mouse button identifier set.
- `type NoiseType` — The procedural noise algorithm behind `noise.noise2`/`noise3`/`fill2`.
- `type NoiseWarp` — The domain warp applied to coordinates before sampling.

## Results

- `interface IndexedImage` — Result of `graphics.loadIndexedImage`: the decoded palette-index bitmap plus the PNG's palette colors.
- `interface PhysicsContact` — One contact reported on a dynamic body's `contacts` list.
- `interface PhysicsMoveCollision` — One collision reported by `Character.moveAndSlide`.
- `interface PhysicsMoveResult` — The result of `Character.moveAndSlide`.
- `interface PhysicsRayHit` — One raycast hit.
- `interface PhysicsShapeHit` — One shape-cast hit.
- `interface ScreenRay` — A world-space picking ray returned by `graphics.screenRay`.
- `interface TextBounds` — Laid-out text bounds returned by `drawText` / `Font.measure`.

## Noise

- `efx.noise` — Deterministic procedural noise.
- `efx.noise.fill2(buf: Float32Array, w: number, h: number, opts?: { … }): void` — Fill a buffer with a 2D noise grid in one call: value `(col, row)` lands at `buf[row * w + col]` and equals `noise2(col, row, opts)`.
- `efx.noise.imageData(w: number, h: number, opts?: { … }): EfxImageData` — Build a `w*h` noise `ImageData` in one call: the raw values are mapped linearly from `domain` onto `[0, 255]` (clamped) into grayscale RGB, or into the alpha channel with white RGB when `alpha: true`.
- `efx.noise.noise2(x: number, y: number, opts?: { … }): number` — Sample 2D noise at a point.
- `efx.noise.noise3(x: number, y: number, z: number, opts?: { … }): number` — Sample 3D noise at a point (same options and ranges as `noise2`).

## Runtime

- `efx.time` — The engine-owned script clock.
- `efx.time.now: number` — Seconds elapsed since the script started, snapshotted at frame start so every read within one frame is identical.

## Video

- `efx.video` — The `efx.video` sub-namespace: MPEG-1 video playback.
- `EfxVideo.destroy(): void` — Release the decoder, texture, and audio deterministically and idempotently.
- `EfxVideo.pause(): void` — Hold the current time until `play()` is called again.
- `EfxVideo.play(): void` — Start (or resume) playback; after `ended`, restarts from the beginning.
- `efx.video.openVideo(path: string, opts?: { … }): EfxVideo` — Open an MPEG-1 resource from the resource root.
- `interface EfxVideo` — A playing MPEG-1 video (opaque native-backed class).
