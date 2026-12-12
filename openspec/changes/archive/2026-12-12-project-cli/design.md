# Design

## Context

See `proposal.md` for motivation. The design builds on the already-landed F16
work:

- ADR 0077 defines the version-1 payload envelope and `efx_pack`
  (`tools/pack_standalone.c`); `src/resource/payload.c` is the authoritative
  writer/decoder and `efx_resource_open_memory` is the memory-backed root.
- The player boots an embedded payload with no root argument; explicit roots
  win; `--script` never inspects the payload.
- The release gate is tag/manual only (ADR 0023). It already builds the player
  on Windows, Linux, and macOS and the Emscripten web bundle, and the release
  job attaches archives to the GitHub release.
- Game scripts are pure ES6 with no browser/Node dependencies (ADR 0008), and
  the web engine is one instance per document with no live reset (ADR 0030).
- The gallery already uses Node tooling and a deterministic, dependency-free
  store-only zip writer (`gallery/scripts/lib/zip.mjs`).

The CLI is a new consumer of those artifacts. It is not part of the player and
does not change engine behavior.

## Goals / Non-Goals

**Goals:**

- A self-contained `cli/` package that runs anywhere Node 20 runs, installs
  through npm/npx, and needs no engine source or compiler.
- A predictable project workflow (`new`, `init`, `run`, `run --web`, `pack`,
  `export`, `doctor`) over the existing resource-root contract.
- npm as the distribution channel for both the prebuilt player runtimes and
  the CLI, with exact version pinning and a one-way dependency.
- A JavaScript payload writer that is byte-compatible with ADR 0077 and is
  protected against drift by a vector and an end-to-end boot test.
- A release process that publishes only on version tags and verifies tarball
  contents before publishing.

**Non-Goals:**

- No C, CMake, player, resource, script-API, `efx.d.ts`, `docs/api`, or
  `docs/js-api.md` changes.
- No signing, notarization, icons, custom window title/size, or Windows
  GUI-subsystem work.
- No web embedding SDK, live script hot-swap, in-browser REPL, native
  `--watch` restart, or `--game <zip>` export input.
- No separate repository now: `cli/` is an independently versioned package in
  this repository, with an extraction path recorded in ADR 0078.
- No script-visible resources. The CLI runs outside the script runtime, so
  ADR 0011/0012 have no new unmanaged resource surface to cover.

## Decisions

### D1 — `cli/` is an independent package in this repository

Add `cli/` with its own `package.json`, lockfile, tests, templates, and
release job. The package name is `efx-cli` and the bin is `efx`. The bare `efx`
name is already taken on npm; unscoped `efx-cli` and `efx-player-*` names are
available and keep the invocation the user asked for (`npx efx-cli`). The
package is plain ESM JavaScript with JSDoc types, Node >= 20, and no runtime
dependencies, so the published tarball is directly inspectable and needs no
build step. `npm --prefix cli` matches the repository's gallery/tooling
convention.

The package boundary is deliberate: the CLI reads published runtime packages,
the web bundle, and the canonical `efx.d.ts`; it never imports engine sources.
That keeps a later extraction to a separate repository mechanical. The
repository placement is a staging choice, not part of the contract.

Alternatives considered:

- **Separate repository now.** Clean ownership, but it makes the first
  iteration fetch artifacts for every local test and splits documentation
  while the interface is still moving. Rejected for this change; revisit once
  the command surface is stable.
- **Publish from the repository root.** The root `package.json` exists for
  OpenSpec tooling, its name is taken, and it has no `files` allowlist.
  Rejected.
- **TypeScript sources compiled at publish.** Useful for a larger tool, but it
  adds a build step and a second artifact to inspect. Plain JS with JSDoc is
  enough for this surface.

### D2 — One-way artifact dependency

```
engine CI (C/CMake)                        npm
───────────────────                        ───
player per target  ──release tag──▶  efx-player-<os>-<arch>@x.y.z
player_web.*       ──release tag──▶  bundled inside efx-cli
efx.d.ts           ──release tag──▶  bundled inside efx-cli
payload format     ──ADR 0077─────▶  JS writer in efx-cli
```

`efx-cli` depends on runtime packages only through npm and on the payload
format only through the versioned spec. It never links, loads, or shells out to
`efx_pack`. For local development and the end-to-end job, an explicit
`EFX_PLAYER_BIN` (or `--player <path>`) seam supplies a locally built player;
that seam is not part of the normal user path.

Alternatives considered:

- **Ship and invoke `efx_pack`.** That would require a second native binary
  per target and would only work on the host OS, defeating cross-target export.
  Rejected.
