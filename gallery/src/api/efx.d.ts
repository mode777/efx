// Type definitions for the EFX script-facing API.
//
// This is a LIVING DOCUMENT: it describes the current public `efx` surface
// and grows with it. Update this file in the same change as any script-facing
// API change, then regenerate the committed reference docs/api/ from it
// (see AGENTS.md).
//
// It covers the whole current surface: environment and lifecycle hooks, 2D
// drawing, the 3D core and procedural primitives, lights and Phong materials,
// render targets and post effects, the resource/glTF import layer, CPU
// skinning, fonts and text, keyboard/mouse/gamepad input, CommonJS script
// modules, billboards/particles, and the physics world. The `--repl` console
// mode adds no API — it drives this same namespace from stdin.
//
// The declarations are global/ambient so they can be loaded verbatim into the
// gallery editor (Monaco `addExtraLib`) and type-checked by `tsc`.

/**
 * @packageDocumentation
 * @groupDescription Start Here
 * The `efx` global and the sub-namespaces it offers.
 * @groupDescription Graphics
 * 2D/3D drawing, cameras, lights, materials, text, post FX, and GPU resources.
 * @groupDescription Math
 * Pure-JS `mat4`, `vec3`, and `quat` helpers.
 * @groupDescription Input
 * Keyboard, mouse, window, and gamepad queries and events.
 * @groupDescription Physics
 * The single physics world: bodies, a character controller, and queries.
 * @groupDescription Audio
 * Streamed music and engine-mixed sound effects.
 * @groupDescription Noise
 * Deterministic procedural noise: point queries, bulk fills, and textures.
 * @groupDescription IO
 * Synchronous resource loaders.
 * @groupDescription Values
 * Shared value records, primitive aliases, and descriptors.
 * @groupDescription Configuration
 * Option and parameter bags that are not inlined into their operations.
 * @groupDescription Events
 * Payloads delivered to event callbacks.
 * @groupDescription Enums
 * Fixed string-union identifier sets.
 * @groupDescription Results
 * Records returned by queries and layout operations.
 */

/**
 * An RGBA color: four normalized floats in `0..1`, ordered `[r, g, b, a]`.
 * Most lighting and material channels ignore the alpha component.
 *
 * @example
 * ```js
 * efx.graphics.setClearColor([0.05, 0.05, 0.1, 1]);
 * efx.graphics.drawQuad(tex, 0, 0, { color: [1, 0.5, 0, 1] });
 * ```
 * @group Values
 */
type Color = [number, number, number] | [number, number, number, number];

/**
 * A 2-component vector `[x, y]` (frame pixels for 2D APIs, world units for 3D).
 *
 * @group Values
 */
type Vec2 = [number, number];

/**
 * A 3-component vector `[x, y, z]` in world units.
 *
 * @group Values
 */
type Vec3 = [number, number, number];

/**
 * A column-major 4×4 matrix as a flat 16-number array.
 *
 * @example
 * ```js
 * const model = efx.math.mat4.translate(
 *   efx.math.mat4.rotate(efx.math.mat4.identity(), 45, [0, 1, 0]),
 *   [0, 0.5, 0],
 * );
 * efx.graphics.drawMesh(mesh, { transform: model });
 * ```
 * @group Values
 */
type Mat4 = [
  number, number, number, number,
  number, number, number, number,
  number, number, number, number,
  number, number, number, number,
];

/**
 * A quaternion `[x, y, z, w]`.
 *
 * @example
 * ```js
 * const q = efx.math.quat.fromAxisAngle(90, [0, 1, 0]);
 * const m = efx.math.quat.toMat4(q);
 * ```
 * @group Values
 */
type Quat = [number, number, number, number];

// ---------------------------------------------------------------------------
// Input: keyboard, mouse & window
// ---------------------------------------------------------------------------

/**
 * The engine-owned lowercase keyboard identifier set.
 *
 * @group Enums
 */
type EfxKey =
  | 'a' | 'b' | 'c' | 'd' | 'e' | 'f' | 'g' | 'h' | 'i' | 'j' | 'k' | 'l'
  | 'm' | 'n' | 'o' | 'p' | 'q' | 'r' | 's' | 't' | 'u' | 'v' | 'w' | 'x'
  | 'y' | 'z'
  | '0' | '1' | '2' | '3' | '4' | '5' | '6' | '7' | '8' | '9'
  | 'f1' | 'f2' | 'f3' | 'f4' | 'f5' | 'f6' | 'f7' | 'f8' | 'f9' | 'f10'
  | 'f11' | 'f12'
  | 'space' | 'apostrophe' | 'comma' | 'minus' | 'period' | 'slash'
  | 'semicolon' | 'equal' | 'leftbracket' | 'backslash' | 'rightbracket'
  | 'grave' | 'escape' | 'enter' | 'tab' | 'backspace' | 'insert' | 'delete'
  | 'right' | 'left' | 'down' | 'up' | 'pageup' | 'pagedown' | 'home' | 'end'
  | 'capslock' | 'scrolllock' | 'numlock' | 'printscreen' | 'pause'
  | 'kp0' | 'kp1' | 'kp2' | 'kp3' | 'kp4' | 'kp5' | 'kp6' | 'kp7' | 'kp8'
  | 'kp9' | 'kpdecimal' | 'kpdivide' | 'kpmultiply' | 'kpsubtract' | 'kpadd'
  | 'kpenter' | 'kpequal'
  | 'lshift' | 'lctrl' | 'lalt' | 'lsuper'
  | 'rshift' | 'rctrl' | 'ralt' | 'rsuper'
  | 'menu';

/**
 * The engine-owned mouse button identifier set.
 *
 * @group Enums
 */
type EfxMouseButton = 'left' | 'right' | 'middle';

/**
 * An active keyboard modifier name reported in an event's `mods`.
 *
 * @group Enums
 */
type EfxMod = 'shift' | 'ctrl' | 'alt' | 'super';

/**
 * Payload of a key-down event.
 *
 * @group Events
 */
interface KeyboardDownEvent {
  /** The key that went down. */
  key: EfxKey;
  /** `true` when this is an auto-repeat rather than the initial press. */
  repeat: boolean;
  /** Modifier keys held at the moment of the event. */
  mods: EfxMod[];
}

/**
 * Payload of a key-up event.
 *
 * @group Events
 */
interface KeyboardUpEvent {
  /** The key that went up. */
  key: EfxKey;
  /** Modifier keys held at the moment of the event. */
  mods: EfxMod[];
}

/**
 * Payload of a text-input event.
 *
 * @group Events
 */
interface CharEvent {
  /** The decoded character, e.g. `'A'` (may be more than one UTF-16 unit). */
  char: string;
}

/**
 * Payload of a mouse button event.
 *
 * @group Events
 */
interface MouseButtonEvent {
  /** The button that changed state. */
  button: EfxMouseButton;
  /** Cursor x in frame pixels (surface pixels when no 2D frame was set). */
  x: number;
  /** Cursor y in frame pixels (surface pixels when no 2D frame was set). */
  y: number;
  /** Modifier keys held at the moment of the event. */
  mods: EfxMod[];
}

/**
 * Payload of a mouse move event.
 *
 * @group Events
 */
interface MouseMoveEvent {
  /** Cursor x in frame pixels (surface pixels when no 2D frame was set). */
  x: number;
  /** Cursor y in frame pixels (surface pixels when no 2D frame was set). */
  y: number;
  /** Horizontal movement since the previous frame, in frame pixels. */
  dx: number;
  /** Vertical movement since the previous frame, in frame pixels. */
  dy: number;
}

/**
 * Payload of a mouse wheel event.
 *
 * @group Events
 */
interface MouseWheelEvent {
  /** Horizontal scroll delta for this frame. */
  dx: number;
  /** Vertical scroll delta for this frame. */
  dy: number;
}

/**
 * Keyboard queries and event subscriptions. Queries report current frame
 * state; `isPressed`/`isReleased` are one-frame edges. Each event
 * registration returns an idempotent unsubscribe function.
 *
 * @example
 * ```js
 * efx.keyboard.onDown((e) => {
 *   if (e.repeat) return;
 *   if (e.key === 'space') nova(pointerX, pointerY);
 * });
 *
 * efx.registerUpdateHook(() => {
 *   if (efx.keyboard.isDown('left') || efx.keyboard.isDown('a')) wx -= 240;
 * });
 * ```
 * @group Input
 */
