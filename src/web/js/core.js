/* eslint-disable */
// Native-JS runtime glue (f2b, ADR 0022): loads <root>/main.js with the
// host JS engine, exposes the same `efx` namespace contract as the desktop
// quickjs binding, and mirrors the desktop error/exit-code contract.
// Only hoisted function declarations live at top level: on synchronous
// (Node) builds the postRun boot fires before this file's statements run.

function __efxState() {
    var st = globalThis['__efx_state'];
    if (!st) {
        st = { api: null, quitSentinel: null, updateHooks: [], renderHooks: [], started: false,
               keyboardDown: [], keyboardUp: [], keyboardChar: [],
               mouseDown: [], mouseUp: [], mouseMove: [], mouseWheel: [],
               gamepadConnect: [], gamepadDisconnect: [] };
        globalThis['__efx_state'] = st;
    }
    return st;
}

function __efxExitCode() {
    return Module['_efx_bridge_exit_code']();
}

function __efxSyncExit() {
    Module['efxExitCode'] = __efxExitCode();
}

function __efxMarkEnded() {
    Module['efxRunEnded'] = true;
}

function __efxCStr(v) {
    try {
        return String(v);
    } catch (e) {
        return null;
    }
}

/* allocate a NUL-terminated UTF-8 copy of a JS string in wasm memory */
function __efxAllocCStr(s) {
    var len = lengthBytesUTF8(s) + 1;
    var ptr = Module['_malloc'](len);
    stringToUTF8(s, ptr, len);
    return ptr;
}

function __efxFiniteNumber(v, what) {
    if (typeof v !== 'number' || !isFinite(v)) {
        throw new TypeError(what + ' must be a finite number');
    }
    return v;
}

function __efxReportError(e) {
    var msg = (e && typeof e.message === 'string') ? e.message : null;
    var printed = null;
    if (msg !== null) {
        printed = msg;
    } else {
        printed = __efxCStr(e);
    }
    console.error('uncaught exception: ' + (printed === null ? '<unprintable throw value>' : printed));
    if (e && e.stack) {
        console.error(String(e.stack));
    }
}

function __efxNumber(v, typeMsg) {
    try {
        return Number(v);
    } catch (e) {
        throw new TypeError(typeMsg);
    }
}

function __efxFinite(v, typeMsg) {
    var d = __efxNumber(v, typeMsg);
    if (!isFinite(d)) {
        throw new TypeError(typeMsg);
    }
    return d;
}

/* throw for a non-zero bridge return code. `codes` maps each code the call
   site handles to [ErrorClass, message], or to `true` for the shared render
   message; any other code throws Error('<where> failed') */
function __efxRc(rc, where, codes) {
    if (rc === 0) {
        return;
    }
    var e = codes[rc];
    if (e === true) {
        e = {
            1: [RangeError, 'display list budget exceeded'],
            4: [Error, 'no render surface (draw calls need a window)'],
            9: [TypeError, 'cannot sample the render target being drawn into'],
        }[rc];
    }
    if (!e) {
        e = [Error, where + ' failed'];
    }
    throw new e[0](e[1]);
}

/* validate a sourceRect against a sample source's size -> [x, y, w, h] */
function __efxSourceRect(tex, v) {
    if (!__efxIsObject(v)) {
        throw new TypeError('sourceRect must be an object');
    }
    var keys = ['x', 'y', 'w', 'h'];
    var src = [0, 0, 0, 0];
    for (var j = 0; j < 4; j++) {
        src[j] = __efxFinite(v[keys[j]], 'sourceRect fields must be finite numbers');
    }
    if (src[2] <= 0 || src[3] <= 0) {
        throw new RangeError('sourceRect extent must be > 0');
    }
    if (src[0] < 0 || src[1] < 0 ||
        src[0] + src[2] > tex.w || src[1] + src[3] > tex.h) {
        throw new RangeError('sourceRect outside texture bounds');
    }
    return src;
}

function __efxFloatArray(v, n) {
    var i, out;
    if (v instanceof Uint8Array) {
        if (v.length !== n) {
            throw new RangeError('wrong buffer length');
        }
        out = new Array(n);
        for (i = 0; i < n; i++) {
            out[i] = v[i];
        }
        return out;
    }
    if (Array.isArray(v)) {
        if (v.length !== n) {
            throw new RangeError('wrong array length');
        }
        out = new Array(n);
        for (i = 0; i < n; i++) {
            var d;
            try {
                d = Number(v[i]);
            } catch (e) {
                throw new RangeError('array elements must be finite numbers');
            }
            if (!isFinite(d)) {
                throw new RangeError('array elements must be finite numbers');
            }
            out[i] = d;
        }
        return out;
    }
    throw new TypeError('expected an array');
}

/* Color value acceptance (script-api-ergonomics): 3-component [r, g, b]
   arrays are accepted wherever a Color is expected, treated as opaque.
   Mirrors the shared prelude's __efxColor for the host-glue call sites. */
function __efxColor(v) {
    if (Array.isArray(v) && v.length === 3) {
        var c = __efxFloatArray(v, 3);
        return [c[0], c[1], c[2], 1];
    }
    return __efxFloatArray(v, 4);
}

function __efxIsObject(v) {
    return v !== null && (typeof v === 'object' || typeof v === 'function');
}

function __efxMods(mask) {
    var out = [];
    if (mask & 1) { out.push('shift'); }
    if (mask & 2) { out.push('ctrl'); }
    if (mask & 4) { out.push('alt'); }
    if (mask & 8) { out.push('super'); }
    return out;
}

/* invoke an input callback list with one plain event object; mirrors the
   lifecycle dispatch's error/quit contract (0 ok, 1 quit, 2 error) */
function __efxCallHooks(st, hooks, ev) {
    for (var i = 0; i < hooks.length; i++) {
        var entry = hooks[i];
        if (!entry.active) {
            continue;
        }
        try {
            entry.fn(ev);
        } catch (e) {
            if (st.quitSentinel !== null && e === st.quitSentinel) {
                return 1;
            }
            Module['_efx_bridge_set_error']();
            __efxReportError(e);
            __efxSyncExit();
            return 2;
        }
    }
    return 0;
}

/* F13: the gamepad pad view — a plain JS object whose methods call the C core
   (one source shared with the desktop binding) */