- **Compile a WASM payload writer from the C module.** Correct but adds a
  build artifact and a loader just to write 24 bytes. Rejected; the format is
  small and versioned.
- **Link `efx_core`.** Violates the independence goal and drags quickjs,
  Sokol, and the platform layer into a dev tool. Rejected.

### D3 — JavaScript footer writer with a shared vector

The CLI writes `[player bytes][game zip bytes][24-byte footer]` exactly as
ADR 0077 and `src/resource/payload.h` define it: little-endian `payload_size`
(u64), `format_version = 1` (u32), `flags = 0` (u32), and the trailing magic
`EFXPKG1\0`. It validates the same preconditions the user-facing tool can
check: a game zip containing `main.js`, a non-empty payload, the 256 MiB cap,
and a safe artifact name. The engine's C writer remains authoritative; the CLI
does not redefine the format.

Drift protection has two layers: a committed test vector with the exact
24 bytes for a known payload size, and an end-to-end test that exports a
fixture game and boots the artifact with the real player. The e2e test is the
behavioral guard; the vector is the fast unit guard.

Alternatives considered:

- **Shell out to `efx_pack`.** Host-only and adds a native dependency.
  Rejected.
- **Read the footer from a shipped fixture instead of writing it.** Does not
  produce artifacts. Rejected.
- **Reuse the C decoder via WASM.** Overkill for a constant-size record.
  Rejected.

### D4 — Project layout and manifest

A scaffolded project separates tooling from the resource root:

```
my-game/
  efx.json
  package.json
  game/
    main.js
  README.md
  .gitignore
```

`efx.json` is optional project metadata read only by the CLI:

```json
{
  "name": "my-game",
  "root": "game",
  "build": "npm run build",
  "exclude": ["**/*.psd"],
  "player": "1.2.3"
}
```

- `root` defaults to `game`; if `efx.json` is absent, the target directory is
  the root when it contains `main.js`.
- `build`, when present, runs before `run`, `run --web`, and `export`.
  TypeScript projects use it; plain JavaScript projects leave it out.
- `exclude` is a list of glob patterns applied in addition to the built-in
  tooling exclusions.
- `player` is an optional runtime-version override (see D5).
- `package.json` is private and only wires npm scripts and the `efx-cli`
  devDependency; it is not part of the resource root.

Templates: `blank` (clear color and hooks), `3d` (spinning lit cube), and `ts`
(TypeScript source in `src/`, `tsc` emitting CommonJS into `game/`, a
`tsconfig.json` with `module: "CommonJS"`, `target: "ES2020"`,
`esModuleInterop: true`, `verbatimModuleSyntax: true`, and
`types: ["efx-cli"]`, plus a `typescript` devDependency). The CLI ships
`efx.d.ts`, copied at release time from the canonical
`gallery/src/api/efx.d.ts`; it does not edit or regenerate that document.

The `types: ["efx-cli"]` choice keeps the ambient `efx`, `require`, `module`,
and `exports` declarations isolated to the game project. It must not be
combined with `@types/node` in the same project; the template README states
that.

Alternatives considered:

- **Project root equals the resource root.** Simpler, but `package.json`,
  `node_modules`, `dist`, and editor files would need fragile exclusion rules.
  Rejected.
- **Auto-detect `tsconfig.json` instead of an explicit `build` hook.** Implicit
  build behavior surprises users and cannot express other build tools.
  Rejected.
- **A package.json-driven manifest.** The engine ignores `package.json` and
  game scripts may not use npm; a separate `efx.json` keeps tooling metadata
  explicit. Rejected.

### D5 — Runtime resolution, pinning, and compatibility

Each CLI release has one `playerVersion` (stored in a small generated module
or package field and stamped at release time from the engine tag). The CLI
resolves a runtime in this order:

1. An explicit local override (`EFX_PLAYER_BIN` / `--player`) for development
   and tests.
2. The host platform's installed `optionalDependency` package, if its version
   matches the requested version.
3. The per-user cache for that exact version and target.
4. An on-demand npm fetch of that exact version (D6).

A project-level `efx.json.player` overrides the default version. Before use,
the CLI checks the package version and the payload format version it
implements; it refuses an unsupported pair. `run --web` always uses the web
player bundled with the CLI (not the project override) and warns when the
override differs, because the bundled web assets are versioned with the CLI.
The bundled `efx.d.ts` likewise matches the CLI's default version; projects
that override should use the matching type document.