interface EfxKeyboard {
  /**
   * Test whether a key is currently held.
   *
   * @param key - Key name to test.
   * @returns `true` while `key` is held; throws `TypeError` for an unknown key name.
   */
  isDown(key: EfxKey): boolean;
  /**
   * Test whether a key transitioned down this frame.
   *
   * @param key - Key name to test.
   * @returns `true` on the frame `key` transitioned down; throws `TypeError` for an unknown key.
   */
  isPressed(key: EfxKey): boolean;
  /**
   * Test whether a key transitioned up this frame.
   *
   * @param key - Key name to test.
   * @returns `true` on the frame `key` transitioned up; throws `TypeError` for an unknown key.
   */
  isReleased(key: EfxKey): boolean;
  /**
   * Subscribe to key-down events.
   *
   * @param fn - Called with each key-down event, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onDown(fn: (e: KeyboardDownEvent) => void): () => void;
  /**
   * Subscribe to key-up events.
   *
   * @param fn - Called with each key-up event, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onUp(fn: (e: KeyboardUpEvent) => void): () => void;
  /**
   * Subscribe to decoded text-input events.
   *
   * @param fn - Called with each character event, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onChar(fn: (e: CharEvent) => void): () => void;
}

/**
 * Mouse queries and event subscriptions. Queries report current frame state;
 * `isPressed`/`isReleased` are one-frame edges. Each event registration
 * returns an idempotent unsubscribe function. All coordinates are surface
 * (framebuffer) pixels with a top-left origin and y down — the same space as
 * `drawQuad` and the 2D frame.
 *
 * @example
 * ```js
 * efx.mouse.onMove((e) => { pointerX = e.x; pointerY = e.y; });
 * efx.mouse.onWheel((e) => { brush *= (1 - e.dy * 0.09); });
 *
 * efx.registerUpdateHook(() => {
 *   if (efx.mouse.isDown('left')) well = 1;
 * });
 * ```
 * @group Input
 */
interface EfxMouse {
  /**
   * Test whether a mouse button is currently held.
   *
   * @param button - Button name to test.
   * @returns `true` while `button` is held; throws `TypeError` for an unknown button.
   */
  isDown(button: EfxMouseButton): boolean;
  /**
   * Test whether a mouse button transitioned down this frame.
   *
   * @param button - Button name to test.
   * @returns `true` on the frame `button` transitioned down.
   */
  isPressed(button: EfxMouseButton): boolean;
  /**
   * Test whether a mouse button transitioned up this frame.
   *
   * @param button - Button name to test.
   * @returns `true` on the frame `button` transitioned up.
   */
  isReleased(button: EfxMouseButton): boolean;
  /**
   * Subscribe to button-down events.
   *
   * @param fn - Called with each button-down event, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onDown(fn: (e: MouseButtonEvent) => void): () => void;
  /**
   * Subscribe to button-up events.
   *
   * @param fn - Called with each button-up event, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onUp(fn: (e: MouseButtonEvent) => void): () => void;
  /**
   * Subscribe to move events.
   *
   * @param fn - Called with each move event, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onMove(fn: (e: MouseMoveEvent) => void): () => void;
  /**
   * Subscribe to wheel events.
   *
   * @param fn - Called with each wheel event, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onWheel(fn: (e: MouseWheelEvent) => void): () => void;
  /**
   * Cursor position `[x, y]` in frame pixels — the active 2D frame's space
   * (surface pixels when no frame was ever set), the same space `drawQuad`
   * uses. Deltas use the same scale; `wheel` is unscaled.
   */
  readonly position: Vec2;
  /** Cursor x in frame pixels (surface pixels when no 2D frame was set). */
  readonly x: number;
  /** Cursor y in frame pixels (surface pixels when no 2D frame was set). */
  readonly y: number;
  /** Cursor movement `[dx, dy]` for the current frame, in frame pixels. */
  readonly delta: Vec2;
  /** Wheel delta `[dx, dy]` for the current frame. */
  readonly wheel: Vec2;
}

/**
 * Read-only window metrics, in surface (framebuffer) pixels. On high-DPI
 * displays the surface is larger than the logical window; `dpiScale` is the
 * surface-to-logical ratio.
 *
 * @example
 * ```js
 * const [w, h] = efx.window.size;
 * const logicalW = w / efx.window.dpiScale;
 * ```
 * @group Input
 */
interface EfxWindow {
  /** Window size `[width, height]` in surface pixels. */
  readonly size: Vec2;
  /** Window width in surface pixels. */
  readonly width: number;
  /** Window height in surface pixels. */
  readonly height: number;
  /** Surface-to-logical ratio on high-DPI displays (1.0 otherwise). */
  readonly dpiScale: number;
}

// ---------------------------------------------------------------------------
// Gamepad input
// ---------------------------------------------------------------------------

/**
 * The engine-owned semantic gamepad button identifier set.
 *
 * @group Enums
 */
type EfxGamepadButton =
  | 'south' | 'east' | 'west' | 'north'
  | 'leftShoulder' | 'rightShoulder' | 'leftTrigger' | 'rightTrigger'
  | 'back' | 'start' | 'guide' | 'leftStick' | 'rightStick'
  | 'dpadUp' | 'dpadDown' | 'dpadLeft' | 'dpadRight';

/**
 * The engine-owned semantic gamepad axis identifier set.
 *
 * @group Enums
 */
type EfxGamepadAxis =
  | 'leftX' | 'leftY' | 'rightX' | 'rightY' | 'leftTrigger' | 'rightTrigger';

/**
 * A pad slot view: plain data plus query methods. Not a resource — there is
 * nothing to create or destroy.
 * @group Input
 */
interface EfxGamepadView {
  /** Slot index this view reports (0-based). */
  readonly index: number;
  /** `true` while a pad occupies this slot. */
  readonly connected: boolean;
  /** Device name string reported by the platform. */
  readonly name: string;
  /** `true` when a semantic mapping was found (else only `rawButton`/`rawAxis`). */
  readonly mapped: boolean;
  /**
   * Test whether a semantic button is currently held.
   *
   * @param button - Semantic button name.
   * @returns `true` while `button` is held; throws `TypeError` for an unknown button.
   */
  isDown(button: EfxGamepadButton): boolean;
  /**
   * Test whether a semantic button transitioned down this frame.
   *
   * @param button - Semantic button name.
   * @returns `true` on the frame `button` transitioned down.
   */
  isPressed(button: EfxGamepadButton): boolean;
  /**
   * Test whether a semantic button transitioned up this frame.
   *
   * @param button - Semantic button name.
   * @returns `true` on the frame `button` transitioned up.
   */
  isReleased(button: EfxGamepadButton): boolean;
  /**
   * Read a normalized axis value.
   *
   * @param axis - Semantic axis name.
   * @returns Stick axes in `-1..1` and trigger axes in `0..1`; throws `TypeError` for an unknown axis.
   */
  axis(axis: EfxGamepadAxis): number;
  /**
   * Read a raw device button value by index (for unmapped pads).
   *
   * @param index - Raw button index.
   * @returns The raw device value (0 when out of range).
   */
  rawButton(index: number): number;
  /**
   * Read a raw device axis value by index (for unmapped pads).
   *
   * @param index - Raw axis index.
   * @returns The raw device value (0 when out of range).
   */
  rawAxis(index: number): number;
}

/**
 * Gamepad queries and connect/disconnect events over a fixed engine-owned
 * bank of four pad slots, reported by index.
 *
 * @example
 * ```js
 * efx.gamepad.onConnect((pad) => efx.log('pad: ' + pad.name));
 * efx.registerUpdateHook(() => {
 *   const pad = efx.gamepad.get(0);
 *   if (!pad) return;
 *   if (pad.isDown('rightTrigger')) boost = 1;
 *   x += pad.axis('leftX') * speed * dt;
 * });
 * ```
 * @group Input
 */
interface EfxGamepad {
  /** Number of currently connected pads. */
  readonly count: number;
  /**
   * Get the pad view for a slot.
   *
   * @param index - Slot index (0-based).
   * @returns The pad view, or `null` when the slot is empty; throws `TypeError` for a non-numeric index.
   */
  get(index: number): EfxGamepadView | null;
  /**
   * Subscribe to pad-connect events.
   *
   * @param fn - Called with the pad view when a pad connects, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onConnect(fn: (pad: EfxGamepadView) => void): () => void;
  /**
   * Subscribe to pad-disconnect events.
   *
   * @param fn - Called with the pad view when a pad disconnects, before the update hooks.
   * @returns An idempotent unsubscribe function.
   */
  onDisconnect(fn: (pad: EfxGamepadView) => void): () => void;
}

// ---------------------------------------------------------------------------
// Resource types
// ---------------------------------------------------------------------------

/**
 * Raw CPU pixels plus size and format (opaque native-backed class).
 *
 * @group Graphics
 */
interface EfxImageData {
  /** Image width in pixels. Throws `TypeError` when destroyed. */
  readonly width: number;
  /** Image height in pixels. Throws `TypeError` when destroyed. */
  readonly height: number;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A GPU texture (opaque native-backed class).
 *
 * @group Graphics
 */
interface EfxTexture {
  /** Texture width in pixels. Throws `TypeError` when destroyed. */
  readonly width: number;
  /** Texture height in pixels. Throws `TypeError` when destroyed. */
  readonly height: number;
  /**
   * Replace the full texture contents with same-size pixel data. Only
   * textures created with `{ dynamic: true }` support updates; every member
   * throws `TypeError` on a destroyed texture or a size or pixel-format
   * mismatch.
   *
   * @example
   * ```js
   * const tex = efx.graphics.createTexture(img, { dynamic: true });
   * function update() {
   *     tex.update(efx.graphics.createImageData(tex.width, tex.height, nextFramePixels()));
   * }
   * ```
   */
  update(imageData: EfxImageData): void;
  /**
   * Replace one pixel region of the texture, preserving every texel outside
   * that rectangle. `x` and `y` are required integer pixel coordinates for
   * the destination top-left corner; `opts.sourceRect` optionally uploads
   * only an integer-pixel crop of `imageData` (default: the whole ImageData)
   * and the copied region must fit inside the texture. Only dynamic textures
   * support updates. Throws `TypeError` for invalid argument types/options,
   * destroyed or non-dynamic textures, or pixel-format mismatches; throws
   * `RangeError` for non-integer, empty, or out-of-bounds rectangles.
   * Updates are validated atomically, and multiple updates in one frame
   * apply in call order with overlapping regions resolved last-write-wins.
   *
   * @example
   * ```js
   * const patch = efx.graphics.createImageData(16, 16, patchPixels);
   * tex.update(patch, 24, 16);
   * tex.update(atlas, 0, 0, { sourceRect: { x: 32, y: 0, w: 16, h: 16 } });
   * ```
   */
  update(imageData: EfxImageData, x: number, y: number,
         opts?: TextureUpdateOptions): void;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A GPU render target with color and depth attachments (opaque native-backed class).
 *
 * @group Graphics
 */
interface EfxRenderTarget {
  /** Target width in pixels. Throws `TypeError` when destroyed. */
  readonly width: number;
  /** Target height in pixels. Throws `TypeError` when destroyed. */
  readonly height: number;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A live Texture or RenderTarget — accepted anywhere a texture is sampled.
 *
 * @group Graphics
 */
type EfxSample = EfxTexture | EfxRenderTarget;

/**
 * CPU mesh data holding 1..16 surfaces (opaque native-backed class).
 *
 * @group Graphics
 */
interface EfxMeshData {
  /** Number of surfaces (1..16). */
  readonly surfaceCount: number;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A GPU mesh uploaded from MeshData (opaque native-backed class).
 *
 * @group Graphics
 */
interface EfxMesh {
  /** Number of surfaces (1..16). */
  readonly surfaceCount: number;
  /** Number of joints carried by the imported skeleton (0 for a static mesh). */
  readonly jointCount: number;
  /** Joint names in joint order (`''` for an unnamed joint). Fresh plain data. */
  readonly jointNames: string[];
  /** Populated animation-library slot names, including `''` for the default slot. */
  readonly animationLibraryNames: string[];
  /**
   * Axis-aligned bounds of the mesh geometry (bind pose for skinned meshes),
   * carried from the MeshData at upload: the box `min`/`max` and its derived
   * `center` and bounding-sphere `radius`. Feeds the engine's frustum
   * culling; read it to debug culled draws. Fresh plain data — mutating it
   * does not affect the engine. Throws `TypeError` when destroyed.
   */
  readonly bounds: MeshBounds;
  /**
   * CPU-pose this skinned mesh in place. Keeps no playback state — the script
   * owns the clock.
   *
   * @param pose - One pose sample, or an array of samples to blend.
   */
  pose(pose: PoseSample | PoseSample[]): void;
  /**
   * Copy and bone-name-rebind an animation library into this mesh.
   *
   * @param lib - Live source library; it may be destroyed immediately after.
   * @param name - Slot name (`''` = default library, bare clip names).
   */
  setAnimationLibrary(lib: EfxAnimationLibrary, name?: string): void;
  /** Remove a library slot (`''` = the default/imported clips). */
  removeAnimationLibrary(name?: string): void;
  /**
   * Joint world transform after the last pose (or bind pose): joint-local to
   * mesh space, as a fresh column-major `Mat4`.
   */
  jointMatrix(joint: string | number): Mat4;
  /**
   * Skin matrix after the last pose (or bind pose): bind space to posed mesh
   * space (`jointMatrix · inverseBind`), as a fresh column-major `Mat4`.
   */
  skinMatrix(joint: string | number): Mat4;
  /**
   * Bind a Phong material to one surface of this mesh.
   *
   * @param surfaceIndex - Surface to bind (`0`-based).
   * @param mat - Material object, or `null` to restore the engine default.
   */
  setSurfaceMaterial(surfaceIndex: number, mat: Material | null): void;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A parsed glTF container for extracting multiple independent resources
 * (opaque native-backed class). See {@link EfxGraphics.loadGltf}.
 *
 * @group Graphics
 */
interface EfxGltfDocument {
  /** Mesh names in source order (`meshN` for unnamed meshes). */
  readonly meshNames: string[];
  /** Animation names in source order (`clipN` for unnamed animations). */
  readonly animationNames: string[];
  /** Extract one mesh into an independent MeshData. */
  createMeshData(opts?: LoadMeshDataOptions): EfxMeshData;
  /** Extract every animation into an independent library. */
  createAnimationLibrary(): EfxAnimationLibrary;
  /** Release the parsed container deterministically and idempotently. */
  destroy(): void;
}

/**
 * Read-only metadata for one clip in an {@link EfxAnimationLibrary}.
 *
 * `duration` is the clip length in seconds — the latest sample time across the
 * clip's tracks, and `0` when the clip has no tracks or keyframes.
 * `trackCount` is the number of tracks in the library clip after extraction
 * drops channels whose target node has no name; it is not the number of tracks
 * that bind to a particular mesh.
 *
 * @group Values
 */
interface AnimationClipInfo {
  /** Clip name; equals the same index in `clipNames`. */
  name: string;
  /** Length in seconds: the latest sample time across the clip's tracks. */
  duration: number;
  /** Surviving track count before bone-name binding. */
  trackCount: number;
}

/**
 * Skeleton-free animation clips keyed by target bone name (opaque
 * native-backed class). Copy it into a mesh with `Mesh.setAnimationLibrary`.
 *
 * @group Graphics
 */
interface EfxAnimationLibrary {
  /** Clip names in source order (`clipN` for unnamed animations). */
  readonly clipNames: string[];
  /** Per-clip metadata in source order, parallel to `clipNames`. */
  readonly clipInfo: AnimationClipInfo[];
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * Axis-aligned mesh bounds as returned by `EfxMesh.bounds`.
 *
 * @group Graphics
 */
interface MeshBounds {
  /** Box minimum `[x, y, z]`. */
  min: Vec3;
  /** Box maximum `[x, y, z]`. */
  max: Vec3;
  /** Box center `[x, y, z]`. */
  center: Vec3;
  /** Bounding-sphere radius of the box. */
  radius: number;
}

// ---------------------------------------------------------------------------
// Font + text
// ---------------------------------------------------------------------------

/**
 * A parsed TrueType/OpenType font, CPU only (opaque native-backed class).
 *
 * @group Graphics
 */
interface EfxFontData {
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A baked glyph atlas plus layout metrics (opaque native-backed class).
 *
 * @group Graphics
 */
interface EfxFont {
  /** Pixel size the atlas was baked at. */
  readonly size: number;
  /** Line advance in pixels for the baked size. */
  readonly lineHeight: number;
  /** Distance from the baseline to the top of the em box, in pixels. */
  readonly ascent: number;
  /** Distance from the baseline to the bottom of the em box, in pixels. */
  readonly descent: number;
  /**
   * Lay out text against this font without drawing it.
   *
   * @param text - Text to measure.
   * @param opts - Optional alignment, wrap, and scale (matching a later draw).
   * @returns The laid-out bounds.
   */
  measure(text: string, opts?: TextOptions): TextBounds;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A baked outline ring around glyphs.
 *
 * @group Values
 */
interface FontOutline {
  /** Outline thickness in pixels (must be > 0). */
  width: number;
}

/**
 * A baked blurred shadow behind glyphs.
 *
 * @group Values
 */
interface FontShadow {
  /** Blur radius in pixels (must be > 0). */
  blur: number;
  /** Pixel offset `[dx, dy]`; defaults to `[0, 0]`. */
  offset?: Vec2;
}

/**
 * Options for `createFont`.
 *
 * @example
 * ```js
 * const title = efx.graphics.createFont(efx.graphics.loadFontData('font.ttf'), 44, {
 *   outline: { width: 2 },
 *   shadow: { blur: 3, offset: [2, 2] },
 * });
 * const body = efx.graphics.createFont(efx.graphics.loadFontData('font.ttf'), 24);
 * ```
 * @hidden
 * @inline
 */
interface CreateFontOptions {
  /** Codepoints to bake; defaults to the printable Latin-1 set. */
  glyphs?: string;
  /** Atlas gutter in pixels (default 1). */
  padding?: number;
  /** Atlas sampler filter (default `'linear'`). */
  filter?: 'linear' | 'nearest';
  /** Baked outline ring; `null`/omitted bakes none. */
  outline?: FontOutline | null;
  /** Baked blurred shadow; `null`/omitted bakes none. */
  shadow?: FontShadow | null;
}

/**
 * Options for `drawText` / `Font.measure`.
 *
 * @example
 * ```js
 * efx.graphics.drawText(paragraph, body, 40, 168, {
 *   width: 560,
 *   align: 'justify',
 *   color: [0.85, 0.88, 0.95, 1],
 * });
 * ```
 * @hidden
 * @inline
 */
interface TextOptions {
  /** Horizontal alignment (default `'left'`); `'justify'` requires `width`. */
  align?: 'left' | 'center' | 'right' | 'justify';
  /** Vertical alignment relative to `y` (default `'top'`). */
  valign?: 'top' | 'middle' | 'bottom';
  /** Wrap width in pixels; required for `'justify'`. */
  width?: number;
  /** Line advance in pixels; defaults to the font's `lineHeight`. */
  lineHeight?: number;
  /** Fill color (default opaque white). */
  color?: Color;
  /** Baked-outline color (default black). */
  outlineColor?: Color;
  /** Baked-shadow color (default black). */
  shadowColor?: Color;
  /** Rotation in degrees about the anchor (default 0). */
  rotation?: number;
  /** Uniform scale (default 1). */
  scale?: number;
}

/**
 * Laid-out text bounds returned by `drawText` / `Font.measure`.
 *
 * @group Results
 */
interface TextBounds {
  /** Laid-out width in pixels. */
  readonly width: number;
  /** Laid-out height in pixels. */
  readonly height: number;
  /** Number of laid-out lines. */
  readonly lines: number;
}

// ---------------------------------------------------------------------------
// 2D drawing
// ---------------------------------------------------------------------------

/**
 * Options for `drawQuad`.
 *
 * @example
 * ```js
 * // a 48x48 tinted sprite (see the "Bouncing Sprites" sample)
 * efx.graphics.drawQuad(d.x, d.y, tex, { size: [48, 48], color: d.c });
 * // a cropped atlas region with an explicit pivot
 * efx.graphics.drawQuad(160, 16, tex, {
 *   size: [128, 128],
 *   sourceRect: { x: 128, y: 128, w: 256, h: 256 },
 * });
 * ```
 * @hidden
 * @inline
 */
interface DrawQuadOptions {
  /** Tint `[r, g, b, a]` (default opaque white). */
  color?: Color;
  /** Rotation in degrees clockwise (default 0). */
  rotation?: number;
  /** Uniform scale factor applied after the size is determined (default 1, must be > 0). */
  scale?: number;
  /** Quad size `[width, height]` in frame pixels; defaults to the source rect or texture size. */
  size?: Vec2;
  /** Pivot `[px, py]` in quad-local pixels for rotation/scale (default the size's center). */
  origin?: Vec2;
  /** Texture-pixel region to sample; defaults to the full texture. */
  sourceRect?: SourceRect;
  /** Blend mode for this quad; overrides the frame's blend state for this draw only. */
  blend?: EfxBlendMode;
  /**
   * Palette row `0..255` selecting the fixed palette table entry used when
   * `texture` is an indexed texture (default `0`). Ignored for RGBA8
   * textures and render targets; the looked-up color is multiplied by `color`.
   */
  palette?: number;
}

/**
 * Options for the shape verbs `drawRect`, `drawCircle`, and `drawPolygon`.
 *
 * The shape is placed in 2D frame pixels, like `drawQuad`. Rotation and scale
 * pivot on the shape's natural anchor unless `origin` overrides it: the
 * rectangle's top-left, or the polygon's bounding-box center. Polygons are
 * simple (non-self-intersecting) and may be concave.
 *
 * With `mode: 'line'` the shape strokes its closed boundary centered on the
 * path, so the band extends `lineWidth / 2` to either side. Miter joins are
 * the default; a corner sharper than `miterLimit` allows falls back to a
 * bevel. The shape's rotation, scale, and origin transform the whole stroke,
 * including its width.
 *
 * @example
 * ```js
 * efx.graphics.drawRect(24, 24, 240, 14, { color: [0.9, 0.3, 0.2, 1] });
 * efx.graphics.drawRect(24, 24, 240, 14, {
 *   mode: 'line', lineWidth: 4, join: 'bevel',
 * });
 * efx.graphics.drawPolygon([[320, 80], [380, 150], [300, 150]], {
 *   color: [1, 0.8, 0.2, 1],
 * });
 * ```
 * @group Configuration
 */
interface DrawShapeOptions {
  /** `'fill'` (default) or `'line'`; line mode strokes the closed boundary. */
  mode?: 'fill' | 'line';
  /** Fill color, or stroke color in line mode (default opaque white). */
  color?: Color;
  /** Rotation in degrees clockwise (default 0). */
  rotation?: number;
  /** Uniform scale factor (default 1, must be > 0). */
  scale?: number;
  /** Pivot in shape-local pixels; defaults to the shape's natural anchor. */
  origin?: Vec2;
  /** Stroke width in local frame pixels before the shape transform (default 1; ≤ 0 records nothing). */
  lineWidth?: number;
  /** Line-mode join style (default `'miter'`); miter falls back to bevel past `miterLimit`. */
  join?: 'miter' | 'bevel';
  /** Miter-length / line-width limit in line mode (default 4, must be ≥ 1). */
  miterLimit?: number;
  /** Blend mode for this shape; overrides the frame's blend state for this draw only. */
  blend?: EfxBlendMode;
}

/**
 * Options for `drawLine`.
 *
 * `drawLine` records one open polyline in frame pixels: interior vertices use
 * the selected join, and only the two ends receive caps. It never closes the
 * path; use `drawPolygon` with `mode: 'line'` for a closed outline. Strokes
 * are centered on the path, and there is no shape transform: the points and
 * width are already in frame space.
 *
 * @example
 * ```js
 * efx.graphics.drawLine([[32, 120], [180, 120], [180, 220]], {
 *   color: [0.2, 0.9, 0.6, 1], lineWidth: 6, cap: 'square',
 * });
 * ```
 * @group Configuration
 */
interface DrawLineOptions {
  /** Stroke color `[r, g, b, a]` (default opaque white). */
  color?: Color;
  /** Stroke width in frame pixels (default 1; ≤ 0 records nothing). */
  lineWidth?: number;
  /** Join style at interior vertices (default `'miter'`). */
  join?: 'miter' | 'bevel';
  /** Miter-length / line-width limit (default 4, must be ≥ 1). */
  miterLimit?: number;
  /** End cap style (default `'butt'`); square extends half the width past each end. */
  cap?: 'butt' | 'square';
  /** Blend mode for this line; overrides the frame's blend state for this draw only. */
  blend?: EfxBlendMode;
}

/**
 * Options for `drawCircle`.
 *
 * @example
 * ```js
 * efx.graphics.drawCircle(320, 240, 48, { color: [0.2, 0.8, 1, 1] });
 * efx.graphics.drawCircle(320, 240, 48, { segments: 64, color: [1, 1, 1, 0.5] });
 * ```
 * @group Configuration
 */
interface DrawCircleOptions extends DrawShapeOptions {
  /** Rim subdivision count (integer 3..4096, default 32). */
  segments?: number;
}

/**
 * Options for `setCamera2D`.
 *
 * @example
 * ```js
 * efx.graphics.setCamera2D({ frame: [640, 480] });          // virtual 640x480 frame
 * efx.graphics.setCamera2D({ frame: [640, 480], zoom: 2 }); // 2x zoom about the center
 * ```
 * @hidden
 * @inline
 */
interface Camera2DOptions {
  /** Virtual resolution `[width, height]`; defaults to the current window size. */
  frame?: Vec2;
  /** World x shown at the frame center (default: frame center). */
  x?: number;
  /** World y shown at the frame center (default: frame center). */
  y?: number;
  /** Zoom factor around the frame center (default 1, must be > 0). */
  zoom?: number;
  /** Rotation in degrees around the frame center (default 0). */
  rotation?: number;
}

/**
 * Options for `createImageData`.
 *
 * @example
 * ```js
 * // a procedural radial glow (see the "Particle Showcase" sample)
 * const size = 32;
 * const px = new Uint8Array(size * size * 4);
 * for (let y = 0; y < size; y++) {
 *   for (let x = 0; x < size; x++) {
 *     const i = (y * size + x) * 4;
 *     px[i] = px[i + 1] = px[i + 2] = 255;
 *     px[i + 3] = 255; // ...compute coverage from the distance to center
 *   }
 * }
 * const glow = efx.graphics.createImageData(size, size, px);
 * ```
 * @hidden
 * @inline
 */
interface CreateImageDataOptions {
  /**
   * Pixel format (default `'rgba8'`). `'rgba8'` takes `width * height * 4`
   * bytes in RGBA order; `'indexed8'` takes `width * height` palette-index
   * bytes (each a color index `0..255`), for use with an indexed texture.
   */
  format?: 'rgba8' | 'indexed8';
}

/**
 * Sampler options for `createTexture`.
 *
 * @example
 * ```js
 * // tiled, minified ground texture: repeat wrap plus a mip chain
 * const tex = efx.graphics.createTexture(efx.graphics.loadImage('paving_color.jpg'),
 *                               { mipmaps: true });
 * ```
 * @hidden
 * @inline
 */
interface TextureOptions {
  /** Texture wrap mode (default `'repeat'`). */
  wrap?: 'repeat' | 'clamp' | 'mirror';
  /**
   * Texture filter (default `'linear'`; indexed textures default to and
   * require `'nearest'`); also drives the mipmap filter.
   */
  filter?: 'linear' | 'nearest';
  /**
   * Build and use a full mip chain (default `false`). Indexed textures do
   * not support mipmaps (`mipmaps: true` throws `TypeError`).
   */
  mipmaps?: boolean;
  /**
   * Create the texture for streaming pixel updates via
   * `EfxTexture.update` (default `false`). Dynamic textures are
   * single-level: combining `dynamic: true` with `mipmaps: true` throws
   * `TypeError`. Updates must match the texture's pixel format.
   */
  dynamic?: boolean;
}

/**
 * Options for the region form of `EfxTexture.update`.
 *
 * @example
 * ```js
 * tex.update(atlas, 10, 20, { sourceRect: { x: 32, y: 0, w: 16, h: 16 } });
 * ```
 * @hidden
 * @inline
 */
interface TextureUpdateOptions {
  /**
   * Integer-pixel crop of the source ImageData to upload (default: the whole
   * ImageData). The crop's width/height are the destination region's size.
   */
  sourceRect?: SourceRect;
}

/**
 * A `{ x, y, w, h }` rectangle in texture pixels. Sampling regions accept
 * finite pixel values; upload regions (`TextureUpdateOptions.sourceRect`)
 * require integer pixel values.
 *
 * @group Values
 */
interface SourceRect {
  /** Left edge in texture pixels. */
  x: number;
  /** Top edge in texture pixels. */
  y: number;
  /** Width in texture pixels (must be > 0). */
  w: number;
  /** Height in texture pixels (must be > 0). */
  h: number;
}

/**
 * A `{ x, y, w, h }` rectangle in 2D frame pixels for `setClipRect`.
 *
 * The rectangle is axis-aligned in the 2D frame (screen) space, so the 2D
 * camera's pan, zoom, and rotation move the drawn content under a fixed clip
 * window. `x`/`y` may be negative or place the rect outside the frame; `w`
 * and `h` must be finite and non-negative, and `0` is a valid empty clip.
 *
 * @group Values
 */
interface ClipRect {
  /** Left edge in frame pixels. */
  x: number;
  /** Top edge in frame pixels. */
  y: number;
  /** Width in frame pixels (finite; `0` is an empty clip). */
  w: number;
  /** Height in frame pixels (finite; `0` is an empty clip). */
  h: number;
}

/**
 * A `{ x, y, w, h }` rectangle in 2D frame pixels for `setViewport3D`.
 *
 * The rectangle is the 3D stage window: it maps to the active surface and its
 * mapped surface aspect drives the 3D projection. `x`/`y` may be negative or
 * place the rect outside the frame; `w` and `h` must be finite and
 * non-negative, and `0` is a valid empty viewport.
 *
 * @group Values
 */
interface ViewportRect {
  /** Left edge in frame pixels. */
  x: number;
  /** Top edge in frame pixels. */
  y: number;
  /** Width in frame pixels (finite; `0` is an empty viewport). */
  w: number;
  /** Height in frame pixels (finite; `0` is an empty viewport). */
  h: number;
}

// ---------------------------------------------------------------------------
// 3D core
// ---------------------------------------------------------------------------

/**
 * Options for `setCamera3D`.
 *
 * @example
 * ```js
 * efx.graphics.setCamera3D([0, 1.6, 4.2], [0, 0, 0], 60);
 * ```
 * @hidden
 * @inline
 */
interface Camera3DOptions {
  /** Near plane distance (default 0.1). */
  near?: number;
  /** Far plane distance (default 100). */
  far?: number;
}

/**
 * Flat floating-point attribute arrays: a plain array or a typed array.
 *
 * @group Values
 */
type FlatNumbers = number[] | Float32Array;

/**
 * Flat index arrays: a plain array or a typed array of unsigned integers.
 *
 * @group Values
 */
type FlatIndices = number[] | Uint32Array;

/**
 * One mesh surface's attribute arrays (a Godot surface / glTF primitive).
 *
 * @group Values
 */
interface MeshSurfaceData {
  /** Required flat xyz positions (3 numbers per vertex). */
  positions: FlatNumbers;
  /** Optional flat normals (3 numbers per vertex); defaults to `(0,0,1)`. */
  normals?: FlatNumbers;
  /** Optional flat texture coordinates (2 numbers per vertex). */
  uvs?: FlatNumbers;
  /** Optional second flat texture coordinates (glTF `TEXCOORD_1`); defaults to `uvs`. */
  uvs1?: FlatNumbers;
  /** Optional flat vertex colors (4 numbers per vertex). */
  colors?: FlatNumbers;
  /** Four joint indices per vertex (glTF `JOINTS_0`); requires `weights`. */
  joints?: FlatIndices;
  /** Four joint weights per vertex (glTF `WEIGHTS_0`); requires `joints`. */
  weights?: FlatNumbers;
  /** Triangle-list indices; omitted means non-indexed (vertex count divisible by 3). */
  indices?: FlatIndices;
}

/**
 * A diffuse/emissive Phong channel.
 *
 * @group Values
 */
interface PhongChannel {
  /** Channel color `[r, g, b, a]` (alpha ignored by shading). */
  color: Color;
  /** Optional modulating texture (or render target); `null`/omitted means none. */
  map?: EfxSample | null;
}

/**
 * The ambient material channel. Its colour is optional: when omitted, the
 * surface inherits the scene ambient (`efx.graphics.setAmbientLight`), and a
 * supplied map still modulates that inherited colour. A supplied colour
 * replaces the scene ambient for that surface, including black as an explicit
 * opt-out.
 *
 * At least one of `color` or `map` is required. The map options are valid
 * only when `map` is present: `mapChannel: 'r'` samples only the red channel
 * as a scalar (for baked AO or packed occlusion/roughness/metallic textures),
 * `strength` mixes the sample toward fully unmodulated, and `uvSet` selects
 * the surface's first or second UV set.
 *
 * @group Values
 */
interface AmbientMapOptions {
  /** Map channels: `'rgb'` (default) or `'r'` for a scalar red sample. */
  mapChannel?: "rgb" | "r";
  /** Map strength `0..1` (default `1`), applied as `mix(1, sample, strength)`. */
  strength?: number;
  /** UV set: `0` (default, `uvs`) or `1` (`uvs1`). */
  uvSet?: 0 | 1;
}

/**
 * An ambient channel: a base color and/or a sampled map plus channel,
 * strength, and UV controls. At least one of `color` or `map` is required.
 *
 * @group Values
 */
type AmbientChannel =
  | ({ color: Color; map?: EfxSample | null } & AmbientMapOptions)
  | ({ color?: Color; map: EfxSample } & AmbientMapOptions);

/**
 * The specular Phong channel (adds a shininess exponent).
 *
 * @group Values
 */
interface SpecularChannel {
  /** Specular color `[r, g, b, a]` (alpha ignored by shading). */
  color: Color;
  /** Specular exponent (default 32). */
  shininess?: number;
  /** Optional modulating texture (or render target); `null`/omitted means none. */
  map?: EfxSample | null;
}

/**
 * A two-tone diffuse ramp for a lit material. When `Material.toon` is present,
 * each light's geometric `max(N·L, 0)` factor is replaced by a smoothstep
 * between `threshold - softness` and `threshold + softness` (clamped to
 * `0..1`), or a hard step when `softness` is `0`. The lit tone remains the
 * `diffuse` channel and the shadow tone remains the effective ambient;
 * `specular` stays smooth Blinn-Phong.
 *
 * @group Values
 */
interface ToonShading {
  /** N·L midpoint of the shadow-to-lit transition, in `0..1` (default `0.5`). */
  threshold?: number;
  /**
   * Half-width of the transition, in `0..1` (default `0.05`). `0` selects a
   * hard two-tone edge at `threshold`.
   */
  softness?: number;
}

/**
 * A per-surface Phong material with an optional two-tone diffuse ramp. It is
 * JS-managed (no native handle, no `destroy()`) and the engine snapshots it at
 * binding time, so later mutation of the script object does not change the
 * bound material.
 *
 * @example
 * ```js
 * cube.setSurfaceMaterial(0, {
 *   ambient:  { color: [0.12, 0.12, 0.16, 1] },
 *   diffuse:  { color: [1, 1, 1, 1] },
 *   specular: { color: [1, 1, 1, 1], shininess: 32 },
 *   emissive: { color: [0, 0, 0, 1] },
 * });
 * ```
 * @group Values
 */
interface Material {
  /**
   * Ambient channel. Omit it (or omit `color`) to inherit the scene ambient;
   * a supplied colour overrides the scene ambient for this surface. A map
   * modulates the effective colour; bind a baked AO texture as
   * `{ map, mapChannel: 'r', strength, uvSet }` to scale only the ambient
   * term.
   */
  ambient?: AmbientChannel;
  /** Diffuse channel (default white). */
  diffuse?: PhongChannel;
  /** Specular channel (default black, shininess 32). */
  specular?: SpecularChannel;
  /** Emissive channel (default black). */
  emissive?: PhongChannel;
  /** Material-level binary cutout; fragments sampling alpha < 0.5 are discarded. */
  alphaMask?: EfxSample | null;
  /** Blend mode for surfaces bound to this material; `null`/absent uses the frame's blend state. */
  blend?: EfxBlendMode | null;
  /**
   * Bypass the lighting equation (default `false`). When `true`, the shaded
   * color is the `diffuse` channel color × its `diffuse` map × the albedo, with
   * no light contribution; `ambient`, `specular`, `emissive`, the scene ambient,
   * and all lights are ignored. `alphaMask`, `alphaMode`, and `blend` still
   * apply. Use for skies, UI, and other surfaces that should show their texture
   * exactly as authored.
   */
  unlit?: boolean;
  /**
   * Optional PS2-style two-tone diffuse ramp (default off). When present, each
   * light's diffuse `N·L` factor is shaped by a smoothstep around the band;
   * `null`/absent leaves the surface pure Phong. The lit tone is the `diffuse`
   * channel and the shadow tone is the effective ambient (material or scene
   * ambient). `specular` remains smooth Blinn-Phong — set it to black for a
   * pure two-tone surface. Ignored when `unlit` is `true`.
   */
  toon?: ToonShading | null;
  /**
   * Transparency mode selecting the render path (default `'opaque'`).
   *
   * - `'opaque'`: the full rendering path — depth-tested, depth-writing,
   *   drawn in record order. Fully opaque: fragment alpha is forced to `1`
   *   regardless of vertex, tint, or channel alpha.
   * - `'mask'`: the alpha-scissor path — same full path with depth writing;
   *   fragments sampling `alphaMask` alpha below `0.5` are discarded.
   * - `'blend'`: the transparent pass — drawn after every opaque/mask
   *   surface of the pass, sorted back-to-front by draw origin, depth-tested
   *   but never depth-writing. Fragment alpha is the product of the
   *   `diffuse` channel alpha × vertex-color alpha × tint alpha; a bound
   *   `alphaMask` does not discard in this mode.
   */
  alphaMode?: "opaque" | "mask" | "blend" | null;
}

/**
 * Options for `drawMesh`.
 *
 * @example
 * ```js
 * efx.graphics.drawMesh(cube, {
 *   transform: efx.math.mat4.rotate(efx.math.mat4.identity(), yaw, [0, 1, 0]),
 *   color: [0.95, 0.5, 0.2, 1],
 * });
 * ```
 * @hidden
 * @inline
 */
interface DrawMeshOptions {
  /** Column-major transform (default identity). */
  transform?: Mat4;
  /** Tint multiplying vertex colors (default opaque white). */
  color?: Color;
  /** `true` draws the current CPU-posed vertices; absent/false the bind pose. */
  skinned?: boolean;
  /**
   * Depth writing (default `true`). When `false`, the mesh is depth-tested but
   * does not write depth, so later geometry is never occluded by it — used to
   * draw a camera-locked sky before the scene.
   */
  depthWrite?: boolean;
  /**
   * Frustum culling (default `true`). When `true`, the draw is skipped
   * entirely when the mesh's bounds, transformed by `transform`, lie fully
   * outside the current 3D camera's view (posed/skinned draws are never
   * culled — bind-pose bounds do not describe posed geometry). `false`
   * disables the test for this draw. This is *frustum* culling only —
   * unrelated to face culling.
   */
  cull?: boolean;
}

/**
 * Options for `makeCube`.
 *
 * @example
 * ```js
 * const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1.4 }));
 * ```
 * @hidden
 * @inline
 */
interface MakeCubeOptions {
  /** Edge length (default 1, must be > 0). */
  size?: number;
  /** Point normals inward and reverse winding so the inside renders (default `false`). */
  inverted?: boolean;
  /** Material bound to the primitive's single surface; `null` = engine default. */
  material?: Material | null;
}

/**
 * Options for `makePlane`.
 *
 * @example
 * ```js
 * const ground = efx.graphics.createMesh(efx.graphics.makePlane({ size: 10, segments: 4 }));
 * ```
 * @hidden
 * @inline
 */
interface MakePlaneOptions {
  /** Edge length (default 1, must be > 0). */
  size?: number;
  /** Grid subdivisions per side (positive integer, default 1). */
  segments?: number;
  /**
   * UV span: a positive number tiles both axes (default 1), or `[u, v]`
   * tiles each axis independently.
   */
  uvs?: number | [number, number];
  /** Material bound to the primitive's single surface; `null` = engine default. */
  material?: Material | null;
}

/**
 * Options for `makeSphere`.
 *
 * @example
 * ```js
 * const ball = efx.graphics.createMesh(efx.graphics.makeSphere({ radius: 1.6, segments: 32 }));
 * ```
 * @hidden
 * @inline
 */
interface MakeSphereOptions {
  /** Sphere radius (default 1, must be > 0). */
  radius?: number;
  /** Longitude/latitude subdivisions (positive integer, default 16). */
  segments?: number;
  /** Point normals inward and reverse winding so the inside renders (default `false`); use for a sky dome. */
  inverted?: boolean;
  /** Material bound to the primitive's single surface; `null` = engine default. */
  material?: Material | null;
}

/**
 * Options for `makeCapsule`.
 *
 * @example
 * ```js
 * // a capsule matching a physics character (radius 0.4, height 1.8)
 * const body = efx.graphics.createMesh(efx.graphics.makeCapsule({ radius: 0.4, height: 1.8 }));
 * ```
 * @hidden
 * @inline
 */
interface MakeCapsuleOptions {
  /** Capsule radius (default 1, must be > 0). */
  radius?: number;
  /** Total tip-to-tip length including caps; must be >= 2 * radius (default 2). */
  height?: number;
  /** Longitude/latitude subdivisions (positive integer, default 16). */
  segments?: number;
  /** Material bound to the primitive's single surface; `null` = engine default. */
  material?: Material | null;
}

/**
 * Options for `makeHeightfield`.
 *
 * @example
 * ```js
 * // terrain from a heightmap: sample every 2nd pixel, 40 units wide
 * const terrain = efx.graphics.createMesh(
 *   efx.graphics.makeHeightfield(efx.graphics.loadImage('heights.png'),
 *                                { step: 2, size: 40, height: 6 }));
 * ```
 * @hidden
 * @inline
 */
interface MakeHeightfieldOptions {
  /**
   * Source sub-rect `[x, y, w, h]` in pixels (non-negative integers,
   * `w`/`h` positive; default: the whole image). Clamped to the image
   * bounds; a region that is degenerate after clamping throws
   * `RangeError`.
   */
  region?: [number, number, number, number];
  /**
   * Decimation stride: sample every `step`-th pixel in x and y
   * (positive integer, default 1). The grid is
   * `floor((regionW - 1) / step) + 1` columns (rows analogously); fewer
   * than 2 columns or rows throws `RangeError`.
   */
  step?: number;
  /**
   * World-space height scale (default 1): vertex y is the pixel's Rec. 709
   * luminance times this. Luminance 0 maps to y = 0, luminance 1 to
   * y = `height`. Must be finite; may be negative to invert.
   */
  height?: number;
  /**
   * World-space x extent (default: the region's pixel width, i.e. one
   * world unit per pixel). The z extent follows the region's aspect ratio
   * so texels stay square. Must be > 0.
   */
  size?: number;
  /** Material bound to the primitive's single surface; `null` = engine default. */
  material?: Material | null;
}

// ---------------------------------------------------------------------------
// Lights
// ---------------------------------------------------------------------------

/**
 * Options for `setLight` (a point light).
 *
 * @example
 * ```js
 * efx.graphics.setLight(0, { pos: [3, 4, 2], color: [1, 0.95, 0.9, 1], range: 20 });
 * ```
 * @hidden
 * @inline
 */
interface PointLightOptions {
  /** Light position in world units. */
  pos: Vec3;
  /** Light color `[r, g, b, a]` (alpha ignored). */
  color: Color;
  /** Attenuation radius (finite, >= 0; default 0 = no falloff). */
  range?: number;
}

/**
 * Options for `setDirectionalLight`.
 *
 * @example
 * ```js
 * efx.graphics.setDirectionalLight({ dir: [-0.5, -1, -0.3], color: [0.2, 0.25, 0.35, 1] });
 * ```
 * @hidden
 * @inline
 */
interface DirectionalLightOptions {
  /** Direction the light travels (the direction to the light is `-dir`). */
  dir: Vec3;
  /** Light color `[r, g, b, a]` (alpha ignored). */
  color: Color;
}

/**
 * Options for `setFog`. `mode` selects which distance options apply:
 * `'linear'` (default) requires `near`/`far`; `'exp'`/`'exp2'` require
 * `density`.
 *
 * @example
 * ```js
 * efx.graphics.setFog({ color: [0.55, 0.65, 0.75, 1], near: 8, far: 60 });
 * efx.graphics.setFog({ mode: 'exp2', color: [0.1, 0.12, 0.15, 1], density: 0.035 });
 * efx.graphics.setFog(null); // disable
 * ```
 * @hidden
 * @inline
 */
interface FogOptions {
  /** Fog color `[r, g, b, a]` (alpha ignored). */
  color: Color;
  /** Fog model (default `'linear'`). */
  mode?: 'linear' | 'exp' | 'exp2';
  /** Linear mode: fog starts at this distance (`0 <= near < far`). */
  near?: number;
  /** Linear mode: full fog at this distance. */
  far?: number;
  /** Exp modes: fog density (`> 0`). */
  density?: number;
}

// ---------------------------------------------------------------------------
// Post effects & render scale
// ---------------------------------------------------------------------------

/**
 * A color-filter post effect (identity with all defaults).
 *
 * @group Configuration
 */
interface ColorFilterPostEffect {
  /** Discriminator selecting the color-filter effect. */
  effect: 'colorFilter';
  /** Input/output blend in `0..1` (default 1). */
  mix?: number;
  /** Multiplies color (finite, >= 0; default 1). */
  brightness?: number;
  /** Contrast pivoting at 0.5 grey (finite, >= 0; default 1). */
  contrast?: number;
  /** Saturation; 0 is fully grey, 1 is unchanged (finite, >= 0; default 1). */
  saturation?: number;
  /** RGB multiplier (alpha ignored); four finite components in `0..1`. */
  tint?: Color;
}

/**
 * A separable gaussian blur post effect.
 *
 * @group Configuration
 */
interface BlurPostEffect {
  /** Discriminator selecting the blur effect. */
  effect: 'blur';
  /** Input/output blend in `0..1` (default 1). */
  mix?: number;
  /** Blur radius in scene pixels (finite, > 0 and <= 64; default 1). */
  radius?: number;
}

/**
 * A bloom post effect.
 *
 * @group Configuration
 */
interface BloomPostEffect {
  /** Discriminator selecting the bloom effect. */
  effect: 'bloom';
  /** Input/output blend in `0..1` (default 1). */
  mix?: number;
  /** Luminance below which texels contribute nothing (finite, `0..1`; default 0.8). */
  threshold?: number;
  /** Additive contribution of the bloom (finite, `0..1`; default 0.5). */
  strength?: number;
}

/**
 * One entry of the declarative post-effect chain (`setPostEffects`).
 *
 * @group Configuration
 */
type EfxPostEffect = ColorFilterPostEffect | BlurPostEffect | BloomPostEffect;

/**
 * Options for `setRenderScale`.
 *
 * @example
 * ```js
 * efx.graphics.setRenderScale(0.5, { filter: 'nearest' }); // crisp half-res pixels
 * efx.graphics.setRenderScale(2, { filter: 'linear' });    // 2x supersampling
 * efx.graphics.setRenderScale(1);                          // back to native
 * ```
 * @hidden
 * @inline
 */
interface RenderScaleOptions {
  /** Final blit filter (default `'linear'`). */
  filter?: 'nearest' | 'linear';
}

// ---------------------------------------------------------------------------
// Resource loading
// ---------------------------------------------------------------------------

/**
 * Options for `loadMeshData`.
 *
 * @example
 * ```js
 * const first = efx.graphics.loadMeshData('scene.gltf');
 * const named = efx.graphics.loadMeshData('scene.gltf', { mesh: 'Teapot' });
 * const byIndex = efx.graphics.loadMeshData('scene.gltf', { mesh: 2 });
 * ```
 * @hidden
 * @inline
 */
interface LoadMeshDataOptions {
  /** Mesh selector: a non-negative index or a mesh name; defaults to the first mesh. */
  mesh?: number | string;
}

/**
 * Options for `createMeshData`.
 *
 * @example
 * ```js
 * const md = efx.graphics.createMeshData(surfaces, null, {
 *   bounds: { min: [-1, -1, -1], max: [1, 1, 1] }, // covers the posed range
 * });
 * ```
 * @hidden
 * @inline
 */
interface CreateMeshDataOptions {
  /**
   * Box replacing the engine-computed bounds (the axis-aligned hull of all
   * surface positions). Stored verbatim — an inverted box fails open at
   * cull time. Use it when post-processing MeshData moves geometry outside
   * the original positions, or to cover a skinned mesh's whole animation.
   */
  bounds?: { min: Vec3; max: Vec3 };
}

// ---------------------------------------------------------------------------
// Skinning & animation
// ---------------------------------------------------------------------------

/**
 * One pose sample: a clip sampled at `time` (seconds) with an optional blend
 * `weight` (normalized engine-side across an array; a single sample ignores
 * it). `clip` is a Godot-style clip identifier: a bare name (or index) uses
 * the default library; `'library/Clip'` addresses a named slot set with
 * `Mesh.setAnimationLibrary`.
 *
 * @example
 * ```js
 * // cross-fade walk -> run over two seconds
 * hero.pose([
 *   { clip: 'Walk', time: t, weight: 1 - k },
 *   { clip: 'Run',  time: t, weight: k },
 * ]);
 * // a named library slot
 * hero.pose({ clip: 'loco/Run', time: t });
 * ```
 * @group Values
 */
interface PoseSample {
  /**
   * Clip identifier: `'Run'` or a default-library index for the default
   * library; `'loco/Run'` for a named library slot. The default library is
   * checked for an exact whole-string match before the first `/` split.
   */
  clip: string | number;
  /** Sample time in seconds; wraps modulo the clip length. */
  time: number;
  /** Blend weight (>= 0); normalized across an array, ignored for a single sample. */
  weight?: number;
}

// ---------------------------------------------------------------------------
// Billboards, 2D sprites & CPU particles
// ---------------------------------------------------------------------------

/**
 * Quad render mode for world-space billboards and particles.
 *
 * @group Enums
 */
type EfxFacing = 'view' | 'y' | 'plane';

/**
 * Blend mode for 2D quads, sprites, and particle batches.
 *
 * @group Enums
 */
type EfxBlendMode = 'alpha' | 'additive' | 'subtractive';

/**
 * Options for `drawBillboard`.
 *
 * @example
 * ```js
 * efx.graphics.drawBillboard(spark, [0, 0.4, 0], {
 *   size: 0.9,
 *   color: [1, 0.7, 0.3, 0.9],
 * });
 * ```
 * @hidden
 * @inline
 */
interface DrawBillboardOptions {
  /** World-unit size: a single number or `[w, h]` (default 1). */
  size?: number | Vec2;
  /** Tint `[r, g, b, a]` (default opaque white). */
  color?: Color;
  /** Texture-pixel atlas region; defaults to the full texture. */
  sourceRect?: SourceRect;
  /** In-plane rotation in degrees (default 0). */
  rotation?: number;
  /** `'view'` (default, full camera-facing), `'y'` (world-up), or `'plane'` (fixed oriented plane). */
  facing?: EfxFacing;
  /** Plane orientation normal for `facing: 'plane'` (default `[0, 1, 0]`). */
  normal?: Vec3;
  /** Depth-test against opaque geometry (default `true`); never writes depth. */
  depthTest?: boolean;
  /** Blend mode for this billboard; overrides the frame's blend state for this draw only. */
  blend?: EfxBlendMode;
  /**
   * Palette row `0..255` selecting the fixed palette table entry when the
   * texture is an indexed texture (default `0`); ignored for RGBA8 textures.
   */
  palette?: number;
}

/**
 * One entry of a `drawSprites` batch; each is equivalent to a `drawQuad` call.
 *
 * @example
 * ```js
 * efx.graphics.drawSprites(spark, [
 *   { x: 20,  y: 20, size: [48, 48], color: [1, 0.4, 0.2, 0.9] },
 *   { x: 74,  y: 20, size: [48, 48], color: [1, 0.7, 0.3, 0.9] },
 * ]);
 * ```
 * @hidden
 * @inline
 */
interface SpriteOptions {
  /** Quad top-left x in frame pixels. */
  x: number;
  /** Quad top-left y in frame pixels. */
  y: number;
  /** Quad size `[width, height]` in frame pixels; defaults to the source rect or texture size. */
  size?: Vec2;
  /** Tint `[r, g, b, a]` (default opaque white). */
  color?: Color;
  /** Rotation in degrees clockwise (default 0). */
  rotation?: number;
  /** Uniform scale factor (default 1, must be > 0). */
  scale?: number;
  /** Texture-pixel region to sample; defaults to the full texture. */
  sourceRect?: SourceRect;
  /** Pivot `[px, py]` in quad-local pixels for rotation/scale (default the size's center). */
  origin?: Vec2;
}

/**
 * Options for `drawSprites`.
 *
 * @example
 * ```js
 * efx.graphics.drawSprites(spark, sprites, { blend: 'additive' });
 * ```
 * @hidden
 * @inline
 */
interface DrawSpritesOptions {
  /** Blend mode applied to every sprite in the batch; overrides the frame's blend state. */
  blend?: EfxBlendMode;
  /**
   * Palette row `0..255` applied to every sprite in the batch (default `0`);
   * used by indexed textures and ignored for RGBA8 textures.
   */
  palette?: number;
}

/**
 * Emission volume for a particle system.
 *
 * @group Configuration
 */
interface EmissionShapeOptions {
  /** Shape kind. */
  shape: 'point' | 'box' | 'sphere' | 'sphereSurface' | 'disc';
  /** Shape extent `[x, y, z]` (default `[0, 0, 0]`). */
  size?: Vec3;
}

/**
 * Options for `createParticleSystem` (`texture`, `max`, and `lifetime` are
 * positional).
 *
 * @example
 * ```js
 * // an additive fire (see the "Particle Showcase" sample)
 * const fire = efx.graphics.createParticleSystem(spark, 600, [0.4, 0.9], {
 *   emissionRate: 140,
 *   position: [0, 0.1, 0],
 *   direction: [0, 1, 0],
 *   spread: 22,
 *   speed: [0.8, 1.8],
 *   gravity: [0, 0.6, 0],
 *   sizes: [0.55, 0.05],
 *   colors: [[1, 0.9, 0.45, 0.95], [1, 0.25, 0.05, 0]],
 *   blend: 'additive',
 *   facing: 'view',
 * });
 * ```
 * @group Configuration
 */
interface ParticleSystemCreateOptions {
  /** Simulation space: `'world'` (default, 3D) or `'screen'` (2D). */
  space?: 'world' | 'screen';
  /** Quad render mode in world space (default `'view'`; screen space must be `'view'`). */
  facing?: EfxFacing;
  /** Plane orientation normal for `facing: 'plane'` (default `[0, 1, 0]`). */
  normal?: Vec3;
  /** Blend mode; omitted or `null` inherits the frame's blend state at draw time. */
  blend?: EfxBlendMode | null;
  /**
   * Palette row `0..255` used for every particle quad when drawing an
   * indexed texture (default `0`); ignored for RGBA8 textures.
   */
  palette?: number;
  /** Particles emitted per second (default 0). */
  emissionRate?: number;
  /** Emitter lifetime in seconds; `-1` is infinite. */
  emitterLifetime?: number;
  /** Spawn position (2- or 3-component vector). */
  position?: Vec2 | Vec3;
  /** Emission direction (2- or 3-component vector). */
  direction?: Vec2 | Vec3;
  /** Emission cone half-angle in degrees. */
  spread?: number;
  /** Initial speed: a number or `[min, max]`. */
  speed?: number | [number, number];
  /** Constant acceleration (2- or 3-component vector). */
  gravity?: Vec2 | Vec3;
  /** Additional constant acceleration (2- or 3-component vector). */
  linearAcceleration?: Vec2 | Vec3;
  /** Radial acceleration: a number or `[min, max]`. */
  radialAcceleration?: number | [number, number];
  /** Tangential acceleration: a number or `[min, max]`. */
  tangentialAcceleration?: number | [number, number];
  /** Linear damping: a number or `[min, max]`. */
  linearDamping?: number | [number, number];
  /** Size over the lifetime: one number or up to 8 interpolated keyframes. */
  sizes?: number | number[];
  /** Per-particle size variation (`0..1`). */
  sizeVariation?: number;
  /** Color over the lifetime: one color or up to 8 interpolated keyframes. */
  colors?: Color | Color[];
  /** Rotation in degrees: a number or `[min, max]`. */
  rotation?: number | [number, number];
  /** Angular velocity in degrees/second: a number or `[min, max]`. */
  spin?: number | [number, number];
  /** Per-particle spin variation. */
  spinVariation?: number;
  /** When true, particle angle follows its velocity. */
  relativeRotation?: boolean;
  /** Emission volume; defaults to a point. */
  emissionShape?: EmissionShapeOptions;
  /** Atlas frames cycled over the lifetime. */
  quads?: SourceRect[];
  /** Draw order within the batch (default `'top'`). */
  insertMode?: 'top' | 'bottom' | 'random';
  /** Simulated-time factor (default 1). */
  speedScale?: number;
}

/**
 * Full particle configuration; the creation inputs (`texture`, `max`, `lifetime`) are positional on `createParticleSystem`.
 *
 * @group Configuration
 */
interface ParticleSystemOptions extends ParticleSystemCreateOptions {
  /** Texture (or render target) for particle quads. */
  texture: EfxSample;
  /** Maximum live particles (integer, 1..65536). */
  max: number;
  /** Particle lifetime in seconds: a number or `[min, max]`. */
  lifetime: number | [number, number];
}

/**
 * Partial update bag for `ParticleSystem.set`.
 *
 * @group Configuration
 */
type ParticleSystemSetOptions = Partial<ParticleSystemOptions>;

/**
 * A native-backed CPU particle system.
 *
 * @group Graphics
 */
interface EfxParticleSystem {
  /**
   * Emit a burst of particles immediately.
   *
   * @param n - Number of particles to emit.
   */
  emit(n: number): void;
  /** Start continuous emission. */
  start(): void;
  /** Stop emitting (live particles keep simulating). */
  stop(): void;
  /** Pause simulation. */
  pause(): void;
  /** Reset the system to its initial state. */
  reset(): void;
  /**
   * Apply a partial options update atomically.
   *
   * @param opts - Any subset of the creation options to change.
   */
  set(opts: ParticleSystemSetOptions): void;
  /** Number of live particles. */
  readonly count: number;
  /** Read-write simulated-time factor. */
  speedScale: number;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

// ---------------------------------------------------------------------------
// Pure-JS math layer
// ---------------------------------------------------------------------------

/**
 * Pure-JS 4×4 matrix helpers (inputs are never mutated).
 *
 * @group Math
 */
interface EfxMat4 {
  /**
   * Build a model matrix in one call: translate, then yaw/pitch/roll (degrees
   * about +Y/+X/+Z), then scale — `T(pos) · Ry(yaw) · Rx(pitch) · Rz(roll) · S(scale)`.
   * Native-backed for hot per-draw use; returns the same plain flat array as
   * the other helpers.
   *
   * @param pos - Translation `[x, y, z]`.
   * @param yawDeg - Rotation about +Y in degrees (default 0).
   * @param pitchDeg - Rotation about +X in degrees (default 0).
   * @param rollDeg - Rotation about +Z in degrees (default 0).
   * @param scale - Uniform positive number or `[x, y, z]` positive extents (default 1).
   * @returns A new `Mat4`.
   */
  transform(pos: Vec3, yawDeg?: number, pitchDeg?: number, rollDeg?: number,
            scale?: number | Vec3): Mat4;
  /**
   * Build the identity matrix.
   *
   * @returns A new identity `Mat4`.
   */
  identity(): Mat4;
  /**
   * Build a perspective projection (column-major, GL convention).
   *
   * @param fovY - Vertical field of view in degrees.
   * @param aspect - Viewport aspect ratio (width / height).
   * @param near - Near plane distance.
   * @param far - Far plane distance.
   * @returns A new projection `Mat4`.
   */
  perspective(fovY: number, aspect: number, near: number, far: number): Mat4;
  /**
   * Build an orthographic projection.
   *
   * @param w - View width in world units.
   * @param h - View height in world units.
   * @param near - Near plane distance.
   * @param far - Far plane distance.
   * @returns A new orthographic `Mat4`.
   */
  ortho(w: number, h: number, near: number, far: number): Mat4;
  /**
   * Translate a matrix.
   *
   * @param m - Source matrix.
   * @param v - Translation `[x, y, z]`.
   * @returns A new translated `Mat4`.
   */
  translate(m: Mat4, v: Vec3): Mat4;
  /**
   * Rotate a matrix about an axis.
   *
   * @param m - Source matrix.
   * @param deg - Rotation angle in degrees.
   * @param axis - Rotation axis.
   * @returns A new rotated `Mat4`.
   */
  rotate(m: Mat4, deg: number, axis: Vec3): Mat4;
  /**
   * Scale a matrix.
   *
   * @param m - Source matrix.
   * @param v - Scale factors `[x, y, z]`.
   * @returns A new scaled `Mat4`.
   */
  scale(m: Mat4, v: Vec3): Mat4;
  /**
   * Multiply two matrices.
   *
   * @param a - Left-hand matrix.
   * @param b - Right-hand matrix.
   * @returns The product `a · b` (b applies to a vector first).
   */
  multiply(a: Mat4, b: Mat4): Mat4;
}

/**
 * Pure-JS 3-component vector helpers (inputs are never mutated).
 *
 * @group Math
 */
interface EfxVec3 {
  /**
   * Add two vectors.
   *
   * @param a - Left operand.
   * @param b - Right operand.
   * @returns `a + b`.
   */
  add(a: Vec3, b: Vec3): Vec3;
  /**
   * Subtract two vectors.
   *
   * @param a - Left operand.
   * @param b - Right operand.
   * @returns `a - b`.
   */
  sub(a: Vec3, b: Vec3): Vec3;
  /**
   * Scale a vector.
   *
   * @param v - Vector to scale.
   * @param s - Scalar factor.
   * @returns `v * s`.
   */
  scale(v: Vec3, s: number): Vec3;
  /**
   * Normalize a vector.
   *
   * @param v - Vector to normalize.
   * @returns The unit vector along `v`.
   */
  normalize(v: Vec3): Vec3;
  /**
   * Compute the cross product.
   *
   * @param a - Left operand.
   * @param b - Right operand.
   * @returns `a × b`.
   */
  cross(a: Vec3, b: Vec3): Vec3;
  /**
   * Compute the dot product.
   *
   * @param a - Left operand.
   * @param b - Right operand.
   * @returns `a · b`.
   */
  dot(a: Vec3, b: Vec3): number;
}

/**
 * Pure-JS quaternion helpers (inputs are never mutated).
 *
 * @group Math
 */
interface EfxQuat {
  /**
   * Build the identity quaternion.
   *
   * @returns A new identity `Quat`.
   */
  identity(): Quat;
  /**
   * Build a quaternion from an axis and an angle.
   *
   * @param deg - Rotation angle in degrees.
   * @param axis - Rotation axis.
   * @returns The corresponding `Quat`.
   */
  fromAxisAngle(deg: number, axis: Vec3): Quat;
  /**
   * Multiply two quaternions.
   *
   * @param a - Left operand.
   * @param b - Right operand.
   * @returns The product `a · b`.
   */
  multiply(a: Quat, b: Quat): Quat;
  /**
   * Convert a quaternion to a rotation matrix.
   *
   * @param q - Quaternion to convert.
   * @returns The equivalent rotation `Mat4`.
   */
  toMat4(q: Quat): Mat4;
}

/**
 * Pure-JS math helpers, reached as `efx.math`. Each helper is a pure
 * function that never mutates its arguments and returns plain JS data
 * (column-major `Mat4` arrays, `Vec3` arrays, `Quat` arrays).
 * @group Math
 */
interface EfxMath {
  /**
   * Clamp `v` into `[lo, hi]`.
   *
   * @param v - Value to clamp.
   * @param lo - Lower bound.
   * @param hi - Upper bound.
   * @returns The clamped value.
   */
  clamp(v: number, lo: number, hi: number): number;
  /**
   * Linearly interpolate from `a` to `b` by `t`.
   *
   * @param a - Value at `t = 0`.
   * @param b - Value at `t = 1`.
   * @param t - Interpolation factor.
   * @returns The interpolated value.
   */
  lerp(a: number, b: number, t: number): number;
  /** Pure-JS 4×4 matrix helpers. */
  mat4: EfxMat4;
  /** Pure-JS 3-component vector helpers. */
  vec3: EfxVec3;
  /** Pure-JS quaternion helpers. */
  quat: EfxQuat;
}

// ---------------------------------------------------------------------------
// Collision, character & impulse dynamics
// ---------------------------------------------------------------------------

/**
 * A sphere collider.
 *
 * @group Values
 */
interface SphereShape {
  /** Discriminator selecting the sphere shape. */
  type: 'sphere';
  /** Sphere radius (must be > 0). */
  radius: number;
}

/**
 * An axis-aligned box collider.
 *
 * @group Values
 */
interface BoxShape {
  /** Discriminator selecting the box shape. */
  type: 'box';
  /** Full box extent `[x, y, z]` (each component > 0). */
  size: Vec3;
}

/**
 * A vertical capsule collider.
 *
 * @group Values
 */
interface CapsuleShape {
  /** Discriminator selecting the capsule shape. */
  type: 'capsule';
  /** Capsule radius (must be > 0). */
  radius: number;
  /** Total tip-to-tip height including caps; must be >= 2 * radius. */
  height: number;
}

/**
 * A static triangle-mesh collider built from a live Mesh.
 *
 * @group Values
 */
interface MeshShape {
  /** Discriminator selecting the triangle-mesh shape. */
  type: 'mesh';
  /** A live Mesh (static bodies and queries only). */
  mesh: EfxMesh;
}

/**
 * A collision shape accepted by bodies and by the spatial queries.
 *
 * @example
 * ```js
 * const box  = { type: 'box', size: [1, 1, 1] };
 * const ball = { type: 'sphere', radius: 0.5 };
 * const hero = { type: 'capsule', radius: 0.4, height: 1.8 };
 * const ramp = { type: 'mesh', mesh: rampMesh };
 * ```
 * @group Values
 */
type PhysicsShape = SphereShape | BoxShape | CapsuleShape | MeshShape;

/**
 * Options for `physics.createBody`.
 *
 * @example
 * ```js
 * const crate = efx.physics.createBody(
 *   { type: 'box', size: [1, 1, 1] },
 *   { dynamic: true, mass: 2, friction: 0.6, restitution: 0.1, position: [0, 3, 0] },
 * );
 * ```
 * @hidden
 * @inline
 */
interface CreateBodyOptions {
  /** Simulated by the solver when true (default `false` = static). */
  dynamic?: boolean;
  /** Report-only volume that never resolves (default `false`). */
  sensor?: boolean;
  /** Initial position in world units (default `[0, 0, 0]`). */
  position?: Vec3;
  /** Dynamic mass (default 1, must be positive). */
  mass?: number;
  /** Surface friction (default 0.5). */
  friction?: number;
  /** Bounciness in `[0, 1]` (default 0). */
  restitution?: number;
  /** Collision layer bitmask (32-bit; default all bits). */
  layer?: number;
  /** Collision mask bitmask (32-bit; default all bits). */
  mask?: number;
}

/**
 * Options for `physics.createStaticMesh`.
 *
 * @example
 * ```js
 * const ramp = efx.physics.createStaticMesh(rampMesh, { friction: 0.8 });
 * ```
 * @hidden
 * @inline
 */
interface CreateStaticMeshOptions {
  /** Initial position in world units (default `[0, 0, 0]`). */
  position?: Vec3;
  /** Report-only volume that never resolves (default `false`). */
  sensor?: boolean;
  /** Surface friction (default 0.5). */
  friction?: number;
  /** Bounciness in `[0, 1]` (default 0). */
  restitution?: number;
  /** Collision layer bitmask (32-bit; default all bits). */
  layer?: number;
  /** Collision mask bitmask (32-bit; default all bits). */
  mask?: number;
}

/**
 * Options for `physics.createCharacter`.
 *
 * @example
 * ```js
 * const hero = efx.physics.createCharacter(0.4, 1.8, {
 *   position: [-5, 1, 0],
 *   floorMaxAngle: 50, stepHeight: 0.35, floorSnapLength: 0.15,
 * });
 * ```
 * @hidden
 * @inline
 */
interface CreateCharacterOptions {
  /** Initial position in world units (default `[0, 0, 0]`). */
  position?: Vec3;
  /** Up direction (default `[0, 1, 0]`, must be non-zero). */
  up?: Vec3;
  /** Maximum walkable floor angle in degrees (default 45). */
  floorMaxAngle?: number;
  /** Floor snap distance (default 0.1). */
  floorSnapLength?: number;
  /** Step-up height; `0` disables step-up (default 0.3). */
  stepHeight?: number;
  /** Maximum slide iterations per move (positive integer, default 6). */
  maxSlides?: number;
  /** Collision safe margin (default 0.001). */
  safeMargin?: number;
  /** Collision layer bitmask (32-bit; default all bits). */
  layer?: number;
  /** Collision mask bitmask (32-bit; default all bits). */
  mask?: number;
}

/**
 * One contact reported on a dynamic body's `contacts` list.
 *
 * @group Results
 */
interface PhysicsContact {
  /** The other collider's handle (`null` for a static mesh or character). */
  readonly body: EfxBody | null;
  /** True when the contact is with a sensor. */
  readonly sensor: boolean;
  /** Contact normal `[x, y, z]` in world units. */
  readonly normal: Vec3;
  /** Contact point `[x, y, z]` in world units. */
  readonly point: Vec3;
  /** Penetration depth. */
  readonly depth: number;
  /** Applied impulse magnitude. */
  readonly impulse: number;
}

/**
 * A native-backed collider in the single physics world. The world holds it
 * until `destroy()` or `physics.clear()`: dropping the last script reference
 * does not remove it from the simulation.
 * @group Physics
 */
interface EfxBody {
  /** Read-only world position (mutate `velocity` to move a dynamic body). */
  readonly position: Vec3;
  /** Read-write linear velocity. */
  velocity: Vec3;
  /** Read-only column-major translation matrix, usable directly by `drawMesh`. */
  readonly transform: Mat4;
  /** Read-only contacts from the last `step`; valid until the next `step`. */
  readonly contacts: PhysicsContact[];
  /**
   * Apply an instantaneous impulse.
   *
   * @param v - Impulse vector in world units.
   */
  applyImpulse(v: Vec3): void;
  /**
   * Apply a force for the next `step`.
   *
   * @param v - Force vector in world units.
   */
  applyForce(v: Vec3): void;
  /**
   * Teleport the body: place it at `p` immediately, clearing velocity.
   *
   * @param p - Target world position `[x, y, z]`.
   */
  setPosition(p: Vec3): void;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * One collision reported by `Character.moveAndSlide`.
 *
 * @group Results
 */
interface PhysicsMoveCollision {
  /** The blocking collider's handle (`null` for a static mesh or character). */
  readonly body: EfxBody | null;
  /** Collision normal `[x, y, z]`. */
  readonly normal: Vec3;
  /** Collision point `[x, y, z]`. */
  readonly point: Vec3;
}

/**
 * The result of `Character.moveAndSlide`.
 *
 * @group Results
 */
interface PhysicsMoveResult {
  /** Resulting world position. */
  readonly position: Vec3;
  /** True when the move ended on a walkable floor. */
  readonly onFloor: boolean;
  /** True when the move was blocked by a wall. */
  readonly onWall: boolean;
  /** True when the move was blocked by a ceiling. */
  readonly onCeiling: boolean;
  /** Floor normal `[x, y, z]` when on a floor. */
  readonly floorNormal: Vec3;
  /** Collisions encountered during the move. */
  readonly collisions: PhysicsMoveCollision[];
}

/**
 * A native-backed kinematic capsule character controller. The world holds it
 * until `destroy()` or `physics.clear()`: dropping the last script reference
 * does not remove it from the simulation.
 * @group Physics
 */
interface EfxCharacter {
  /** Read-only world position. */
  readonly position: Vec3;
  /** Read-write velocity (drives one-way pushes during `step`). */
  velocity: Vec3;
  /** Read-only: true when currently standing on a floor. */
  readonly onFloor: boolean;
  /**
   * Sweep and slide the capsule.
   *
   * @param motion - Desired displacement for this call, in world units.
   * @returns The move result: position, floor/wall/ceiling flags, and collisions.
   */
  moveAndSlide(motion: Vec3): PhysicsMoveResult;
  /**
   * Teleport the character: place it at `p` immediately, clearing velocity.
   *
   * @param p - Target world position `[x, y, z]`.
   */
  setPosition(p: Vec3): void;
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * Options for `physics.raycast`.
 *
 * @example
 * ```js
 * const hit = efx.physics.raycast(hero.position, [1, 0, 0], { maxDistance: 6 });
 * if (hit) efx.log('hit at ' + hit.distance.toFixed(2));
 * ```
 * @hidden
 * @inline
 */
interface RaycastOptions {
  /** Collision mask bitmask filter. */
  mask?: number;
  /** Return every hit sorted by distance instead of the first. */
  all?: boolean;
  /** Include sensors (excluded by default). */
  sensors?: boolean;
}

/**
 * One raycast hit.
 *
 * @group Results
 */
interface PhysicsRayHit {
  /** Hit point `[x, y, z]`. */
  readonly point: Vec3;
  /** Surface normal `[x, y, z]` at the hit. */
  readonly normal: Vec3;
  /** Distance from the ray origin. */
  readonly distance: number;
  /** The hit collider's handle (`null` for a static mesh or character). */
  readonly body: EfxBody | EfxCharacter | null;
}

/**
 * Options for `physics.overlap`.
 *
 * @hidden
 * @inline
 */
interface OverlapOptions {
  /** Query position in world units (default `[0, 0, 0]`). */
  position?: Vec3;
  /** Collision mask bitmask filter. */
  mask?: number;
}

/**
 * Options for `physics.shapeCast`.
 *
 * @hidden
 * @inline
 */
interface ShapeCastOptions {
  /** Collision mask bitmask filter. */
  mask?: number;
  /** Include sensors (excluded by default). */
  sensors?: boolean;
}

/**
 * One shape-cast hit.
 *
 * @group Results
 */
interface PhysicsShapeHit {
  /** Hit point `[x, y, z]`. */
  readonly point: Vec3;
  /** Surface normal `[x, y, z]` at the hit. */
  readonly normal: Vec3;
  /** Fraction along `motion` where the hit occurred (`0..1`). */
  readonly fraction: number;
  /** The hit collider's handle (`null` for a static mesh or character). */
  readonly body: EfxBody | EfxCharacter | null;
}

/**
 * The single physics world. The script owns stepping: call `step(dt)` each
 * frame and the engine never advances the world on its own.
 *
 * @example
 * ```js
 * efx.physics.gravity = [0, -9.81, 0];
 * const ground = efx.physics.createBody(
 *   { type: 'box', size: [40, 1, 40] }, { position: [0, -0.5, 0] });
 * const crate = efx.physics.createBody(
 *   { type: 'box', size: [1, 1, 1] }, { dynamic: true, mass: 2, position: [0, 3, 0] });
 * const hero = efx.physics.createCharacter(0.4, 1.8);
 *
 * efx.registerUpdateHook((dt) => {
 *   efx.physics.step(dt);
 *   hero.moveAndSlide([1.5 * dt, -9.81 * dt, 0]);
 * });
 * ```
 * @group Physics
 */
/**
 * Options for `physics.debugDraw`.
 *
 * @hidden
 * @inline
 */
interface DebugDrawOptions {
  /** Hull tint (default a debug green); a 3-component color is opaque. */
  color?: Color;
  /** Hull alpha in `[0, 1]` (default translucent). */
  alpha?: number;
}

interface EfxPhysics {
  /** World gravity `[x, y, z]` (read-write; default `[0, -9.81, 0]`). */
  gravity: Vec3;
  /** Solver iteration count (read-write positive integer; default 8). */
  iterations: number;
  /**
   * Advance the world.
   *
   * A `dt` larger than the engine's maximum substep (1/60 s) is internally
   * simulated as several equal substeps, so a low frame rate cannot make a
   * body skip thin static geometry; the default 1/60 cadence is unchanged.
   * An accumulated `applyForce` acts over the whole `dt`.
   *
   * @param dt - Time step in seconds.
   */
  step(dt: number): void;
  /** Remove every collider and character from the world (existing handles become destroyed). */
  clear(): void;
  /**
   * Record an unlit translucent hull for every live collider into the display
   * list (call from a render hook). Boxes, spheres, and capsules draw their
   * shape; static triangle-mesh colliders draw their world AABB.
   *
   * @param opts - Optional tint and alpha.
   */
  debugDraw(opts?: DebugDrawOptions): void;
  /**
   * Create a static, dynamic, or sensor body.
   *
   * @param shape - Collider shape (required, positional).
   * @param opts - Optional kind, placement, and material options.
   * @returns The new body handle.
   */
  createBody(shape: PhysicsShape, opts?: CreateBodyOptions): EfxBody;
  /**
   * Create a static triangle-mesh collider from a live Mesh.
   *
   * @param mesh - Source mesh (arbitrary surface count).
   * @param opts - Optional placement and material options.
   * @returns The new static body handle.
   */
  createStaticMesh(mesh: EfxMesh, opts?: CreateStaticMeshOptions): EfxBody;
  /**
   * Create a kinematic capsule character controller.
   *
   * @param radius - Capsule radius (must be > 0).
   * @param height - Total tip-to-tip capsule height; must be >= 2 * radius.
   * @param opts - Optional placement, movement, and collision options.
   * @returns The new character handle.
   */
  createCharacter(radius: number, height: number,
                  opts?: CreateCharacterOptions): EfxCharacter;
  /**
   * Cast a ray and return the nearest hit.
   *
   * @param origin - Ray origin in world units.
   * @param direction - Ray direction (normalized by the engine).
   * @param maxDistance - Maximum ray distance (positive finite).
   * @param opts - Optional mask, all-hits, and sensor options.
   * @returns The first hit, or `null` when nothing is hit.
   */
  raycast(origin: Vec3, direction: Vec3, maxDistance: number,
          opts?: RaycastOptions): PhysicsRayHit | null;
  /**
   * Cast a ray and return every hit sorted by distance.
   *
   * @param origin - Ray origin in world units.
   * @param direction - Ray direction (normalized by the engine).
   * @param maxDistance - Maximum ray distance (positive finite).
   * @param opts - Query options with `all: true`.
   * @returns Every hit sorted by distance.
   */
  raycast(origin: Vec3, direction: Vec3, maxDistance: number,
          opts?: RaycastOptions & { all: true }): PhysicsRayHit[];
  /**
   * Find bodies and characters intersecting a shape (including sensors).
   *
   * @param shape - Query shape.
   * @param opts - Optional query position and mask.
   * @returns The live handles that intersect `shape`.
   */
  overlap(shape: PhysicsShape, opts?: OverlapOptions): (EfxBody | EfxCharacter)[];
  /**
   * Sweep a shape and return the first hit.
   *
   * @param shape - Shape to sweep.
   * @param from - Sweep start in world units.
   * @param motion - Sweep displacement in world units.
   * @param opts - Optional mask and sensor inclusion.
   * @returns The first hit, or `null` when nothing is hit.
   */
  shapeCast(shape: PhysicsShape, from: Vec3, motion: Vec3,
            opts?: ShapeCastOptions): PhysicsShapeHit | null;
}

// ---------------------------------------------------------------------------
// Graphics sub-namespace (ADR 0050)
// ---------------------------------------------------------------------------

/**
 * The graphics surface: 2D and 3D drawing, camera and light state, post
 * processing, and the graphics resource factories. Reached as
 * `efx.graphics`; names, signatures, semantics, and error behavior are
 * unchanged by the move from the `efx` root.
 * @group Graphics
 */
/**
 * A world-space picking ray returned by `graphics.screenRay`.
 *
 * @group Results
 */
interface ScreenRay {
  /** Ray origin (the 3D camera eye position). */
  origin: Vec3;
  /** Unit-length ray direction. */
  direction: Vec3;
}

/**
 * Result of `graphics.loadIndexedImage`: the decoded palette-index bitmap
 * plus the PNG's palette colors.
 *
 * @group Results
 */
interface IndexedImage {
  /** Live `indexed8` ImageData (one palette-index byte per pixel). */
  image: EfxImageData;
  /** 256 RGBA `Color` entries from PLTE/tRNS (unused entries transparent). */
  palette: Color[];
}

interface EfxGraphics {
  // 2D drawing

