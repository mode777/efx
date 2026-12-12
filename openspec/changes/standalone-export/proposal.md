# Proposal

## Why

An EFX game is always a resource root (folder or zip) plus a separate `player`
binary supplied on the command line. That is fine for development, but it means
there is no double-clickable distribution artifact: users must be told which
binary to run, where the zip lives, and that the working directory matters.
Appending the game zip to a prebuilt player, plus a small footer, turns the
existing runtime into one native artifact per platform with no launcher, no
cwd assumptions, no temp files, and no cross-compilation.

## What Changes

- Define a versioned standalone payload envelope: the game zip is appended to a
  prebuilt player binary followed by a fixed 24-byte little-endian footer
  (`payload_size`, `format_version` = 1, `flags` = 0, magic `EFXPKG1\0`), with a
  decoder that rejects bad magic, unsupported versions, nonzero flags, zero or
  oversized payloads, truncated/bogus sizes, and a region that does not open as
  a zip containing `main.js`.
- Add a memory-backed sibling to the resource provider,
  `efx_resource_open_memory(data, size, err)`, which borrows caller-owned
  bytes and exposes the same synchronous reads and path-safety rules as a zip
  file root. It is built into `efx_core` on all targets, including Emscripten.
- Make no-argument boot load the embedded game: a player with a payload and no
  positional root mounts it; an explicit positional root always wins;
  `--script` never mounts the payload; `--repl` with no root prefers the
  payload; `--capture-frame` without a positional root may use the payload. A
  player with neither payload nor root keeps printing usage and exiting
  non-zero; a present-but-corrupt payload prints a payload diagnostic and exits
  non-zero instead of printing usage.
- Keep the self-executable boot desktop-only (`#if !defined(__EMSCRIPTEN__)`);
  the decoder and memory root stay portable, unit-testable code.
- Add a minimal deterministic packager, `efx_pack`, that copies a prebuilt
  player, appends the game zip and footer, and produces `MyGame.exe` (Windows),
  `MyGame` (Linux), or a minimal `MyGame.app` skeleton (macOS). It never
  compiles, signs, or rewrites the game archive.
- Cover the behavior with headless unit tests for the decoder and memory root,
  plus ctest end-to-end artifacts that boot a packed player with no arguments,
  prove root/`--script` precedence, and assert corrupt-payload diagnostics.
- Record the format and boot contract in a new ADR; update run-mode
  documentation and the roadmap with orthogonal milestone F16.

## Capabilities

### New Capabilities

- `standalone-export`: the payload envelope (layout, versioning, size cap,
  validation), the per-platform artifact shapes, and the deterministic
  packager contract.

### Modified Capabilities

- `player-runtime`: add standalone payload boot and precedence (no-argument,
  explicit root, `--script`, `--repl`, capture), corrupt-payload diagnostics,
  and payload lifetime across a dropped-root swap.
- `repl`: `--repl` with no root mounts the embedded payload when present and
  starts bare only when no payload exists.
- `resource-loading`: add the in-memory zip resource root, its borrowed-buffer
  lifetime contract, and its availability on Emscripten.
- `verification`: add unit and end-to-end coverage for the standalone payload
  and the memory-backed root.
- `feature-roadmap`: add orthogonal milestone F16 (standalone export) with its
  predecessors and verification gate.

## Impact

- **Resource core**: new `src/resource/payload.{c,h}` (pure decoder over
  synthetic buffers); `src/resource/resource.{c,h}` gains the memory root;
  `EFX_RESOURCE_SOURCES`/CMake wiring keeps it in `efx_core` on all targets.
- **Player**: `src/player/player.c` gains payload detection, precedence, seam
  preservation (`EFX_DROP_SIM_ROOT`), and payload-buffer ownership; a small
  desktop-only self-reader resolves the executable path per OS (Linux
  `/proc/self/exe`, macOS `_NSGetExecutablePath`, Windows
  `GetModuleFileNameW`).
- **Packager**: new `tools/pack_standalone.c` built as `efx_pack`, plus the
  macOS `.app` skeleton (fixed `Info.plist`, `Contents/MacOS/<name>`).
- **Tests**: new payload unit suite, memory-root cases, CMake end-to-end
  artifact tests and their runner scripts.
- **Docs**: new ADR `docs/decisions/0077-standalone-payload-artifacts.md` and
  index row; ADR 0007 gets an amendment note for payload boot and `--repl`;
  `CONTRIBUTING.md` and the `AGENTS.md` run-mode/roadmap pointers are updated.
  **No** `js-api` spec, `gallery/src/api/efx.d.ts`, `docs/api/`, or
  `docs/js-api.md` changes: there is no script-facing surface.
- **Dependencies**: none new. The envelope uses miniz (already vendored) and
  stdio; the packager is dependency-free C11.
- **Verification**: headless unit tests plus native ctest end-to-end artifacts
  on Windows/Linux/macOS; the Emscripten build and existing suite must stay
  green because the memory root is part of `efx_core`. No golden images are
  introduced.

## Non-goals

- The full `efx-cli` (`new`, `run`, `run --web`, npm packaging/publishing).
- Signing, notarization, icons, custom window title or size, bundle version
  metadata beyond the minimal `Info.plist`.
- Payload compression, encryption, obfuscation, or in-place hot-swap of an
  embedded game.
- Web standalone export or embedding the payload in a wasm bundle.
- Any script-facing API change; no shader or fixed-limit change.
- Gallery changes, release-workflow changes, or adding standalone export to the
  existing per-target CI archives (a future `efx-cli` concern).
- Cross-compilation: the packager only combines bytes for a player built for
  that platform.