This means the CLI is not automatically republished for every engine release:
the default pin moves when a new CLI is released, and projects can opt into a
newer compatible runtime explicitly. That is the cost of independence, and it
is preferable to silently running a runtime the CLI was not tested against.

Alternatives considered:

- **Always use `latest`.** Non-reproducible and can break a project without a
  change. Rejected.
- **A semver range with automatic newest selection.** Hides compatibility
  drift and makes the web/types mismatch worse. Rejected.
- **Republish the CLI on every engine tag with a bumped patch.** Creates
  meaningless CLI releases and couples the cadence the user wanted to avoid.
  Rejected; a future CLI-only release workflow can publish UX changes
  independently.

### D6 — Fetch through npm, not a custom downloader

For a target that is not installed, the CLI invokes the npm CLI with an
isolated prefix and no lifecycle scripts:

```
npm install --prefix <cache>/<version>/<target> --no-save --ignore-scripts \
  --no-audit --no-fund <runtime-package>@<version>
```

It then resolves the binary from the resulting `node_modules` directory and
records the target/version in the cache. This delegates registry selection,
authentication, proxies, and integrity verification to npm, which is already
present wherever `npx`/`npm` is used. A failed install is cleaned up; a cached
copy needs no network. The CLI prints the package, target, version, and
registry-facing failure instead of a raw stack trace.

Alternatives considered:

- **`npm pack` plus a tar implementation.** Requires a tar dependency or a
  hand-written extractor. Rejected.
- **Direct registry HTTP plus a tar extractor.** More code, duplicates npm's
  auth/proxy behavior, and still needs integrity handling. Rejected.
- **Download from GitHub release assets.** The user asked for npm distribution
  and npm gives versioning/integrity for free. Rejected as the primary path.
- **Bundle all platforms in `efx-cli`.** Inflates every install and still
  needs updates for new targets. Rejected.

### D7 — Native run

`efx run` resolves the manifest/root, validates `main.js`, optionally runs the
`build` command, then spawns the player directly (no shell) with the root as
its positional argument. Standard streams are inherited, the CLI forwards
SIGINT/SIGTERM to the child, and it exits with the child's status. `--script`
and `--repl` map to the player's existing modes; arguments after `--` pass
through. A missing binary, an omitted optional dependency, a wrong-platform
binary, or a windowed run without a display produces an actionable message
(including the install/fetch command on Linux). `run --web` never combines
with `--repl` or `--script`; those are desktop modes.

Native run does not pack the project: the player reads the directory root
directly, which keeps asset edits immediately visible. Native watch/restart is
out of scope; the browser loop is the fast-iteration path.

Alternatives considered:

- **Always run a zip.** Adds a pack step and hides the live directory; the
  player already supports folders. Rejected.
- **Implement a native reload/watch loop.** The player has no external reload
  channel; a restart would be a new process, not a state-preserving reload.
  Rejected for this change.

### D8 — Web development server

`efx run --web` is a single top-level page per run, not an iframe. The server
serves:

- `/` — a small dev runner that sets `globalThis.__efx_assets` to the current
  archive URL and `Module.locateFile` to the bundled player assets.
- `/player/*` — the web player JS/wasm/data bundled with the CLI.
- `/game.zip?rev=N` — the packed resource root.
- `/__efx/events` — an SSE stream that emits `reload` after a rebuild.
- `/__efx/log` — a capped POST endpoint for page `console.error` and
  `window.onerror`, printed to the terminal.

On start, the CLI packs the root and serves the page. It watches the root
(debounced), rebuilds the archive, increments `rev`, and emits `reload`; the
page reloads into a fresh document, which is the only clean reset under ADR
0030. The dev server binds `127.0.0.1` by default; `--host` prints a warning.
The default port is 5173 with `--port` override. A change to the manifest or
build inputs triggers a rebuild (and the build hook, when configured). The
server exposes only the archive and known asset paths; it does not serve the
project directory or arbitrary files.

Alternatives considered:

- **An iframe host like the gallery.** The gallery needs per-run isolation for
  many samples in one page; the dev server needs one run per page. Rejected as
  unnecessary complexity.
- **Live script swap.** Explicitly outside ADR 0030 and needs resource/hook
  teardown. Rejected.
- **A Vite/dev-server dependency.** Vite's transforms are not needed; the
  engine wants a static archive and a classic script. Rejected to keep the
  CLI dependency-free.

### D9 — Deterministic pack