  /**
   * Set the frame clear color.
   *
   * @param color - Clear color `[r, g, b, a]` (default black).
   */
  setClearColor(color: Color): void;
  /**
   * Set the 2D virtual pixel frame and its projection state.
   *
   * @param opts - Frame, center, zoom, and rotation.
   */
  setCamera2D(opts: Camera2DOptions): void;
  /**
   * Set the single 2D rectangular clip, or clear it with `null`.
   *
   * The rectangle is in 2D frame pixels (screen space): the 2D camera's pan,
   * zoom, and rotation move the drawn content under a fixed clip window. It
   * clips `drawQuad`, `drawSprites`, `drawText`, and the shape/line verbs,
   * including draws into an active RenderTarget and a RenderTarget sampled as
   * a texture. It does not clip meshes, billboards, particles, post effects,
   * or clears.
   *
   * The clip is frame-local state reset to "no clip" at the start of every
   * frame, and each call replaces the previous rectangle (there is no nesting
   * or restore). The rectangle is snapshotted into each draw record, so a
   * later call never changes an earlier draw.
   *
   * @param rect - Axis-aligned rectangle in frame pixels, or `null` to clear.
   */
  setClipRect(rect: ClipRect | null): void;
  /**
   * Set the single 3D viewport, or restore the full surface with `null`.
   *
   * The rectangle is in 2D frame pixels. It maps to the active surface
   * (window or RenderTarget, including render scale), and the mapped surface
   * rect's width divided by its height is the 3D projection aspect. NDC maps
   * into the sub-rectangle, so 3D stays round even when the 2D frame
   * stretches non-uniformly.
   *
   * The viewport limits `drawMesh`, `drawBillboard`, `drawParticles`, and
   * 3D physics debug lines. It does not affect 2D draws, the 2D clip, post
   * effects, or clears. The pass still clears color and depth for the whole
   * surface; depth is shared across overlapping viewports.
   *
   * Unlike `setClipRect`, the viewport is persistent state like
   * `setCamera3D`: it does not reset each frame, and a game swap resets it to
   * the full surface. Each call replaces the previous rectangle (no nesting),
   * and the rect is snapshotted into each 3D record so sequential viewports
   * are possible.
   *
   * @param rect - Axis-aligned rectangle in frame pixels, or `null` to restore
   *               the full surface.
   */
  setViewport3D(rect: ViewportRect | null): void;
  /**
   * Set one row of the fixed 256-palette table used by indexed textures.
   *
   * The engine owns a fixed 256×256 RGBA8 palette table (256 palettes × 256
   * colors). All rows start as the opaque identity grayscale ramp, so palette
   * row 0 renders an indexed texture as grayscale until replaced. This is
   * persistent plain engine state (like the cameras and lights), not a
   * resource class or slot bank: it resets to the default ramp on a game
   * swap, and changes are visible to every draw played after the call
   * (including records created earlier in the same frame).
   *
   * @param index - Palette row, an integer in `0..255` (palette 0 is the default).
   * @param colors - Exactly 256 `Color` entries (`[r, g, b]` or `[r, g, b, a]`).
   */
  setPalette(index: number, colors: Color[]): void;
  /**
   * Build CPU pixels as an ImageData.
   *
   * @param width - Image width in pixels (must be > 0).
   * @param height - Image height in pixels (must be > 0).
   * @param pixels - Flat RGBA8 bytes of length `width * height * 4`, or palette-index bytes of length `width * height` with `{ format: 'indexed8' }`.
   * @param opts - Optional pixel format (`'rgba8'` default or `'indexed8'`).
   * @returns The new ImageData.
   */
  createImageData(width: number, height: number, pixels: number[] | Uint8Array,
                  opts?: CreateImageDataOptions): EfxImageData;
  /**
   * Upload ImageData to a GPU texture.
   *
   * Indexed data is uploaded as a single-channel texture sampled with nearest
   * filtering and no mipmaps; linear filtering and mipmaps throw `TypeError`
   * for indexed data. Dynamic updates must use the same pixel format as the
   * texture.
   *
   * @param imageData - Source pixels.
   * @param opts - Optional wrap, filter, and mipmap settings.
   * @returns The new texture.
   */
  createTexture(imageData: EfxImageData, opts?: TextureOptions): EfxTexture;
  /**
   * Record one textured quad.
   *
   * @param texture - Live texture or render target to sample (the thing drawn leads).
   * @param x - Quad top-left x in frame pixels.
   * @param y - Quad top-left y in frame pixels.
   * @param opts - Optional tint, transform, size, origin, source rect, and blend.
   */
  drawQuad(texture: EfxSample, x: number, y: number, opts?: DrawQuadOptions): void;
  /**
   * Record one rectangle, filled by default or stroked in line mode.
   *
   * @param x - Rectangle top-left x in frame pixels.
   * @param y - Rectangle top-left y in frame pixels.
   * @param width - Rectangle width in frame pixels (finite; ≤ 0 is a no-op).
   * @param height - Rectangle height in frame pixels (finite; ≤ 0 is a no-op).
   * @param opts - Optional mode, color, transform, pivot, stroke controls, and blend.
   */
  drawRect(x: number, y: number, width: number, height: number,
           opts?: DrawShapeOptions): void;
  /**
   * Record one circle, filled by default or stroked in line mode.
   *
   * @param x - Circle center x in frame pixels.
   * @param y - Circle center y in frame pixels.
   * @param radius - Circle radius in frame pixels (finite; ≤ 0 is a no-op).
   * @param opts - Optional mode, color, transform, pivot, stroke controls, blend, and segment count.
   */
  drawCircle(x: number, y: number, radius: number,
             opts?: DrawCircleOptions): void;
  /**
   * Record one simple polygon, filled by default or stroked closed in line
   * mode. Concave polygons are supported; self-intersecting input is not.
   *
   * @param points - Polygon points in frame pixels.
   * @param opts - Optional mode, color, transform, pivot, stroke controls, and blend.
   */
  drawPolygon(points: Vec2[], opts?: DrawShapeOptions): void;
  /**
   * Record one open polyline with miter/bevel joins and butt/square caps.
   *
   * `drawLine` is always stroked and never closes the path. Consecutive
   * duplicate points are skipped, and fewer than two distinct points is a
   * no-op. Use `drawPolygon` with `mode: 'line'` for a closed outline.
   *
   * @param points - Two or more `[x, y]` points in frame pixels (at most 4096).
   * @param opts - Optional color, width, join, miter limit, cap, and blend.
   */
  drawLine(points: Vec2[], opts?: DrawLineOptions): void;
  /**
   * Set the frame-local blend render state.
   *
   * Applies to draws that do not carry their own `blend` (2D quads and
   * sprite batches, mesh surfaces without a material blend, and billboards).
   * The engine resets it to `'alpha'` at the start of every frame, so set it
   * inside the render hook. Particle systems without a configured `blend`
   * inherit it at draw time.
   *
   * @param mode - `'alpha'` (frame default), `'additive'`, or `'subtractive'`.
   */
  setBlendMode(mode: EfxBlendMode): void;