function __efxGamepadView(slot) {
    var bridge = Module;
    function buttonId(name) {
        if (typeof name !== 'string') {
            throw new TypeError('gamepad button query requires a button name');
        }
        var p = __efxAllocCStr(name);
        var id = bridge['_efx_input_gamepad_button_id'](p);
        bridge['_free'](p);
        if (id < 0) {
            throw new TypeError('unknown gamepad button');
        }
        return id;
    }
    function axisId(name) {
        if (typeof name !== 'string') {
            throw new TypeError('gamepad axis query requires an axis name');
        }
        var p = __efxAllocCStr(name);
        var id = bridge['_efx_input_gamepad_axis_id'](p);
        bridge['_free'](p);
        if (id < 0) {
            throw new TypeError('unknown gamepad axis');
        }
        return id;
    }
    return {
        index: slot,
        connected: !!bridge['_efx_input_gamepad_connected'](slot),
        name: UTF8ToString(bridge['_efx_bridge_gamepad_name'](slot)),
        mapped: !!bridge['_efx_input_gamepad_mapped'](slot),
        isDown: function (b) {
            return !!bridge['_efx_input_gamepad_button_is_down'](slot, buttonId(b));
        },
        isPressed: function (b) {
            return !!bridge['_efx_input_gamepad_button_is_pressed'](slot, buttonId(b));
        },
        isReleased: function (b) {
            return !!bridge['_efx_input_gamepad_button_is_released'](slot, buttonId(b));
        },
        axis: function (a) {
            return bridge['_efx_input_gamepad_axis'](slot, axisId(a));
        },
        rawButton: function (i) {
            if (typeof i !== 'number') {
                throw new TypeError('gamepad raw query requires an index');
            }
            return bridge['_efx_input_gamepad_raw_button'](slot, i | 0);
        },
        rawAxis: function (i) {
            if (typeof i !== 'number') {
                throw new TypeError('gamepad raw query requires an index');
            }
            return bridge['_efx_input_gamepad_raw_axis'](slot, i | 0);
        },
    };
}

/* one persistent 80-byte wasm scratch: per-draw uniforms (16 + 4 floats) and
   the batched input reads (10 doubles) */
function __efxScratch() {
    var st = __efxState();
    if (!st.scratch) {
        st.scratch = Module['_malloc'](128);
    }
    return st.scratch;
}

/* F9: drain the frame's staged input events into the registered callbacks,
   in arrival order, before the update hooks run (ADR 0036) */
function __efxDispatchInput(st) {
    var bridge = Module;
    var n = bridge['_efx_input_event_count']();
    var buf = __efxScratch();
    for (var i = 0; i < n; i++) {
        /* type, key, button, repeat, mods, codepoint, x, y, dx, dy */
        bridge['_efx_bridge_input_event'](i, buf);
        var e = Array.prototype.slice.call(HEAPF64, buf >> 3, (buf >> 3) + 10);
        var type = e[0];
        var hooks = null;
        var ev = null;
        if (type === 0) {
            hooks = st.keyboardDown;
            ev = {
                key: UTF8ToString(bridge['_efx_input_key_name'](e[1])),
                repeat: !!e[3],
                mods: __efxMods(e[4]),
            };
        } else if (type === 1) {
            hooks = st.keyboardUp;
            ev = {
                key: UTF8ToString(bridge['_efx_input_key_name'](e[1])),
                mods: __efxMods(e[4]),
            };
        } else if (type === 2) {
            hooks = st.keyboardChar;
            ev = { char: String.fromCodePoint(e[5]) };
        } else if (type === 3 || type === 4) {
            hooks = type === 3 ? st.mouseDown : st.mouseUp;
            ev = {
                button: UTF8ToString(bridge['_efx_input_button_name'](e[2])),
                x: e[6],
                y: e[7],
                mods: __efxMods(e[4]),
            };
        } else if (type === 5) {
            hooks = st.mouseMove;
            ev = { x: e[6], y: e[7], dx: e[8], dy: e[9] };
        } else if (type === 6) {
            hooks = st.mouseWheel;
            ev = { dx: e[8], dy: e[9] };
        }
        if (hooks === null) {
            continue;
        }
        var rc = __efxCallHooks(st, hooks, ev);
        if (rc !== 0) {
            bridge['_efx_input_clear_events']();
            return rc;
        }
    }
    bridge['_efx_input_clear_events']();

    /* F13: gamepad connect/disconnect callbacks fire with the pad view */
    var cn = bridge['_efx_input_gamepad_connect_count']();
    for (var c = 0; c < cn; c++) {
        var slot = bridge['_efx_input_gamepad_connect_at'](c);
        var rcc = __efxCallHooks(st, st.gamepadConnect, __efxGamepadView(slot));
        if (rcc !== 0) {
            return rcc;
        }
    }
    var dn = bridge['_efx_input_gamepad_disconnect_count']();
    for (var d = 0; d < dn; d++) {
        var dslot = bridge['_efx_input_gamepad_disconnect_at'](d);
        var rcd = __efxCallHooks(st, st.gamepadDisconnect, __efxGamepadView(dslot));
        if (rcd !== 0) {
            return rcd;
        }
    }
    return 0;
}