`efx pack` reads the resource root, applies the built-in exclusions (`.git`,
`node_modules`, `dist`, `.tmp`, `package.json`, `package-lock.json`,
`efx.json`, `tsconfig.json`, `*.ts`, `*.tsx`, `*.map`, `.DS_Store`,
`Thumbs.db`, editor directories) plus `exclude`, and writes a store-only zip
with sorted names, a fixed 1980-01-01 timestamp, and a hand-rolled CRC32. The
implementation is ported from `gallery/scripts/lib/zip.mjs` and covered by
unit tests; the gallery copy remains its own build dependency. The output
defaults to `dist/<name>.zip` and is excluded from its own input. Symlinks are
resolved and included only when they remain inside the root; the packer
rejects escaping paths. A missing `main.js` or an archive above 256 MiB is a
hard error with no output.

Alternatives considered:

- **`archiver`/`adm-zip`.** Adds a dependency and usually emits host-dependent
  timestamps. Rejected.
- **Compressed entries.** Better for release size, but the engine's zip reader
  supports it and the deterministic writer would need a stable deflate
  configuration; the gallery's store-only contract is simpler. Compression is
  a future, separately tested change.
- **Shelling out to `zip`.** Platform-specific and not guaranteed on Windows.
  Rejected.

### D10 — Export

`efx export` packs once, resolves every requested runtime first, and stages
outputs before moving them into place, so a failed target leaves no partial
artifact. Outputs use a per-target directory to avoid collisions across
architectures: `<out>/<platform>/<name>.exe`, `<out>/<platform>/<name>`, or
`<out>/<platform>/<name>.app`; `--platform web` writes
`<out>/web/{index.html,player_web.*,game.zip}`. `all` covers the published
native targets (not web). A friendly `macos` alias maps to the Darwin target
matching `--arch` or the host.

Native output is the runtime bytes plus the packed zip plus the footer. The
macOS `.app` skeleton matches `efx_pack`: `Contents/MacOS/<name>`,
`Contents/Info.plist` with `CFBundleExecutable`/`CFBundleName` = `<name>`,
`CFBundleIdentifier` = `org.efx.<name>`, `CFBundlePackageType` = `APPL`,
`CFBundleShortVersionString` = the project version (or `1.0`),
`CFBundleVersion`, `LSMinimumSystemVersion`, and `NSHighResolutionCapable`.
POSIX artifacts get the executable bit. The web output uses the same runner
markup without the SSE reload and points `__efx_assets` at `./game.zip`.

The CLI does not sign, notarize, or icon anything. Appending bytes invalidates
an existing Mach-O or Authenticode signature, so signing must happen after
export; the README states this explicitly. The Windows artifact is a console
binary and may open a console window; that is documented and a GUI variant is
future work.

Alternatives considered:

- **Flat outputs.** `MyGame`, `MyGame.exe`, and `MyGame.app` can coexist, but
  two Linux architectures cannot. Per-target directories are predictable.
  Rejected flat.
- **Compile per target.** The engine is not cross-compiled for export; only
  prebuilt bytes are combined. Rejected.
- **Invoke `efx_pack` per target.** Host-only; the JS writer is portable.
  Rejected.
- **Sign inside export.** Requires platform credentials and tooling; signing
  is a deliberate post-step. Rejected.

### D11 — CI and release

- Add a `cli` CI job (Linux) that installs `cli/` deps, runs `node --test`,
  and runs the e2e suite against the `native` job's Linux player artifact.
  Unit tests also run on Windows and macOS. The e2e suite stages a local
  runtime package, sets the cache/optional-dependency seam, and covers
  `new`, `run --script`, `pack`, `export` + boot under Xvfb, `run --web` HTTP
  and archive assertions, and `doctor`.
- Add `npm pack` checks for the staged runtime and CLI packages: expected
  files, executable bit, no build directories/secrets, and an installable bin.
- Add a `publish-npm` job on `v*` tags, `needs: [native, emscripten, cli]`,
  with `permissions: id-token: write` and an `NPM_TOKEN`. It downloads the
  artifacts, stages `efx-player-<platform>@<tag-version>` packages and the
  `efx-cli` package (with its host optional dependencies and `playerVersion`
  stamped to the tag), publishes the runtime packages first, then the CLI
  with `--provenance --access public`, and skips versions that already exist.
  Manual/dev gate runs never publish a dist-tag.
- The CLI package version comes from `cli/package.json`; if it already exists
  on the registry, the CLI publish is skipped with a notice. A future
  `cli-v*` tag or dispatch can publish CLI-only changes without an engine
  release.
- The existing GitHub release archives and their workflow remain unchanged;
  npm is an additional surface, so ADR 0023 is amended.