  // 3D core

  /**
   * Set the single 3D camera (separate from the 2D frame).
   *
   * @param pos - Camera position in world units.
   * @param target - Point the camera looks at, in world units.
   * @param fov - Vertical field of view in degrees.
   * @param opts - Optional near and far clip planes.
   */
  setCamera3D(pos: Vec3, target: Vec3, fov: number, opts?: Camera3DOptions): void;
  /**
   * Build multi-surface MeshData from a surface list.
   *
   * @param surfaces - 1..16 surfaces, each a Godot surface / glTF primitive.
   * @param materials - Optional parallel array; `null` selects the engine default.
   * @param opts - Optional bag; `bounds` replaces the engine-computed mesh
   *   bounds (used by frustum culling) with the given box.
   * @returns The new CPU MeshData.
   */
  createMeshData(surfaces: MeshSurfaceData[],
                 materials?: (Material | null)[],
                 opts?: CreateMeshDataOptions): EfxMeshData;
  /**
   * Upload all surfaces of MeshData to a GPU mesh.
   *
   * @param meshData - Source CPU mesh data.
   * @returns The new GPU mesh.
   */
  createMesh(meshData: EfxMeshData): EfxMesh;
  /**
   * Draw a whole mesh, depth-tested, under the recorded 3D camera.
   *
   * The draw is frustum-culled by default: a mesh whose transformed bounds
   * lie fully outside the current 3D camera's view records nothing (skinned
   * draws are never culled). Pass `cull: false` to disable.
   *
   * @param mesh - Live mesh to draw (required positional argument).
   * @param opts - Optional transform, tint, skinned flag, depth-write, and frustum-cull flag.
   */
  drawMesh(mesh: EfxMesh, opts?: DrawMeshOptions): void;
  /**
   * Build single-surface cube MeshData.
   *
   * @param opts - Optional size and bound material.
   * @returns The new CPU MeshData.
   */
  makeCube(opts?: MakeCubeOptions): EfxMeshData;
  /**
   * Build single-surface plane MeshData (on XZ, facing +Y).
   *
   * @param opts - Optional size, segments, and bound material.
   * @returns The new CPU MeshData.
   */
  makePlane(opts?: MakePlaneOptions): EfxMeshData;
  /**
   * Build single-surface UV sphere MeshData.
   *
   * @param opts - Optional radius, segments, and bound material.
   * @returns The new CPU MeshData.
   */
  makeSphere(opts?: MakeSphereOptions): EfxMeshData;
  /**
   * Build single-surface vertical capsule MeshData.
   *
   * @param opts - Optional radius, height, segments, and bound material.
   * @returns The new CPU MeshData.
   */
  makeCapsule(opts?: MakeCapsuleOptions): EfxMeshData;
  /**
   * Build single-surface heightfield MeshData from an image's per-pixel
   * luminance: a grid in the XZ plane facing `+Y`, centered on the origin,
   * where Rec. 709 luminance (0..1, alpha ignored) becomes vertex height.
   * uv maps the full image, so the loaded image textures the field with no
   * rewrapping; normals follow the sampled surface. Builds can be large —
   * one vertex per sampled pixel — so `step` decimates big heightmaps.
   *
   * @param image - Source pixels (from `loadImage`, `createImageData`, or
   *                `noise.imageData`).
   * @param opts - Optional region, decimation step, height scale, world
   *               size, and bound material.
   * @returns The new CPU MeshData.
   */
  makeHeightfield(image: EfxImageData,
                  opts?: MakeHeightfieldOptions): EfxMeshData;
  /**
   * Cast a world-space ray through a frame-space screen point under the
   * current 3D camera. `x, y` use the same space mouse input reports (the
   * active 2D frame; the rendering surface when no frame was set), so
   * `screenRay(...efx.mouse.position)` picks what the cursor is over.
   *
   * @param x - Screen x in frame pixels.
   * @param y - Screen y in frame pixels.
   * @returns The ray `{ origin, direction }` (eye position, unit direction); throws `Error` before any `setCamera3D`.
   */
  screenRay(x: number, y: number): ScreenRay;

