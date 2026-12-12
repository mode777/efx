# 0078 — The developer CLI is an independent npm consumer of runtime packages

Status: Accepted (2026-12, change `project-cli`)

Supports: vision.md (a game is a resource root; no per-game build step);
ADR 0007 (player run modes); ADR 0008 (Node is not a game-script dependency);
ADR 0011/0012 (no new script-visible resource surface); ADR 0020 (the
four-target gate); ADR 0023 (tag-triggered releases, amended here); ADR 0030
(one engine instance per document, no live reset); ADR 0031 (dir/zip resource
provider); ADR 0077 (standalone payload envelope).

## Context

F16 made a game distributable as one artifact, but creating, running,
previewing, packing, and exporting a project still requires knowing the CMake
build, the player's run modes, and the payload recipe. The requested product
is an optional development tool delivered through npm, with the prebuilt
player binaries also distributed through npm — the producer/consumer split
Electron uses between its runtime distribution and its packager.

The engine is C11 with no Node runtime dependency; game scripts are pure ES6
with no browser/Node access (ADR 0008). The CLI is a host-side developer tool,
not a script dependency, and must never be needed to run a player or a game.
The release gate already builds every native player and the Emscripten web
bundle on version tags (ADR 0023).

## Decision

- **Independent package, independent version.** `cli/` is `efx-cli` with the
  `efx` bin, Node >= 20, ESM, and no runtime dependencies. It has its own
  semver, tests, and publish step; it never imports engine sources, links
  `efx_core`, or ships quickjs. The package boundary is artifact-only, so it
  can move to its own repository later without an engine change.
- **One-way dependency on published artifacts.** The engine publishes
  `efx-player-<os>-<arch>` packages containing only the prebuilt player, plus
  the Emscripten web assets and the canonical `efx.d.ts`, on `v*` tags. The CLI
  declares the host runtime as an `optionalDependency` at its pinned engine
  version, fetches other targets on demand into a per-user cache through the
  npm CLI, and rejects version or payload-format mismatches. No postinstall
  downloader, GitHub-release scrape, or unverified transfer.
- **The CLI mirrors the payload record, not the engine.** `export` writes the
  ADR 0077 envelope in JavaScript (`payload_size`, format version 1, zero
  flags, trailing `EFXPKG1\0`). `src/resource/payload.c` remains authoritative;
  a committed byte vector and an end-to-end artifact boot guard against drift.
  The CLI never invokes or requires `efx_pack`.
- **Project layout is tooling outside the root.** `efx.json` holds
  `name`/`root`/`build`/`exclude`/`player`; `game/` is the resource root;
  `package.json` exists only for npm scripts and the CLI dev dependency. A
  bare directory containing `main.js` remains a valid project. The TypeScript
  template emits CommonJS into the root through the `build` hook.
- **Commands are host orchestration.** `new`/`init` scaffold, `run` spawns the
  host player directly and forwards streams/signals/exit status, `run --web`
  packs the root on start and on change and reloads the page, `pack` writes a
  deterministic store-only zip, `export` stages per-target artifacts from
  prebuilt bytes, and `doctor` reports environment/runtime/project checks.
- **Web preview is a reload loop.** The dev server serves a same-origin page,
  the bundled web player, and the generated archive through the existing
  `__efx_assets` channel; a change rebuilds and reloads into a fresh document.
  It does not add a live script swap or reset API (ADR 0030), and it rejects
  the desktop-only `--repl`/`--script` modes.
- **Export never compiles or signs.** Outputs are per-target directories:
  `<name>.exe`, `<name>`, `<name>.app`, and a static `web/` site. Signing must
  happen after export because appending the payload invalidates an existing
  Mach-O or Authenticode signature. The Windows artifact is a console binary;
  that is documented, not hidden.
- **Node is developer tooling, not a script dependency.** ADR 0008's rule
  continues to bind game scripts and the shipped player. The CLI joins the
  gallery tooling as a host-side user of Node; it is never loaded by scripts
  and is not required to run a game.
- **npm is a second release surface.** Runtime packages are published at the
  tag version and the CLI at its own package version, with provenance, public
  access, and tag-only triggering. The existing GitHub release archives are
  unchanged. Manual/dev gate runs never move `latest`.

No script-facing API is added or changed, so ADR 0011/0012 have no new
unmanaged resource surface: the CLI reads/writes host files and spawns the
player; it never enters the script runtime.

## Consequences

- A developer can go from an empty directory to a running game with
  `npx efx-cli new`, `npm start`, and `npm run web`, and can ship a standalone
  artifact with `efx export` without a compiler or CMake knowledge.
- The player and its release archives remain usable without the CLI; the CLI
  can be removed or upgraded independently.
- Each CLI release pins one runtime version. New engine releases do not force
  a CLI release; projects opt into a newer compatible runtime through
  `efx.json`. `run --web` and the bundled types stay on the CLI's version, so
  a project that overrides the native runtime sees a documented web/types
  mismatch.
- The runtime packages are executable code; exact versions, npm integrity,
  tag-only publishing, and provenance are the supply-chain controls. The CLI
  package itself remains dependency-free at runtime.
- Linux glibc baseline, Windows console behavior, and post-export signing are
  packaging concerns documented by the CLI; this ADR does not change the
  player build or its signing policy.
- Moving the CLI to its own repository is a release/CI move, not a format or
  engine change.

## Rejected alternatives

- **Implement the CLI in C** — a native tool would only run on its build host,
  defeating `export` for other targets from one machine; npm/npx is already
  the delivery mechanism, and the CLI is orchestration, not rendering.
- **Put the CLI in the repository root package** — the root name is taken and
  the root manifest is tooling metadata with no `files` allowlist; mixing the
  engine and the dev tool couples their release surfaces.
- **Make the CLI a dependency of the player or game** — violates the optional
  tool and the zero-Node rule for game scripts, and forces Node on runtime
  users.
- **Download runtime packages from GitHub release assets** — bypasses npm's
  versioning/integrity model and the requested distribution channel.
- **A postinstall downloader (Electron's model)** — install-time scripts,
  network failures, and offline/audit friction; optionalDependencies plus a
  lazy exact-version fetch are more npm-native.
- **Compile the player per export target** — requires per-platform toolchains
  and SDKs; export only combines prebuilt bytes.
- **Ship or invoke `efx_pack` in the CLI** — a second native binary per
  platform, host-only, and unnecessary for a 24-byte record.
- **Hot reload/live script swap** — requires the resource/hook teardown ADR
  0030 explicitly avoids; a reload is the reset.
- **A separate repository immediately** — the artifact contract is stable
  enough, but splitting while the command surface is still settling costs
  cross-repo artifact fetching for every local test; the package boundary
  makes extraction mechanical later.
- **A `--game <zip>` input and native watch/restart in the first cut** —
  useful extensions, but they do not change the artifact contract and can
  follow once the project workflow is proven.