function __efxEnsureApi() {
    var st = __efxState();
    if (st.api) {
        return st;
    }
    var bridge = Module;
    /* one known-field check for every option bag: unknown keys throw a
     * TypeError naming the field. `where` names the bag (may be empty),
     * `useKeys` selects Object.keys instead of getOwnPropertyNames, and
     * `noName` reproduces the two legacy messages that omit the field. */
    function __efxCheckKnown(obj, known, where, useKeys, noName) {
        var names = useKeys ? Object.keys(obj) : Object.getOwnPropertyNames(obj);
        for (var i = 0; i < names.length; i++) {
            var k = names[i];
            var ok = (known instanceof Array) ? known.indexOf(k) >= 0 : known[k];
            if (!ok) {
                if (noName) {
                    throw new TypeError('unknown ' + (where ? where + ' option' : 'option'));
                }
                var prefix = where ? where + ' option ' : 'option ';
                throw new TypeError('unknown ' + prefix + "'" + k + "'");
            }
        }
    }

    st.dispatch = function (which, dt) {
        /* F9: input callbacks fire before the update hooks each frame */
        if (which) {
            var irc = __efxDispatchInput(st);
            if (irc !== 0) {
                return irc;
            }
        }
        var hooks = which ? st.updateHooks : st.renderHooks;
        for (var i = 0; i < hooks.length; i++) {
            var entry = hooks[i];
            if (!entry.active) {
                continue;
            }
            try {
                if (which) {
                    entry.fn(dt);
                } else {
                    entry.fn();
                }
            } catch (e) {
                if (st.quitSentinel !== null && e === st.quitSentinel) {
                    return 1;
                }
                bridge['_efx_bridge_set_error']();
                __efxReportError(e);
                __efxSyncExit();
                return 2;
            }
        }
        return 0;
    };
    globalThis['__efxDispatchHook'] = st.dispatch;

    // explicit hook registration (ADR 0016): entries are marked inactive on
    // unsubscribe instead of spliced, so a hook may unsubscribe itself while
    // it is running (desktop parity)
    function makeRegister(which) {
        return function (fn) {
            if (typeof fn !== 'function') {
                throw new TypeError('hook must be a function');
            }
            var entry = { fn: fn, active: true };
            (which ? st.updateHooks : st.renderHooks).push(entry);
            return function () {
                entry.active = false;
            };
        };
    }

    /* one factory for the native-backed resource wrappers. It owns the
     * `__alive` flag, the idempotent `destroy()` guard and the liveness check
     * shared by guarded accessors and methods. `init` seeds the instance
     * fields (run with `__alive` already true); `destroy` is the release body
     * the factory calls once, after `check`; each `getters`/`methods` entry is
     * a function wrapped with the liveness guard, or `{ raw: true, ... }` for
     * the few Audio members that tolerate a dead handle. `typeMsg`/`deadMsg`
     * preserve each class's exact wording. */
    function __efxResourceClass(name, spec) {
        function Ctor() {
            this.__alive = true;
            if (spec.init) {
                spec.init.apply(this, arguments);
            }
        }
        Object.defineProperty(Ctor, 'name', { value: name });
        function live(v) {
            if (!(v instanceof Ctor)) {
                throw new TypeError(spec.typeMsg);
            }
            if (!v.__alive) {
                throw new TypeError(spec.deadMsg || 'using a destroyed resource');
            }
            return v;
        }
        Ctor.__live = live;
        var proto = Ctor.prototype;
        proto.destroy = function () {
            if (!(this instanceof Ctor)) {
                throw new TypeError(spec.notObjectMsg || 'not a resource object');
            }
            if (!this.__alive) {
                return;
            }
            if (spec.check) {
                spec.check.call(this);
            }
            this.__alive = false;
            spec.destroy.call(this);
        };
        var k;
        if (spec.methods) {
            for (k in spec.methods) {
                if (Object.prototype.hasOwnProperty.call(spec.methods, k)) {
                    (function (m) {
                        var d = spec.methods[m];
                        if (d && d.raw) {
                            proto[m] = d.fn;
                        } else {
                            proto[m] = function () {
                                return d.apply(live(this), arguments);
                            };
                        }
                    })(k);
                }
            }
        }
        if (spec.getters) {
            for (k in spec.getters) {
                if (Object.prototype.hasOwnProperty.call(spec.getters, k)) {
                    (function (g) {
                        var d = spec.getters[g];
                        var acc = {};
                        if (d.get) {
                            acc.get = d.raw ? d.get : function () {
                                return d.get.call(live(this));
                            };
                        }
                        if (d.set) {
                            acc.set = d.raw ? d.set : function (v) {
                                return d.set.call(live(this), v);
                            };
                        }
                        /* configurable: the shared prelude may wrap an
                         * accessor (ADR 0049, e.g. ParticleSystem
                         * speedScale writes reaching the option snapshot) */
                        acc.configurable = true;
                        Object.defineProperty(proto, g, acc);
                    })(k);
                }
            }
        }
        return Ctor;
    }

    var EfxImageData = __efxResourceClass('EfxImageData', {
        typeMsg: 'expected an ImageData',
        init: function (id) {
            this.__id = id;
        },
        destroy: function () {
            bridge['_efx_bridge_imagedata_destroy'](this.__id);
        },
        getters: {
            width: {
                get: function () {
                    return bridge['_efx_bridge_imagedata_width'](this.__id);
                },
            },
            height: {
                get: function () {
                    return bridge['_efx_bridge_imagedata_height'](this.__id);
                },
            },
        },
    });

    var EfxTexture = __efxResourceClass('EfxTexture', {
        typeMsg: 'expected a Texture',
        init: function (handle, permanent) {
            this.__handle = handle;
            this.__permanent = !!permanent;
        },
        /* engine-owned textures (the white texture) refuse destruction */
        check: function () {
            if (this.__permanent) {
                throw new TypeError('cannot destroy an engine-owned texture');
            }
        },
        destroy: function () {
            bridge['_efx_bridge_texture_destroy'](this.__handle);
        },
        methods: {
            /* dynamic textures only; hot draw-adjacent path — validation
               mirrors the desktop native (ADR 0049). Non-raw method: the
               factory wraps it with the liveness guard. */
            update: function (imageData, x, y, opts) {
                if (!(imageData instanceof EfxImageData)) {
                    throw new TypeError('expected an ImageData');
                }
                if (arguments.length >= 2) {
                    if (arguments.length < 3 || typeof x !== 'number' ||
                        !isFinite(x) || typeof y !== 'number' || !isFinite(y)) {
                        throw new TypeError(
                            'update x and y must be finite numbers');
                    }
                    if (x !== Math.floor(x) || y !== Math.floor(y)) {
                        throw new RangeError('update x and y must be integers');
                    }
                    var sx = 0, sy = 0;
                    var sw = imageData.width, sh = imageData.height;
                    if (opts !== undefined) {
                        if (!__efxIsObject(opts)) {
                            throw new TypeError(
                                'update options must be an object');
                        }
                        __efxCheckKnown(opts, ['sourceRect'], 'update');
                        var sr = opts['sourceRect'];
                        if (sr !== undefined) {
                            if (!__efxIsObject(sr)) {
                                throw new TypeError(
                                    'sourceRect must be an object');
                            }
                            var keys = ['x', 'y', 'w', 'h'];
                            var vals = [0, 0, 0, 0];
                            for (var j = 0; j < 4; j++) {
                                var v = sr[keys[j]];
                                if (typeof v !== 'number' || !isFinite(v)) {
                                    throw new TypeError(
                                        'sourceRect fields must be finite numbers');
                                }
                                if (v !== Math.floor(v)) {
                                    throw new RangeError(
                                        'sourceRect fields must be integers');
                                }
                                vals[j] = v;
                            }
                            if (vals[2] <= 0 || vals[3] <= 0) {
                                throw new RangeError(
                                    'sourceRect extent must be > 0');
                            }
                            if (vals[0] < 0 || vals[1] < 0 ||
                                vals[0] + vals[2] > sw ||
                                vals[1] + vals[3] > sh) {
                                throw new RangeError(
                                    'sourceRect outside image bounds');
                            }
                            sx = vals[0];
                            sy = vals[1];
                            sw = vals[2];
                            sh = vals[3];
                        }
                    }
                    var rrc = bridge['_efx_bridge_texture_update_region'](
                        this.__handle, imageData.__id, x, y, sx, sy, sw, sh);
                    if (rrc === 0) {
                        return;
                    }
                    if (rrc === 1) {
                        throw new TypeError(
                            'update requires a texture created with dynamic: true');
                    }
                    if (rrc === 4) {
                        throw new TypeError('using a destroyed resource');
                    }
                    if (rrc === 5) {
                        throw new TypeError(
                            'update ImageData format must match the texture');
                    }
                    if (rrc === 6) {
                        throw new RangeError(
                            'update region outside texture bounds');
                    }
                    throw new Error('texture update failed');
                }
                var rc = bridge['_efx_bridge_texture_update'](
                    this.__handle, imageData.__id);
                if (rc === 0) {
                    return;
                }
                if (rc === 3) {
                    throw new TypeError(
                        'update ImageData size must match the texture');
                }
                if (rc === 4) {
                    throw new TypeError('using a destroyed resource');
                }
                if (rc === 5) {
                    throw new TypeError(
                        'update ImageData format must match the texture');
                }
                throw new TypeError(
                    'update requires a texture created with dynamic: true');
            },
        },
        getters: {
            width: {
                get: function () {
                    return bridge['_efx_bridge_texture_width'](this.__handle);
                },
            },
            height: {
                get: function () {
                    return bridge['_efx_bridge_texture_height'](this.__handle);
                },
            },
        },
    });

    /* F5a: a render target is a native-backed class like Texture —
       deterministic destroy, GC-reachable via JS, read-only size */
    var EfxRenderTarget = __efxResourceClass('EfxRenderTarget', {
        typeMsg: 'expected a RenderTarget',
        init: function (handle) {
            this.__handle = handle;
        },
        destroy: function () {
            bridge['_efx_bridge_target_destroy'](this.__handle);
        },
        getters: {
            width: {
                get: function () {
                    return bridge['_efx_bridge_target_width'](this.__handle);
                },
            },
            height: {
                get: function () {
                    return bridge['_efx_bridge_target_height'](this.__handle);
                },
            },
        },
    });

    var EfxMeshData = __efxResourceClass('EfxMeshData', {
        typeMsg: 'expected a MeshData',
        init: function (id) {
            this.__id = id;
        },
        destroy: function () {
            bridge['_efx_bridge_meshdata_destroy'](this.__id);
        },
        getters: {
            surfaceCount: {
                get: function () {
                    return bridge['_efx_bridge_meshdata_surface_count'](this.__id);
                },
            },
        },
    });

    function __efxGltfError(code) {
        var msgs = {
            1: 'invalid or malformed glTF asset',
            2: 'glTF asset requires an unsupported extension',
            3: 'glTF mesh selection matched no mesh',
            4: 'glTF mesh exceeds the surface count limit',
            5: 'glTF image decode failed',
            6: 'out of memory',
            7: 'glTF resource could not be read',
        };
        throw new Error(msgs[-code] || 'glTF import failed');
    }

    function __efxNameList(countFn, nameFn, id) {
        var n = countFn(id);
        if (n < 0) {
            throw new TypeError('using a destroyed resource');
        }
        var out = new Array(n);
        for (var i = 0; i < n; i++) {
            var p = nameFn(id, i);
            out[i] = p ? UTF8ToString(p) : '';
        }
        return out;
    }

    var EfxAnimationLibrary = __efxResourceClass('EfxAnimationLibrary', {
        typeMsg: 'expected an AnimationLibrary',
        init: function (id) {
            this.__id = id;
        },
        destroy: function () {
            bridge['_efx_bridge_library_destroy'](this.__id);
        },
        getters: {
            clipNames: {
                get: function () {
                    return __efxNameList(
                        bridge['_efx_bridge_library_clip_count'],
                        bridge['_efx_bridge_library_clip_name'], this.__id);
                },
            },
            clipInfo: {
                get: function () {
                    var n = bridge['_efx_bridge_library_clip_count'](this.__id);
                    if (n < 0) {
                        throw new TypeError('using a destroyed resource');
                    }
                    var out = new Array(n);
                    for (var i = 0; i < n; i++) {
                        var p = bridge['_efx_bridge_library_clip_name'](
                            this.__id, i);
                        out[i] = {
                            name: p ? UTF8ToString(p) : '',
                            duration: bridge[
                                '_efx_bridge_library_clip_duration'](
                                    this.__id, i),
                            trackCount: bridge[
                                '_efx_bridge_library_clip_track_count'](
                                    this.__id, i),
                        };
                    }
                    return out;
                },
            },
        },
    });

    var EfxGltfDocument = __efxResourceClass('EfxGltfDocument', {
        typeMsg: 'expected a GltfDocument',
        init: function (id) {
            this.__id = id;
        },
        destroy: function () {
            bridge['_efx_bridge_gltf_destroy'](this.__id);
        },
        getters: {
            meshNames: {
                get: function () {
                    return __efxNameList(
                        bridge['_efx_bridge_gltf_mesh_count'],
                        bridge['_efx_bridge_gltf_mesh_name'], this.__id);
                },
            },
            animationNames: {
                get: function () {
                    return __efxNameList(
                        bridge['_efx_bridge_gltf_animation_count'],
                        bridge['_efx_bridge_gltf_animation_name'], this.__id);
                },
            },
        },
        methods: {
            createMeshData: function (opts) {
                var hasMesh = 0, isName = 0, index = 0, name = 0;
                if (opts !== undefined && opts !== null) {
                    if (!__efxIsObject(opts)) {
                        throw new TypeError(
                            'createMeshData options must be an object');
                    }
                    __efxCheckKnown(opts, { mesh: 1 }, 'createMeshData');
                    var mv = opts['mesh'];
                    if (mv !== undefined) {
                        hasMesh = 1;
                        if (typeof mv === 'string') {
                            isName = 1;
                            name = __efxAllocCStr(mv);
                        } else if (typeof mv === 'number' && isFinite(mv) &&
                                   mv === Math.floor(mv) && mv >= 0) {
                            index = mv | 0;
                        } else {
                            throw new TypeError(
                                'mesh must be a non-negative integer or a name');
                        }
                    }
                }
                var id = bridge['_efx_bridge_gltf_create_meshdata'](
                    this.__id, hasMesh, isName, index, name);
                if (name) {
                    bridge['_free'](name);
                }
                if (id < 0) {
                    __efxGltfError(id);
                }
                if (!id) {
                    throw new Error('out of memory');
                }
                return new EfxMeshData(id);
            },
            createAnimationLibrary: function () {
                var id = bridge['_efx_bridge_gltf_create_library'](this.__id);
                if (id < 0) {
                    __efxGltfError(id);
                }
                if (!id) {
                    throw new Error('out of memory');
                }
                return new EfxAnimationLibrary(id);
            },
        },
    });

    var EfxMesh = __efxResourceClass('EfxMesh', {
        typeMsg: 'expected a Mesh',
        init: function (handle) {
            this.__handle = handle;
        },
        destroy: function () {
            bridge['_efx_bridge_mesh_destroy'](this.__handle);
        },
        getters: {
            surfaceCount: {
                get: function () {
                    return bridge['_efx_bridge_mesh_surface_count'](this.__handle);
                },
            },
            jointCount: {
                get: function () {
                    var n = bridge['_efx_bridge_mesh_joint_count'](this.__handle);
                    if (n < 0) {
                        throw new TypeError('expected a live Mesh');
                    }
                    return n;
                },
            },
            jointNames: {
                get: function () {
                    return __efxNameList(
                        bridge['_efx_bridge_mesh_joint_count'],
                        bridge['_efx_bridge_mesh_joint_name'], this.__handle);
                },
            },
            animationLibraryNames: {
                get: function () {
                    return __efxNameList(
                        bridge['_efx_bridge_mesh_library_count'],
                        bridge['_efx_bridge_mesh_library_name'], this.__handle);
                },
            },
            bounds: {
                get: function () {
                    var buf = bridge['_malloc'](6 * 4);
                    var rc = bridge['_efx_bridge_mesh_bounds'](this.__handle, buf);
                    if (!rc) {
                        bridge['_free'](buf);
                        throw new TypeError('expected a Mesh');
                    }
                    var base = buf >> 2;
                    var out = {
                        min: [HEAPF32[base], HEAPF32[base + 1], HEAPF32[base + 2]],
                        max: [HEAPF32[base + 3], HEAPF32[base + 4],
                              HEAPF32[base + 5]],
                    };
                    bridge['_free'](buf);
                    out.center = [(out.min[0] + out.max[0]) * 0.5,
                                  (out.min[1] + out.max[1]) * 0.5,
                                  (out.min[2] + out.max[2]) * 0.5];
                    var dx = out.max[0] - out.min[0];
                    var dy = out.max[1] - out.min[1];
                    var dz = out.max[2] - out.min[2];
                    var d2 = (dx > 0 ? dx * dx : 0) + (dy > 0 ? dy * dy : 0) +
                             (dz > 0 ? dz * dz : 0);
                    out.radius = d2 > 0 ? Math.sqrt(d2) * 0.5 : 0;
                    return out;
                },
            },
        },
        methods: {
            pose: function (pose) {
                if (arguments.length < 1) {
                    throw new TypeError('pose requires a pose');
                }
                var m = this;
                if (!bridge['_efx_bridge_mesh_skinned'](m.__handle)) {
                    throw new TypeError('pose requires a Mesh with a rig');
                }
                var list;
                if (Array.isArray(pose)) {
                    list = pose;
                } else if (__efxIsObject(pose)) {
                    list = [pose];
                } else {
                    throw new TypeError('pose must be a sample or an array of samples');
                }
                var wire = new Float32Array(list.length * 3);
                for (var i = 0; i < list.length; i++) {
                    var s = list[i];
                    if (!__efxIsObject(s)) {
                        throw new TypeError('pose samples must be objects');
                    }
                    var sk = { clip: 1, time: 1, weight: 1 };
                    __efxCheckKnown(s, sk, 'pose sample');
                    var cv = s['clip'];
                    if (cv === undefined) {
                        throw new TypeError('pose sample requires clip');
                    }
                    var clipIndex;
                    if (typeof cv === 'string') {
                        var namePtr = __efxAllocCStr(cv);
                        clipIndex = bridge['_efx_bridge_resolve_clip'](
                            m.__handle, namePtr);
                        bridge['_free'](namePtr);
                        if (clipIndex < 0) {
                            throw new Error('unknown clip name');
                        }
                    } else if (typeof cv === 'number' && isFinite(cv) &&
                               cv === Math.floor(cv) && cv >= 0) {
                        clipIndex = bridge['_efx_bridge_default_clip_at'](
                            m.__handle, cv | 0);
                        if (clipIndex < 0) {
                            throw new RangeError('clip index out of range');
                        }
                    } else {
                        throw new TypeError('clip must be a name or index');
                    }
                    var tv = s['time'];
                    if (typeof tv !== 'number') {
                        throw new TypeError('pose sample requires a numeric time');
                    }
                    if (!isFinite(tv)) {
                        throw new RangeError('time must be finite');
                    }
                    var wv = 1;
                    if (s['weight'] !== undefined) {
                        if (typeof s['weight'] !== 'number') {
                            throw new TypeError('weight must be a number');
                        }
                        if (!isFinite(s['weight']) || s['weight'] < 0) {
                            throw new RangeError('weight must be finite and >= 0');
                        }
                        wv = s['weight'];
                    }
                    wire[i * 3] = clipIndex;
                    wire[i * 3 + 1] = tv;
                    wire[i * 3 + 2] = wv;
                }
                var ptr = list.length ? mallocCopyF32(wire) : 0;
                var rc = bridge['_efx_bridge_pose_mesh'](m.__handle, ptr, list.length);
                if (ptr) {
                    bridge['_free'](ptr);
                }
                __efxRc(rc, 'pose', {
                    2: [TypeError, 'pose requires a Mesh with a rig'],
                    6: [RangeError, 'clip index out of range'],
                });
            },
            setAnimationLibrary: function (lib, name) {
                if (arguments.length < 1) {
                    throw new TypeError(
                        'setAnimationLibrary requires a library');
                }
                var l = liveAnimationLibrary(lib);
                if (name === undefined || name === null) {
                    name = '';
                }
                if (typeof name !== 'string') {
                    throw new TypeError('library name must be a string');
                }
                if (name.indexOf('/') >= 0) {
                    throw new TypeError("library name must not contain '/'");
                }
                var ptr = __efxAllocCStr(name);
                var rc = bridge['_efx_bridge_mesh_set_library'](
                    this.__handle, l.__id, ptr);
                bridge['_free'](ptr);
                __efxRc(rc, 'setAnimationLibrary', {
                    2: [TypeError,
                        'setAnimationLibrary requires a Mesh with a rig'],
                    5: [Error, 'out of memory'],
                    12: [TypeError, 'invalid animation library slot'],
                });
            },
            removeAnimationLibrary: function (name) {
                if (name === undefined || name === null) {
                    name = '';
                }
                if (typeof name !== 'string') {
                    throw new TypeError('library name must be a string');
                }
                if (name.indexOf('/') >= 0) {
                    throw new TypeError("library name must not contain '/'");
                }
                var ptr = __efxAllocCStr(name);
                var rc = bridge['_efx_bridge_mesh_remove_library'](
                    this.__handle, ptr);
                bridge['_free'](ptr);
                __efxRc(rc, 'removeAnimationLibrary', {
                    2: [TypeError,
                        'removeAnimationLibrary requires a Mesh with a rig'],
                    5: [Error, 'out of memory'],
                });
            },
            jointMatrix: function (joint) {
                return __efxJointQuery(this, joint, false);
            },
            skinMatrix: function (joint) {
                return __efxJointQuery(this, joint, true);
            },
            setSurfaceMaterial: function (index, mat) {
                if (arguments.length < 2) {
                    throw new TypeError(
                        'setSurfaceMaterial requires (surfaceIndex, mat)');
                }
                var m = this;
                if (typeof index !== 'number' || (index | 0) !== index) {
                    throw new RangeError('surfaceIndex must be an integer');
                }
                var count = bridge['_efx_bridge_mesh_surface_count'](m.__handle);
                if (index < 0 || index >= count) {
                    throw new RangeError('surfaceIndex out of range');
                }
                if (mat === null || mat === undefined) {
                    bridge['_efx_bridge_mesh_set_material'](m.__handle, index, 0, 0, 0);
                    return;
                }
                var f = __efxMaterial(mat);
                var ptr = mallocCopyF32(f.blocks);
                var mapsptr = mallocCopyF64(f.maps);
                bridge['_efx_bridge_mesh_set_material'](m.__handle, index, ptr,
                                                        mapsptr, 1);
                bridge['_free'](ptr);
                bridge['_free'](mapsptr);
            },
        },
    });

    /* F8a: FontData (parsed font) and Font (baked atlas) native-backed
       classes, id-based like ImageData */
    var EfxFontData = __efxResourceClass('EfxFontData', {
        init: function (id) {
            this.__id = id;
        },
        destroy: function () {
            bridge['_efx_bridge_fontdata_destroy'](this.__id);
        },
    });

    var EfxFont = __efxResourceClass('EfxFont', {
        typeMsg: 'expected a Font',
        init: function (id) {
            this.__id = id;
        },
        destroy: function () {
            bridge['_efx_bridge_font_destroy'](this.__id);
        },
        getters: {
            size: {
                get: function () {
                    return bridge['_efx_bridge_font_size'](this.__id);
                },
            },
            lineHeight: {
                get: function () {
                    return bridge['_efx_bridge_font_line_height'](this.__id);
                },
            },
            ascent: {
                get: function () {
                    return bridge['_efx_bridge_font_ascent'](this.__id);
                },
            },
            descent: {
                get: function () {
                    return bridge['_efx_bridge_font_descent'](this.__id);
                },
            },
        },
        methods: {
            measure: function (text, opts) {
                if (arguments.length < 1 || typeof text !== 'string') {
                    throw new TypeError('measure requires (text, opts?)');
                }
                var lo = __efxTextLayout(opts);
                var tptr = __efxAllocCStr(text);
                var optr = bridge['_malloc'](12);
                var rc = bridge['_efx_bridge_text_measure'](
                    tptr, this.__id, lo.align, lo.valign, lo.hasWidth, lo.width,
                    lo.hasLh, lo.lh, lo.scale, lo.rotation, optr);
                bridge['_free'](tptr);
                var b = { width: HEAPF32[optr >> 2],
                          height: HEAPF32[(optr >> 2) + 1],
                          lines: HEAPF32[(optr >> 2) + 2] };
                bridge['_free'](optr);
                __efxRc(rc, 'text operation', { 4: [RangeError, 'text layout failed'] });
                return b;
            },
        },
    });

    function __efxAlign(v) {
        if (v === 'left') { return 0; }
        if (v === 'center') { return 1; }
        if (v === 'right') { return 2; }
        if (v === 'justify') { return 3; }
        throw new TypeError("align must be 'left', 'center', 'right' or 'justify'");
    }
    function __efxValign(v) {
        if (v === 'top') { return 0; }
        if (v === 'middle') { return 1; }
        if (v === 'bottom') { return 2; }
        throw new TypeError("valign must be 'top', 'middle' or 'bottom'");
    }
    function __efxTextLayout(opts) {
        var out = { align: 0, valign: 0, hasWidth: 0, width: 0, hasLh: 0,
                    lh: 0, scale: 1, rotation: 0 };
        if (opts === undefined || opts === null) {
            return out;
        }
        if (!__efxIsObject(opts)) {
            throw new TypeError('text options must be an object');
        }
        var known = { align: 1, valign: 1, width: 1, lineHeight: 1, color: 1,
                      outlineColor: 1, shadowColor: 1, rotation: 1, scale: 1 };
                __efxCheckKnown(opts, known, '');
        if (opts.align !== undefined) { out.align = __efxAlign(opts.align); }
        if (opts.valign !== undefined) { out.valign = __efxValign(opts.valign); }
        if (opts.width !== undefined) {
            var w = __efxFinite(opts.width, 'width must be a finite number');
            if (!(w > 0)) { throw new RangeError('width must be > 0'); }
            out.hasWidth = 1;
            out.width = w;
        }
        if (opts.lineHeight !== undefined) {
            var lh = __efxFinite(opts.lineHeight, 'lineHeight must be a finite number');
            if (!(lh > 0)) { throw new RangeError('lineHeight must be > 0'); }
            out.hasLh = 1;
            out.lh = lh;
        }
        if (opts.rotation !== undefined) {
            out.rotation = __efxFinite(opts.rotation, 'rotation must be a finite number');
        }
        if (opts.scale !== undefined) {
            var s = __efxFinite(opts.scale, 'scale must be a finite number');
            if (!(s > 0)) { throw new RangeError('scale must be > 0'); }
            out.scale = s;
        }
        if (out.align === 3 && !out.hasWidth) {
            throw new TypeError('justify alignment requires a width');
        }
        return out;
    }

    function liveMeshData(v) {
        return EfxMeshData.__live(v);
    }

    function liveMesh(v) {
        return EfxMesh.__live(v);
    }

    function liveAnimationLibrary(v) {
        return EfxAnimationLibrary.__live(v);
    }

    function __efxJointQuery(mesh, joint, skin) {
        var count = bridge['_efx_bridge_mesh_joint_count'](mesh.__handle);
        if (count <= 0) {
            throw new TypeError('expected a Mesh with a rig');
        }
        var index = -1;
        if (typeof joint === 'string') {
            var p = __efxAllocCStr(joint);
            index = bridge['_efx_bridge_mesh_find_joint'](mesh.__handle, p);
            bridge['_free'](p);
            if (index < 0) {
                throw new Error('unknown joint name');
            }
        } else if (typeof joint === 'number' && isFinite(joint) &&
                   joint === Math.floor(joint) && joint >= 0) {
            index = joint | 0;
        } else {
            throw new TypeError('joint must be a name or index');
        }
        if (index >= count) {
            throw new RangeError('joint index out of range');
        }
        var buf = bridge['_malloc'](16 * 4);
        var rc = (skin ? bridge['_efx_bridge_mesh_skin_matrix']
                       : bridge['_efx_bridge_mesh_joint_matrix'])(
            mesh.__handle, index, buf);
        if (!rc) {
            bridge['_free'](buf);
            throw new TypeError('expected a Mesh with a rig');
        }
        var out = new Array(16);
        var base = buf >> 2;
        for (var i = 0; i < 16; i++) {
            out[i] = HEAPF32[base + i];
        }
        bridge['_free'](buf);
        return out;
    }

    /* flat number array (JS array or typed array) -> Float32Array copy;
       element rules mirror the desktop binding: non-number TypeError,
       non-finite RangeError */
    function __efxFloat32Array(v, what) {
        if (!Array.isArray(v) && !ArrayBuffer.isView(v)) {
            throw new TypeError(what + ' must be an array');
        }
        var n = v.length;
        var out = new Float32Array(n);
        for (var i = 0; i < n; i++) {
            var d = v[i];
            if (typeof d !== 'number') {
                throw new TypeError('array elements must be numbers');
            }
            if (!isFinite(d)) {
                throw new RangeError('array elements must be finite numbers');
            }
            out[i] = d;
        }
        return out;
    }

    function __efxUint32Array(v, what) {
        what = what || 'indices';
        if (!Array.isArray(v) && !ArrayBuffer.isView(v)) {
            throw new TypeError(what + ' must be an array');
        }
        var n = v.length;
        var out = new Uint32Array(n);
        for (var i = 0; i < n; i++) {
            var d = v[i];
            if (typeof d !== 'number') {
                throw new TypeError('array elements must be numbers');
            }
            if (!isFinite(d) || d < 0 || d > 4294967295 || d !== Math.floor(d)) {
                throw new RangeError('array elements must be integers in [0, 2^32-1]');
            }
            out[i] = d;
        }
        return out;
    }

    /* Parse a Phong material object into the F4a float wire layout
       [ambient(4), diffuse(4), specular(4), emissive(4), shininess, blend,
       unlit, alphaMode, hasAmbientColor] plus the F4b map-handle vector
       [ambient, diffuse, specular, emissive, alphaMask] (doubles; 0 =
       absent). Desktop parity: unknown fields throw; a map/alphaMask must be
       a live Texture or RenderTarget (F5a). Index 20 is 1 when the ambient
       channel supplied a colour and 0 when the surface inherits the scene.
       Indices 21..23 are the ambient map options: channel (0 = rgb,
       1 = red), strength, uv set. Indices 24..26 are the toon options:
       threshold, softness, enabled. */
    function __efxMaterial(v) {
        if (!__efxIsObject(v)) {
            throw new TypeError('material must be an object');
        }
        var known = { ambient: 1, diffuse: 1, specular: 1, emissive: 1,
                      alphaMask: 1, blend: 1, unlit: 1, alphaMode: 1,
                      toon: 1 };
        __efxCheckKnown(v, known, 'material');
        var out = new Float32Array(28);
        out[0] = 0; out[1] = 0; out[2] = 0; out[3] = 1;   /* ambient */
        out[4] = 1; out[5] = 1; out[6] = 1; out[7] = 1;   /* diffuse */
        out[8] = 0; out[9] = 0; out[10] = 0; out[11] = 1; /* specular */
        out[12] = 0; out[13] = 0; out[14] = 0; out[15] = 1; /* emissive */
        out[16] = 32;                                     /* shininess */
        out[17] = -1;                                     /* blend: inherit */
        out[18] = 0;                                      /* unlit: false */
        out[19] = 0;                                      /* alphaMode: opaque */
        out[20] = 0;                                      /* ambient: inherit */
        out[21] = 0;                                      /* ambient channel: rgb */
        out[22] = 1;                                      /* ambient strength */
        out[23] = 0;                                      /* ambient uv set: uv0 */
        out[24] = 0.5;                                    /* toon threshold */
        out[25] = 0.05;                                   /* toon softness */
        out[26] = 0;                                      /* toon enabled: false */
        out[27] = 0;                                      /* reserved */
        var maps = new Float64Array(5);                   /* all absent (0) */
        var chan = ['ambient', 'diffuse', 'specular', 'emissive'];
        for (var ci = 0; ci < 4; ci++) {
            var ch = v[chan[ci]];
            if (ch === undefined || ch === null) {
                continue;
            }
            if (!__efxIsObject(ch)) {
                throw new TypeError(chan[ci] + ' channel must be an object');
            }
            var ck = ci === 0
                         ? { color: 1, map: 1, mapChannel: 1,
                             strength: 1, uvSet: 1 }
                         : ci === 2 ? { color: 1, shininess: 1, map: 1 }
                                    : { color: 1, map: 1 };
            __efxCheckKnown(ch, ck, chan[ci]);
            var hasColor = ch.color !== undefined;
            var hasMap = ch.map !== undefined && ch.map !== null;
            if (!hasColor && !(ci === 0 && hasMap)) {
                throw new TypeError(chan[ci] + ' channel requires color');
            }
            if (ci === 0) {
                var mc = ch.mapChannel;
                var st = ch.strength;
                var us = ch.uvSet;
                if (!hasMap) {
                    if (mc !== undefined) {
                        throw new TypeError('ambient mapChannel requires map');
                    }
                    if (st !== undefined) {
                        throw new TypeError('ambient strength requires map');
                    }
                    if (us !== undefined) {
                        throw new TypeError('ambient uvSet requires map');
                    }
                }
                if (mc !== undefined) {
                    if (mc !== 'rgb' && mc !== 'r') {
                        throw new TypeError(
                            'mapChannel must be "rgb" or "r"');
                    }
                    out[21] = mc === 'r' ? 1 : 0;
                }
                if (st !== undefined) {
                    if (typeof st !== 'number') {
                        throw new TypeError('strength must be a number');
                    }
                    if (!isFinite(st) || st < 0 || st > 1) {
                        throw new RangeError(
                            'strength must be Finite and in [0, 1]');
                    }
                    out[22] = st;
                }
                if (us !== undefined) {
                    if (typeof us !== 'number') {
                        throw new TypeError('uvSet must be a number');
                    }
                    if (!isFinite(us) || (us | 0) !== us || us < 0 || us > 1) {
                        throw new RangeError('uvSet must be 0 or 1');
                    }
                    out[23] = us;
                }
            }
            if (hasColor) {
                var c = __efxColor(ch.color);
                out[ci * 4] = c[0];
                out[ci * 4 + 1] = c[1];
                out[ci * 4 + 2] = c[2];
                out[ci * 4 + 3] = c[3];
                if (ci === 0) {
                    out[20] = 1;
                }
            }
            if (hasMap) {
                maps[ci] = liveSample(ch.map).handle;
                if (bridge['_efx_bridge_sample_indexed'](maps[ci])) {
                    throw new TypeError(
                        'indexed textures cannot be used as material maps');
                }
            }
            if (ci === 2 && ch.shininess !== undefined) {
                if (typeof ch.shininess !== 'number') {
                    throw new TypeError('shininess must be a number');
                }
                if (!isFinite(ch.shininess) || ch.shininess <= 0) {
                    throw new RangeError('shininess must be Finite and > 0');
                }
                out[16] = ch.shininess;
            }
        }
        if (v.alphaMask !== undefined && v.alphaMask !== null) {
            maps[4] = liveSample(v.alphaMask).handle;
            if (bridge['_efx_bridge_sample_indexed'](maps[4])) {
                throw new TypeError(
                    'indexed textures cannot be used as material maps');
            }
        }
        if (v.blend !== undefined && v.blend !== null) {
            out[17] = __efxBlend(v.blend);
        }
        if (v.unlit !== undefined && v.unlit !== null) {
            if (typeof v.unlit !== 'boolean') {
                throw new TypeError('unlit must be a boolean');
            }
            out[18] = v.unlit ? 1 : 0;
        }
        if (v.alphaMode !== undefined && v.alphaMode !== null) {
            out[19] = __efxAlphaMode(v.alphaMode);
        }
        if (v.toon !== undefined && v.toon !== null) {
            var tn = v.toon;
            if (!__efxIsObject(tn)) {
                throw new TypeError('toon must be an object');
            }
            __efxCheckKnown(tn, { threshold: 1, softness: 1 }, 'toon');
            if (tn.threshold !== undefined) {
                if (typeof tn.threshold !== 'number') {
                    throw new TypeError('threshold must be a number');
                }
                if (!isFinite(tn.threshold) || tn.threshold < 0 ||
                    tn.threshold > 1) {
                    throw new RangeError(
                        'threshold must be Finite and in [0, 1]');
                }
                out[24] = tn.threshold;
            }
            if (tn.softness !== undefined) {
                if (typeof tn.softness !== 'number') {
                    throw new TypeError('softness must be a number');
                }
                if (!isFinite(tn.softness) || tn.softness < 0 ||
                    tn.softness > 1) {
                    throw new RangeError(
                        'softness must be Finite and in [0, 1]');
                }
                out[25] = tn.softness;
            }
            out[26] = 1;
        }
        return { blocks: out, maps: maps };
    }

    function mallocCopyF32(arr) {
        var ptr = bridge['_malloc'](arr.length * 4);
        HEAPF32.set(arr, ptr >> 2);
        return ptr;
    }

    function mallocCopyF64(arr) {
        var ptr = bridge['_malloc'](arr.length * 8);
        HEAPF64.set(arr, ptr >> 3);
        return ptr;
    }

    function mallocCopyU32(arr) {
        var ptr = bridge['_malloc'](arr.length * 4);
        HEAPU32.set(arr, ptr >> 2);
        return ptr;
    }


    function liveImageData(v) {
        return EfxImageData.__live(v);
    }

    function liveTexture(v) {
        return EfxTexture.__live(v);
    }

    /* F5a texture coercion: a live Texture or a live RenderTarget is
       accepted wherever a sampling source is required. Returns
       { handle, w, h } with the size resolved through the owning registry. */
    function liveSample(v) {
        if (v instanceof EfxTexture) {
            if (!v.__alive) {
                throw new TypeError('using a destroyed resource');
            }
            return {
                handle: v.__handle,
                w: bridge['_efx_bridge_texture_width'](v.__handle),
                h: bridge['_efx_bridge_texture_height'](v.__handle),
            };
        }
        if (v instanceof EfxRenderTarget) {
            if (!v.__alive) {
                throw new TypeError('using a destroyed resource');
            }
            return {
                handle: v.__handle,
                w: bridge['_efx_bridge_target_width'](v.__handle),
                h: bridge['_efx_bridge_target_height'](v.__handle),
            };
        }
        throw new TypeError('expected a Texture or RenderTarget');
    }

    /* --------------------------------------------- F11 (billboards + particles) */

    function __efxPartVec(v, what, allow2, shapeMsg) {
        if (!Array.isArray(v)) {
            throw new TypeError(what + ' must be an array');
        }
        if (v.length !== 3 && !(allow2 && v.length === 2)) {
            throw new TypeError(shapeMsg || (what + ' must be [x,y] or [x,y,z]'));
        }
        var out = [0, 0, 0];
        for (var i = 0; i < v.length; i++) {
            out[i] = __efxFinite(v[i], what + ' entries must be finite numbers');
        }
        return out;
    }

    function __efxPartRange(v, what) {
        if (Array.isArray(v)) {
            return __efxFloatArray(v, 2);
        }
        var d = __efxFinite(v, what + ' must be a finite number');
        return [d, d];
    }

    function __efxPartEnum(v, map, dflt, what) {
        if (v === undefined) {
            return dflt;
        }
        if (typeof v !== 'string' || !Object.prototype.hasOwnProperty.call(map, v)) {
            throw new TypeError(what + ' has an unknown value');
        }
        return map[v];
    }

    /* blend mode string -> EFX_BLEND_*; -1 means "use the frame's blend
       render state". A present non-mode value throws the canonical desktop
       text (cross-runtime parity). */
    function __efxPalette(v) {
        if (typeof v !== 'number') {
            throw new TypeError('palette must be a number');
        }
        if (!isFinite(v)) {
            throw new RangeError('palette must be a finite integer');
        }
        if (v !== Math.floor(v) || v < 0 || v > 255) {
            throw new RangeError('palette must be an integer in 0..255');
        }
        return v;
    }

    function __efxBlend(v) {
        if (v === undefined) {
            return -1;
        }
        if (v === 'alpha') {
            return 0;
        }
        if (v === 'additive') {
            return 1;
        }
        if (v === 'subtractive') {
            return 2;
        }
        throw new TypeError('unknown blend mode');
    }

    /* alpha mode string -> EFX_ALPHA_*; 0 (opaque) when undefined. A present
       non-mode value throws the canonical desktop text (cross-runtime
       parity). */
    function __efxAlphaMode(v) {
        if (v === 'opaque') {
            return 0;
        }
        if (v === 'mask') {
            return 1;
        }
        if (v === 'blend') {
            return 2;
        }
        throw new TypeError('unknown alpha mode');
    }

    function __efxSprite(tex, e) {
        if (!__efxIsObject(e)) {
            throw new TypeError('each sprite must be an object');
        }
        var known = { x: 1, y: 1, size: 1, color: 1, rotation: 1, scale: 1,
                      sourceRect: 1, origin: 1 };
                __efxCheckKnown(e, known, 'drawSprites', false, true);
        var out = {
            x: __efxFinite(e['x'], 'sprite x and y must be finite numbers'),
            y: __efxFinite(e['y'], 'sprite x and y must be finite numbers'),
            color: [1, 1, 1, 1],
            rotation: 0,
            scale: 1,
            src: [0, 0, 0, 0],
            hasSrc: 0,
            origin: [0, 0],
            hasOrigin: 0,
        };
        if (e['color'] !== undefined) {
            out.color = __efxColor(e['color']);
        }
        if (e['rotation'] !== undefined) {
            out.rotation = __efxFinite(e['rotation'], 'rotation must be a finite number');
        }
        if (e['scale'] !== undefined) {
            out.scale = __efxFinite(e['scale'], 'scale must be a finite number');
            if (out.scale <= 0) {
                throw new RangeError('scale must be > 0');
            }
        }
        if (e['size'] !== undefined) {
            out.size = __efxFloatArray(e['size'], 2);
            if (out.size[0] <= 0 || out.size[1] <= 0) {
                throw new RangeError('size entries must be > 0');
            }
            out.hasSize = 1;
        }
        if (e['origin'] !== undefined) {
            out.origin = __efxFloatArray(e['origin'], 2);
            out.hasOrigin = 1;
        }
        if (e['sourceRect'] !== undefined) {
            out.src = __efxSourceRect(tex, e['sourceRect']);
            out.hasSrc = 1;
        }
        if (out.hasSize) {
            out.w = out.size[0];
            out.h = out.size[1];
        } else if (out.hasSrc) {
            out.w = out.src[2];
            out.h = out.src[3];
        } else {
            out.w = tex.w;
            out.h = tex.h;
        }
        out.ox = out.hasOrigin ? out.origin[0] : out.w * 0.5;
        out.oy = out.hasOrigin ? out.origin[1] : out.h * 0.5;
        return out;
    }

    function livePS(v) {
        return EfxParticleSystem.__live(v);
    }

    var EfxParticleSystem = __efxResourceClass('EfxParticleSystem', {
        typeMsg: 'expected a ParticleSystem',
        init: function (handle) {
            this.__handle = handle;
        },
        destroy: function () {
            bridge['_efx_bridge_particles_destroy'](this.__handle);
        },
        methods: {
            emit: function (n) {
                if (arguments.length < 1 || typeof n !== 'number' || !isFinite(n) ||
                    n !== Math.floor(n) || n < 0) {
                    throw new RangeError('emit count must be a non-negative integer');
                }
                var rc = bridge['_efx_bridge_particles_emit'](this.__handle, n);
                if (rc !== 0) {
                    throw new Error('emit failed');
                }
            },
            start: function () {
                bridge['_efx_bridge_particles_start'](this.__handle);
            },
            stop: function () {
                bridge['_efx_bridge_particles_stop'](this.__handle);
            },
            pause: function () {
                bridge['_efx_bridge_particles_pause'](this.__handle);
            },
            reset: function () {
                bridge['_efx_bridge_particles_reset'](this.__handle);
            },
        },
        getters: {
            count: {
                get: function () {
                    return bridge['_efx_bridge_particles_count'](this.__handle);
                },
            },
            speedScale: {
                get: function () {
                    return bridge['_efx_bridge_particles_speed_scale'](this.__handle);
                },
                set: function (v) {
                    if (typeof v !== 'number' || !isFinite(v) || v <= 0) {
                        throw new RangeError('speedScale must be a finite number > 0');
                    }
                    bridge['_efx_bridge_particles_set_speed_scale'](this.__handle, v);
                },
            },
        },
    });