  // Lights & per-surface Phong materials

  /**
   * Set a point-light slot.
   *
   * @param slot - Slot index `0..3`.
   * @param opts - Light options, or `null` to disable the slot.
   */
  setLight(slot: number, opts: PointLightOptions | null): void;
  /**
   * Set the single directional light.
   *
   * @param opts - Light options, or `null` to disable it.
   */
  setDirectionalLight(opts: DirectionalLightOptions | null): void;
  /**
   * Set the scene ambient light, the flat unshadowed fill used by lit mesh
   * surfaces that do not supply their own `Material.ambient` colour.
   *
   * A material's explicit ambient colour replaces this colour for that surface;
   * an omitted colour inherits the value captured when each `drawMesh` was
   * recorded, so a mid-frame change affects only later draws. The state
   * persists across frames until changed, like the lights and cameras, and a
   * game swap resets it to black. Unlit materials, 2D quads, billboards, and
   * particles ignore it. It is applied before fog and is not scaled by
   * directional shadows.
   *
   * @param color - Ambient color, or `null` to disable it (the default black).
   */
  setAmbientLight(color: Color | null): void;
  /**
   * Set the engine-wide fog (mesh draws only; unlit materials are
   * unaffected). Distance-based: linear `near`→`far` ramp, or exponential
   * density falloff. Fragments blend toward the fog color after lighting.
   *
   * Fog affects mesh draws only — billboards, particles and 2D quads are
   * unaffected — and never unlit materials, so unlit-rendered skyboxes stay
   * crisp above a fogged scene. For seamless horizons set the clear color
   * to the fog color: the engine does not tint the clear color for you.
   *
   * @param opts - Fog options, or `null` to disable fog (the default).
   */
  setFog(opts: FogOptions | null): void;
  /**
   * Enable or disable the directional-light shadow map.
   *
   * Shadowing is a frame-global renderer effect, not a per-draw option: the
   * state persists across frames until changed (like the cameras and lights)
   * and a game swap turns it off. When enabled and a directional light is
   * present, the engine renders one automatically fitted shadow map per frame
   * over a fixed near range (30 world units) of the view and darkens only the
   * directional light's contribution; receivers beyond that range stay lit.
   * Ambient, emissive, point lights, and fog are unchanged. Opaque and alpha-mask meshes cast
   * (including skinned meshes); `'blend'` surfaces and `depthWrite: false`
   * draws do not. Unlit materials do not receive shadows, while unlit opaque
   * geometry still casts. There is no shadow-map resource, resolution, bias,
   * or shadow camera exposed to scripts.
   *
   * @param enabled - Whether directional shadows are enabled.
   */
  setShadows(enabled: boolean): void;