Alternatives considered:

- **Publish from each matrix job.** Concurrent publishes race and spread the
  token across jobs. Rejected.
- **Publish to a private registry or GitHub Packages.** The request is public
  npm distribution. Rejected.
- **Manual publishing.** Not reproducible and easy to mismatch with the tag.
  Rejected.
- **Download runtimes from GitHub releases at fetch time.** Bypasses npm's
  versioning/integrity; npm is the requested channel. Rejected.

### D12 — Tests and docs

Unit tests use `node:test` and inject filesystem/HTTP/probe seams: manifest
and root resolution, arg parsing, pack determinism/exclusions/cap, footer
vector, runtime resolution and version mismatch, cache paths, dev-server
endpoints, and `doctor` reports. The e2e suite uses a fixture project that
quits after a frame and a locally staged runtime; it must not need network.
The web export test asserts the static files and archive; full WebGL browser
verification remains the engine's existing web/golden harness, not this CLI
suite.

ADR 0078 records the package split, one-way dependency, JS footer mirror,
versioning, web server model, and repo placement, with rejected alternatives.
`cli/README.md` documents install, commands, project layout, signing order,
and the Windows console caveat. Root `README.md` gains a quick start; 
`CONTRIBUTING.md` gains CLI development/test/publish steps; the ADR index and
the `AGENTS.md` repo map get pointers. `docs/js-api.md`, `docs/api/`, and
`gallery/src/api/efx.d.ts` are untouched.

## Risks / Trade-offs

- **Linux glibc baseline** — a player built on `ubuntu-latest` will not run on
  older distributions. → Document the minimum, surface it in `doctor`, and
  consider an older build container as a follow-up; this change does not
  alter the player build.
- **Windows console window** — a double-clicked `.exe` shows a console. →
  Document it; a GUI-subsystem variant with `AttachConsole` is future work.
- **macOS/Windows signing** — appended bytes invalidate existing signatures;
  artifacts are unsigned. → Document that signing/notarization must run after
  export; do not pretend cross-host signing works.
- **Optional dependency omitted** — `--omit=optional` or an unsupported host
  has no runtime. → Lazy fetch the exact version or print an actionable
  install command.
- **Fetch depends on npm** — pnpm/yarn-only environments may not provide the
  npm CLI. → Detect and instruct; a future registry/tar path can remove the
  dependency without changing the spec.
- **CLI/runtime version skew** — a project override can differ from the
  bundled web assets and type document. → Warn on `run --web`, use the exact
  version for native/export, and gate on the payload format version.
- **C/JS footer drift** — two implementations of the format. → Shared test
  vector plus an e2e artifact boot with the real player.
- **Type collision with `@types/node`** — the ambient `require`/`module`
  declarations conflict. → Isolated template `types: ["efx-cli"]` and a README
  note; do not mix Node types in a game project.
- **Watcher reliability** — recursive `fs.watch` varies by platform. →
  Debounce, ignore transient reads, and fall back to a short polling scan if
  the platform watcher fails.
- **Payload memory** — the player holds the whole zip, capped at 256 MiB. →
  Reuse the engine cap and report it before export.
- **Supply chain** — runtime packages are executable code. → Exact versions,
  npm integrity, no lifecycle scripts, provenance on publish, and no
  `latest` from development refs.
- **CI cost** — the CLI adds a job and e2e time to the tag gate. → Keep the
  Linux e2e as the gate, run unit tests elsewhere, and cache npm installs.

## Migration Plan

1. Land `cli/`, templates, docs, ADR 0078, and the CI jobs. No existing
   runtime or release behavior changes; the player and gallery remain usable.
2. Add the tag-time `publish-npm` job. The next `v*` tag publishes the runtime
   packages at the tag version and the CLI at its package version; the existing
   GitHub archives continue unchanged.
3. Verify `npx efx-cli new`/`run` against the published packages on a clean
   machine, and verify an exported artifact boots from an unrelated directory.
4. Rollback: disable the publish job or deprecate the npm packages; the engine
   and its release archives are unaffected. npm versions are immutable, so
   prefer deprecation over unpublishing.
5. Future extraction: move `cli/` to its own repository, publish it from
   there against the same runtime packages and ADR 0077 format, and leave the
   engine as the runtime/format producer. No spec or format change is needed
   for the move.

## Open Questions

None. The remaining choices (default port 5173, unscoped package names, `all`
covering native targets only, plain-JS implementation, CLI publishing from
engine tags first) are recorded above and can be revisited without changing
the specs or the artifact contract.