  // Render targets

  /**
   * Create a GPU render target with a color and depth attachment.
   *
   * @param width - Target width in pixels (positive integer, 1..4096).
   * @param height - Target height in pixels (positive integer, 1..4096).
   * @returns The new render target.
   */
  createRenderTarget(width: number, height: number): EfxRenderTarget;
  /**
   * Redirect subsequently recorded draws into a render target, clearing it on entry.
   *
   * @param rt - Target to draw into.
   */
  beginRenderTarget(rt: EfxRenderTarget): void;
  /** Return to the default target. */
  endRenderTarget(): void;

  // Post effects & render scale

  /**
   * Set the declarative post-effect chain.
   *
   * @param list - Up to 8 effect entries, or `null`/`[]` to clear the chain.
   */
  setPostEffects(list: EfxPostEffect[] | null): void;
  /**
   * Set the scene-resolution scale and final blit filter.
   *
   * `scale: 2` with `filter: 'linear'` is 2× supersampling: cleaner edges and
   * text for four times the scene fragments. The engine-owned scene target is
   * clamped to its maximum target dimension, so a very large surface resolves
   * the chain at the cap instead of dropping it.
   *
   * @example
   * ```js
   * efx.graphics.setRenderScale(2, { filter: 'linear' }); // supersampled
   * efx.graphics.setRenderScale(1);                       // native
   * ```
   *
   * @param scale - Scene resolution ratio in `(0, 2]` (default 1).
   * @param opts - Optional blit filter.
   */
  setRenderScale(scale: number, opts?: RenderScaleOptions): void;

  // Resource loading (paths relative to the resource root)

  /**
   * Decode a PNG/JPEG image resource to RGBA8.
   *
   * @param path - Resource-root-relative path.
   * @returns The decoded ImageData.
   */
  loadImage(path: string): EfxImageData;
  /**
   * Decode an indexed PNG resource to raw palette indices and its palette.
   *
   * Supports PNG color type 3 (indexed), bit depth 8, non-interlaced, with
   * PLTE and optional tRNS; returns a live `indexed8` ImageData holding the
   * original indices plus 256 `Color` entries (unused entries transparent).
   * Compose with `setPalette` and `createTexture` to draw it.
   *
   * @param path - Resource-root-relative path.
   * @returns `{ image, palette }`.
   */
  loadIndexedImage(path: string): IndexedImage;

  // glTF 2.0 static import

  /**
   * Import a glTF/GLB mesh (materials converted and bound per surface).
   *
   * @param path - Resource-root-relative path.
   * @param opts - Optional mesh selector.
   * @returns The imported CPU MeshData.
   */
  loadMeshData(path: string, opts?: LoadMeshDataOptions): EfxMeshData;

  /**
   * Load a glTF/GLB container for extracting multiple resources. Extracted
   * resources own deep copies and remain valid after `doc.destroy()`.
   *
   * @param path - Resource-root-relative path.
   * @returns A live GltfDocument.
   */
  loadGltf(path: string): EfxGltfDocument;

  /**
   * Load every animation in a glTF/GLB asset into an independent library.
   * Equivalent to `loadGltf(path).createAnimationLibrary()` plus document
   * cleanup.
   *
   * @param path - Resource-root-relative path.
   * @returns A live AnimationLibrary.
   */
  loadAnimationLibrary(path: string): EfxAnimationLibrary;

  // Font + text (C-implemented mid-level facilities)

  /**
   * Parse a `.ttf`/`.otf` font into FontData.
   *
   * @param path - Resource-root-relative path.
   * @returns The parsed FontData.
   */
  loadFontData(path: string): EfxFontData;
  /**
   * Bake a fixed glyph atlas from FontData.
   *
   * @param fontData - Parsed source font.
   * @param size - Pixel size baked into the atlas (must be > 0).
   * @param opts - Optional charset, gutter, filter, and baked effects.
   * @returns The baked Font.
   */
  createFont(fontData: EfxFontData, size: number, opts?: CreateFontOptions): EfxFont;
  /**
   * Lay out and record 2D text quads.
   *
   * @param text - Text to draw (supports newlines).
   * @param font - Baked font to draw with.
   * @param x - Anchor x in frame pixels.
   * @param y - Anchor y in frame pixels.
   * @param opts - Optional alignment, wrap, colors, rotation, and scale.
   * @returns The laid-out bounds.
   */
  drawText(text: string, font: EfxFont, x: number, y: number,
           opts?: TextOptions): TextBounds;

  // World-space billboards, batched 2D sprites, CPU particles

  /**
   * Record one world-space billboard quad.
   *
   * @param texture - Live texture or render target to sample (the thing drawn leads).
   * @param pos - World position `[x, y, z]`.
   * @param opts - Optional size, tint, facing, and depth options.
   */
  drawBillboard(texture: EfxSample, pos: Vec3, opts?: DrawBillboardOptions): void;
  /**
   * Record a batch of 2D sprite quads from one texture.
   *
   * @param texture - Live texture or render target to sample.
   * @param sprites - One options bag per quad; validation is atomic.
   * @param opts - Optional batch-level blend mode.
   */
  drawSprites(texture: EfxSample, sprites: SpriteOptions[],
              opts?: DrawSpritesOptions): void;
  /**
   * Create a native-backed CPU particle system.
   *
   * @param texture - Live texture or render target for every particle quad.
   * @param max - Maximum live particles (integer, 1..65536).
   * @param lifetime - Particle lifetime in seconds: a number or `[min, max]`.
   * @param opts - Optional emitter, motion, appearance, and blending options.
   * @returns The new particle system.
   */
  createParticleSystem(texture: EfxSample, max: number,
                       lifetime: number | [number, number],
                       opts?: ParticleSystemCreateOptions): EfxParticleSystem;
  /**
   * Record one batch for a particle system's live particles.
   *
   * @param system - System whose live particles to draw.
   */
  drawParticles(system: EfxParticleSystem): void;
  /**
   * Engine-owned 1×1 opaque-white texture usable in any draw (read-only;
   * `destroy()` on it throws).
   */
  readonly whiteTexture: EfxTexture;
}

// ---------------------------------------------------------------------------
// Resource loading (efx.io) and named colors (efx.color)
// ---------------------------------------------------------------------------

/**
 * Synchronous resource loaders, reached as `efx.io`. Paths are relative to
 * the resource root (directory or zip) and obey its escape rules; a non-string
 * path throws `TypeError` and a missing, unreadable, or escaping path throws
 * a standard `Error`.
 * @group IO
 */
interface EfxIo {
  /**
   * Read a UTF-8 text resource.
   *
   * @param path - Resource-root-relative path.
   * @returns The decoded text.
   */
  loadText(path: string): string;
  /**
   * Read a resource as raw bytes.
   *
   * @param path - Resource-root-relative path.
   * @returns A fresh `Uint8Array` copy of the file's bytes, with no decoding applied.
   */
  loadData(path: string): Uint8Array;
}

/**
 * Named color constants, reached as `efx.color`: the CSS basic 16 plus
 * `transparent`. Each is a `Color` (`[r, g, b, a]`) frozen at runtime, so a
 * script cannot mutate engine state through it. There are no functions here.
 * @group Values
 */
interface EfxColor {
  /** `[0, 1, 1, 1]`. */
  readonly aqua: Color;
  /** `[0, 0, 0, 1]`. */
  readonly black: Color;
  /** `[0, 0, 1, 1]`. */
  readonly blue: Color;
  /** `[1, 0, 1, 1]`. */
  readonly fuchsia: Color;
  /** `[0.5, 0.5, 0.5, 1]`. */
  readonly gray: Color;
  /** `[0, 0.5, 0, 1]`. */
  readonly green: Color;
  /** `[0, 1, 0, 1]`. */
  readonly lime: Color;
  /** `[0.5, 0, 0, 1]`. */
  readonly maroon: Color;
  /** `[0, 0, 0.5, 1]`. */
  readonly navy: Color;
  /** `[0.5, 0.5, 0, 1]`. */
  readonly olive: Color;
  /** `[0.5, 0, 0.5, 1]`. */
  readonly purple: Color;
  /** `[1, 0, 0, 1]`. */
  readonly red: Color;
  /** `[0.75, 0.75, 0.75, 1]`. */
  readonly silver: Color;
  /** `[0, 0.5, 0.5, 1]`. */
  readonly teal: Color;
  /** `[1, 1, 1, 1]`. */
  readonly white: Color;
  /** `[1, 1, 0, 1]`. */
  readonly yellow: Color;
  /** `[0, 0, 0, 0]`. */
  readonly transparent: Color;
}

// ---------------------------------------------------------------------------
// The single `efx` namespace
// ---------------------------------------------------------------------------

/**
 * @hidden
 * @inline
 * @group Start Here
 */
/**
 * The engine-owned script clock.
 *
 * @group Runtime
 */
interface EfxTime {
  /**
   * Seconds elapsed since the script started, snapshotted at frame start so
   * every read within one frame is identical. A stalled frame advances the
   * clock by at most the engine's maximum step, so time-driven animation
   * cannot teleport. Read-only.
   */
  readonly now: number;
}

interface Efx {
  // Environment & lifecycle

  /**
   * Print a message to stdout followed by a newline and flush.
   *
   * @param msg - Value to print; non-strings use their standard string representation, and omitting it prints an empty line.
   */
  log(msg?: unknown): void;
  /**
   * Request engine termination with an exit code.
   *
   * @param code - Exit code (default 0).
   * @returns Never returns normally: the engine unwinds and exits with `code`.
   */
  quit(code?: number): never;
  /**
   * The host arguments passed to the script run (read-only). A fresh array is
   * returned on every access, so mutating it never affects the engine.
   *
   * @example
   * ```js
   * const argv = efx.args; // e.g. ['one', 'two'] for --script main.js one two
   * ```
   */
  readonly args: string[];
  /**
   * Register a per-frame update hook.
   *
   * @param fn - Called once per frame with `dt` seconds since the previous frame (0 on the first).
   * @returns An idempotent unsubscribe function.
   */
  registerUpdateHook(fn: (dt: number) => void): () => void;
  /**
   * Register a per-frame render hook.
   *
   * @param fn - Called once per frame after update hooks; takes no arguments.
   * @returns An idempotent unsubscribe function.
   */
  registerRenderHook(fn: () => void): () => void;

  // Graphics sub-namespace (ADR 0050)

  /** Graphics drawing, state, and resources. */
  readonly graphics: EfxGraphics;

  // Time (engine clock)

  /** Engine-owned script clock. */
  readonly time: EfxTime;

  // Math, IO, and color sub-namespaces (ADR 0051)

  /** Pure-JS math helpers. */
  readonly math: EfxMath;
  /** Synchronous resource loaders. */
  readonly io: EfxIo;
  /** Named color constants. */
  readonly color: EfxColor;

  // Input: sub-namespaces of the single efx object

  /** Keyboard queries and events. */
  keyboard: EfxKeyboard;
  /** Mouse queries and events. */
  mouse: EfxMouse;
  /** Read-only window metrics. */
  window: EfxWindow;
  /** Gamepad bank queries and connect/disconnect events. */
  gamepad: EfxGamepad;

  // Collision, character & impulse dynamics (single world, script-stepped)

  /** The single physics world. */
  physics: EfxPhysics;

  // Audio playback (engine-owned mixing; no channels or voices in scripts)

  /** Streamed background music and sound effects. */
  audio: EfxAudio;

  // Procedural noise (stateless, seeded, deterministic on every target)

  /** Deterministic procedural noise. */
  readonly noise: EfxNoise;

  // Video playback (MPEG-1)

  /** MPEG-1 video playback. */
  readonly video: EfxVideoNamespace;
}

// ---------------------------------------------------------------------------
// Video playback
// ---------------------------------------------------------------------------

/**
 * Options for `video.openVideo`; these set initial values only.
 *
 * @hidden
 * @inline
 */
interface VideoOptions {
  /** Loop at the end instead of stopping (default `false`). */
  loop?: boolean;
  /** Start with audio muted (default `false`). */
  muted?: boolean;
}

/**
 * A playing MPEG-1 video (opaque native-backed class).
 *
 * Decoding and audio are engine-owned: the engine advances the video once
 * per frame while it plays and uploads each decoded frame to `texture`. The
 * video's audio plays through the engine mixer unless `muted`; scripts never
 * manage a voice or channel.
 *
 * @example
 * ```js
 * const vid = efx.video.openVideo('intro.mpg', { loop: true });
 * vid.play();
 * function render() { efx.graphics.drawQuad(vid.texture, 0, 0, { size: [640, 480] }); }
 * ```
 *
 * @group Video
 */
interface EfxVideo {
  /** Start (or resume) playback; after `ended`, restarts from the beginning. */
  play(): void;
  /** Hold the current time until `play()` is called again. */
  pause(): void;
  /** Current playback time in seconds. Throws `TypeError` when destroyed. */
  readonly currentTime: number;
  /** Total duration in seconds. Throws `TypeError` when destroyed. */
  readonly duration: number;
  /** Frame width in pixels. Throws `TypeError` when destroyed. */
  readonly width: number;
  /** Frame height in pixels. Throws `TypeError` when destroyed. */
  readonly height: number;
  /** `true` once a non-looping video has reached its end. */
  readonly ended: boolean;
  /** Whether the video loops at the end (read-write). */
  loop: boolean;
  /** Whether audio is muted (read-write); does not affect decoding. */
  muted: boolean;
  /**
   * The video's current frame as an engine-owned dynamic Texture, usable in
   * any draw or map slot. Scripts cannot `destroy()` it — it is released
   * with the video.
   */
  readonly texture: EfxTexture;
  /** Release the decoder, texture, and audio deterministically and idempotently. */
  destroy(): void;
}

/**
 * The `efx.video` sub-namespace: MPEG-1 video playback.
 *
 * @group Video
 */
interface EfxVideoNamespace {
  /**
   * Open an MPEG-1 resource from the resource root.
   *
   * @param path - Resource path to a `.mpg` MPEG-1 program stream.
   * @param opts - Optional initial `loop`/`muted` flags.
   * @returns A paused Video at time 0.
   * @throws `Error` when the resource is missing or is not parseable MPEG-1;
   *   `TypeError` for a bad path or options.
   */
  openVideo(path: string, opts?: VideoOptions): EfxVideo;
}

// ---------------------------------------------------------------------------
// Audio playback (F14)
// ---------------------------------------------------------------------------

/**
 * Options for `audio.playAudio`; these set initial values only.
 *
 * @hidden
 * @inline
 */
interface PlayAudioOptions {
  /** Initial linear gain (default `1`); a negative value throws `RangeError`. */
  volume?: number;
  /** Initial stereo pan in `[-1, 1]` (default `0` = center). */
  pan?: number;
  /** Initial playback-rate multiplier (default `1`); values `<= 0` are treated as `1`. */
  pitch?: number;
  /** Loop until stopped (default `false`). */
  loop?: boolean;
}

/**
 * Fully-decoded PCM loaded from the resource root (opaque native-backed class).
 *
 * @group Audio
 */
interface EfxAudioData {
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * A streamed audio resource; each `playAudio` opens an independent decoder (opaque native-backed class).
 *
 * @group Audio
 */
interface EfxAudioStream {
  /** Release the native storage deterministically and idempotently. */
  destroy(): void;
}

/**
 * One playing audio handle (opaque native-backed class).
 *
 * @group Audio
 */
interface EfxAudioHandle {
  /** Whether this handle is currently audible (false when paused, ended, stolen, or before web unlock). */
  readonly playing: boolean;
  /** Whether this handle has been explicitly paused. */
  readonly paused: boolean;
  /** Linear gain. Setting a negative value throws `RangeError`. */
  volume: number;
  /** Stereo pan in `[-1, 1]`; out-of-range values are clamped by the mixer. */
  pan: number;
  /** Playback-rate multiplier; setting a non-positive value throws `RangeError`. */
  pitch: number;
  /** Loop the source until stopped. */
  loop: boolean;
  /** Stop this playback immediately (it cannot be resumed afterwards). */
  stop(): void;
  /** Pause this playback; `playing` becomes `false` and it can be resumed. */
  pause(): void;
  /** Resume a paused playback. */
  resume(): void;
  /** Stop and release the handle deterministically and idempotently. */
  destroy(): void;
}

/**
 * Audio playback. The engine owns all mixing: scripts never see channels,
 * buses, or buffers. Two source kinds are loaded separately from playback:
 * `AudioData` holds fully-decoded PCM and can back many overlapping playheads;
 * `AudioStream` decodes a long resource incrementally. WAV and MP3 resources
 * are supported; only decoded PCM is played (no sequenced/modular formats).
 * All volume control is per-handle plus the single master `volume`; fades are
 * plain handle writes.
 * @group Audio
 */
interface EfxAudio {
  /**
   * Decode a WAV or MP3 resource into fully-decoded PCM.
   *
   * @param path - Root-relative resource path.
   * @returns The decoded data; throws `Error` when it cannot be read or decoded, `TypeError` for a non-string path.
   */
  loadAudioData(path: string): EfxAudioData;
  /**
   * Open a WAV or MP3 resource as a streamed source.
   *
   * @param path - Root-relative resource path.
   * @returns The streamed source; throws `Error` when it cannot be read or decoded, `TypeError` for a non-string path.
   */
  loadAudioStream(path: string): EfxAudioStream;
  /**
   * Start an `AudioData` or `AudioStream` playback.
   *
   * @param source - Data from `loadAudioData` or a stream from `loadAudioStream`.
   * @param opts - Initial volume, pan, pitch, and loop values.
   * @returns The playing handle, or `null` when no voice is available (the playback bank and streaming cap are full, or no device).
   */
  playAudio(source: EfxAudioData | EfxAudioStream, opts?: PlayAudioOptions): EfxAudioHandle | null;
  /** Master output gain applied to all playback. Setting a negative value throws `RangeError`. */
  volume: number;
}

/**
 * The engine-provided script surface; the only global scripts use. It exposes
 * the runtime and lifecycle facilities (`log`, `quit`, the read-only `args`,
 * and the frame-hook registrations) directly, and groups the rest of the
 * engine into domain sub-namespaces: `graphics`, `math`, `io`, `physics`,
 * `keyboard`, `mouse`, `gamepad`, `window`, `audio`, `noise`, and `color`.
 *
 * @example
 * ```js
 * // the smallest complete 3D scene (the "Hello Cube" sample)
 * efx.graphics.setClearColor([0.03, 0.04, 0.09, 1]);
 * efx.graphics.setCamera3D([0, 1.6, 4.2], [0, 0, 0], 60);
 * efx.graphics.setLight(0, { pos: [2.6, 3.6, 3.0], color: [1, 0.95, 0.9, 1], range: 30 });
 * efx.graphics.setDirectionalLight({ dir: [-0.4, -1.0, -0.3], color: [0.18, 0.2, 0.26, 1] });
 *
 * const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1.4 }));
 * cube.setSurfaceMaterial(0, {
 *   ambient:  { color: [0.12, 0.12, 0.16, 1] },
 *   diffuse:  { color: [1, 1, 1, 1] },
 *   specular: { color: [1, 1, 1, 1], shininess: 32 },
 *   emissive: { color: [0, 0, 0, 1] },
 * });
 *
 * let t = 0;
 * function update(dt) { t += dt; }
 * function render() {
 *   const model = efx.math.mat4.rotate(efx.math.mat4.identity(), t * 40, [0, 1, 0]);
 *   efx.graphics.drawMesh(cube, { transform: model, color: [0.95, 0.5, 0.2, 1] });
 * }
 * ```
 *
 * @group Start Here
 */
declare const efx: Efx;

// ---------------------------------------------------------------------------
// Procedural noise (ADR 0059)
// ---------------------------------------------------------------------------

/**
 * The procedural noise algorithm behind `noise.noise2`/`noise3`/`fill2`.
 *
 * @group Enums
 */
type NoiseType =
  | 'opensimplex2' | 'opensimplex2s' | 'cellular' | 'perlin'
  | 'valuecubic' | 'value';

/**
 * The domain warp applied to coordinates before sampling.
 *
 * @group Enums
 */
type NoiseWarp = 'none' | 'opensimplex2' | 'gradient';

/**
 * Options for `noise.noise2`, `noise.noise3`, and `noise.fill2`; every
 * field is optional and omitted fields take their documented default.
 *
 * @example
 * ```js
 * // 129x129 island heightmap: simplex fBm at 0.01 frequency
 * const heights = new Float32Array(129 * 129);
 * efx.noise.fill2(heights, 129, 129, {
 *   seed: 7, type: 'opensimplex2', frequency: 0.01, octaves: 5,
 * });
 * ```
 * @hidden
 * @inline
 */
interface NoiseOptions {
  /** Seed selecting an independent value channel (integer `0..4294967295`; default `0`). */
  seed?: number;
  /** Noise algorithm (default `'opensimplex2'`). */
  type?: NoiseType;
  /** Coordinate scale in cycles per world unit (positive; default `1`). */
  frequency?: number;
  /** Stacked fBm octaves for values `> 1` (integer `1..16`; default `1`). */
  octaves?: number;
  /** Frequency multiplier between octaves (positive; default `2`). */
  lacunarity?: number;
  /** Amplitude falloff between octaves in `(0, 1]` (default `0.5`). */
  gain?: number;
  /** Domain warp applied before sampling (default `'none'`). */
  warp?: NoiseWarp;
}

/**
 * Options for `noise.imageData`: the shared noise options plus the raw
 * value range mapped onto the grayscale byte range, and an alpha-channel
 * mode.
 *
 * @hidden
 * @inline
 */
interface NoiseImageDataOptions extends NoiseOptions {
  /**
   * Raw value range `[lo, hi]` mapped linearly onto `[0, 255]` grayscale
   * and clamped at both ends (default `[-1, 1]`). Cellular noise uses the
   * engine's centered distance convention (approximately `[-1, 0.5]`), so
   * pass a matching domain for a full-contrast image.
   */
  domain?: [number, number];
  /**
   * Write the normalized noise into the alpha channel instead of the RGB
   * channels (default `false`). With `alpha: true` every pixel is white
   * (`R = G = B = 255`) and the alpha byte is the same normalized value the
   * grayscale mode would have produced — a white texture whose opacity
   * follows the noise, ready for a draw-time tint (soft particles, glow and
   * fog sprites).
   */
  alpha?: boolean;
}

/**
 * Deterministic procedural noise. Pure functions of a seed, coordinates,
 * and options: no generator objects, no state, and bit-identical values on
 * every target platform. Values pass through raw per type — approximately
 * `[-1, 1]` for `'opensimplex2'`, `'opensimplex2s'`, `'perlin'`,
 * `'valuecubic'`, and `'value'`; `'cellular'` is the nearest-feature
 * distance in the engine's centered convention (approximately
 * `[-1, 0.5]`).
 *
 * @example
 * ```js
 * // terrain heights from fBm simplex, plus a matching grayscale minimap
 * const heights = new Float32Array(129 * 129);
 * const opts = { seed: 7, frequency: 0.01, octaves: 5 };
 * efx.noise.fill2(heights, 129, 129, opts);
 * const minimap = efx.graphics.createTexture(
 *   efx.noise.imageData(129, 129, opts));
 * ```
 *
 * @group Noise
 */
interface EfxNoise {
  /**
   * Sample 2D noise at a point.
   *
   * @param x - X coordinate in world units.
   * @param y - Y coordinate in world units.
   * @param opts - Optional seed, algorithm, fractal, and warp options.
   * @returns The raw generator value in the type's documented range.
   */
  noise2(x: number, y: number, opts?: NoiseOptions): number;
  /**
   * Sample 3D noise at a point (same options and ranges as `noise2`).
   *
   * @param x - X coordinate in world units.
   * @param y - Y coordinate in world units.
   * @param z - Z coordinate in world units.
   * @param opts - Optional seed, algorithm, fractal, and warp options.
   * @returns The raw generator value in the type's documented range.
   */
  noise3(x: number, y: number, z: number, opts?: NoiseOptions): number;
  /**
   * Fill a buffer with a 2D noise grid in one call: value `(col, row)`
   * lands at `buf[row * w + col]` and equals `noise2(col, row, opts)`.
   * Octave stacking and warping happen inside the engine.
   *
   * @param buf - Destination `Float32Array` with at least `w*h` elements.
   * @param w - Grid width (positive integer).
   * @param h - Grid height (positive integer).
   * @param opts - Optional seed, algorithm, fractal, and warp options.
   */
  fill2(buf: Float32Array, w: number, h: number, opts?: NoiseOptions): void;
  /**
    * Build a `w*h` noise `ImageData` in one call: the raw values are mapped
    * linearly from `domain` onto `[0, 255]` (clamped) into grayscale RGB, or
    * into the alpha channel with white RGB when `alpha: true`. Pure JS over
    * `fill2` and `createImageData`.
    *
    * @param w - Image width in pixels (positive integer).
    * @param h - Image height in pixels (positive integer).
    * @param opts - Noise options plus the `domain` mapping and `alpha` mode.
    * @returns The new ImageData; upload it with `graphics.createTexture`.
    */
  imageData(w: number, h: number, opts?: NoiseImageDataOptions): EfxImageData;
}

// ---------------------------------------------------------------------------
// CommonJS module authoring facilities
// ---------------------------------------------------------------------------
//
// Every script file under the resource root is a module; `require`/`module`/
// `exports` exist only inside a module's own scope (never on `efx` and never as
// true globals), and `require` loads synchronously from the resource root.
// TypeScript authors normally write `import`/`export` and let `tsc`
// (`module: commonjs`) emit the `require` form.

/**
 * One entry of `require.cache`.
 *
 * @hidden
 */
interface EfxModuleCacheEntry {
  /** Root-relative resolved module path. */
  id: string;
  /** The module's `exports` value. */
  exports: unknown;
  /** `true` once the module body has finished evaluating. */
  loaded: boolean;
}

/**
 * The module-scoped `require` function. It resolves relative (`./`, `../`) or
 * root-relative specifiers and loads synchronously.
 *
 * @example
 * ```js
 * const palette = require('./lib/palette.js'); // relative module
 * const orbit = require('./lib/orbit');        // no extension -> .js fallback
 * const scene = require('./data/scene.json');  // JSON module -> parsed value
 * ```
 * @hidden
 */
interface EfxRequire {
  /**
   * Load a module and return its exports.
   *
   * @param specifier - Relative (`./`, `../`) or root-relative module path.
   * @returns The module's `module.exports` value.
   */
  (specifier: string): unknown;
  /**
   * Resolve a specifier to its canonical module path.
   *
   * @param specifier - Specifier to resolve.
   * @returns The root-relative resolved module path.
   */
  resolve(specifier: string): string;
  /** Modules cached by resolved path. */
  readonly cache: Record<string, EfxModuleCacheEntry>;
}

/**
 * The module-scoped `module` object.
 *
 * @hidden
 */
interface EfxModule {
  /** The value `require` returns for this module. */
  exports: unknown;
  /** Root-relative resolved module path. */
  id: string;
  /** `true` once the module body has finished evaluating. */
  loaded: boolean;
}

/** @hidden */
declare const require: EfxRequire;
/** @hidden */
declare const module: EfxModule;
/** @hidden */
declare const exports: Record<string, unknown>;
/** @hidden */
declare const __filename: string;
/** @hidden */
declare const __dirname: string;
