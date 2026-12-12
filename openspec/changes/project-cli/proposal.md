# Proposal

## Why

The engine can now package a standalone game (F16/ADR 0077) and run games
natively and in the browser, but there is no supported developer workflow:
starting a project, running it, previewing it in the browser, packing a
reproducible archive, and exporting it for another platform all require
CMake/build knowledge and hand-written commands. The requested model is an
optional, independent developer tool delivered through npm, with the prebuilt
player binaries also distributed through npm — the same producer/consumer
split Electron uses for its runtime and packager.

## What Changes

- Add an independent `cli/` npm package, `efx-cli` (bin `efx`), targeting
  Node >= 20 and ESM. It is a development tool (`npx` or a project
  `devDependency`), never a runtime dependency of the player or a game.
- Add the commands:
  - `efx new` / `efx init` — scaffold or declare a project (`efx.json`,
    `package.json`, `game/`, starter templates including TypeScript).
  - `efx run` — resolve the host platform player and run the project; pass
    through `--script`, `--repl`, and player arguments.
  - `efx run --web` — pack the resource root on start and on change, serve the
    web player and a same-origin dev runner, and reload on change (no live
    hot-swap).
  - `efx pack` — produce a deterministic zip of the resource root.
  - `efx export` — combine a prebuilt target runtime and the packed game using
    the ADR 0077 footer, producing `.exe`, an ELF executable, or `MyGame.app`;
    fetch non-host runtimes on demand; never cross-compile or sign.
  - `efx doctor` — report environment, runtime-package, project, display, and
    dev-server diagnostics.
- Add npm platform packages `efx-player-<os>-<arch>` containing only the
  prebuilt player. `efx-cli` declares host `optionalDependencies` and fetches
  other targets on demand into a cache, pinned to the CLI's engine version.
- Mirror the 24-byte payload writer in JavaScript against the authoritative
  `standalone-export` format; add a shared test vector and an e2e
  pack-and-boot check so the C and JS writers cannot drift.
- Add templates, documentation, ADR 0078, and the CI/release plumbing that
  publishes the runtime packages and the CLI on `v*` tags (tarball checks and
  a dry run in this change; actual publishing needs release credentials).
- No engine, player, or script API changes.

## Capabilities

### New Capabilities

- `project-cli`: the independent, optional developer CLI — package identity,
  project scaffolding and layout, native run, web dev server, deterministic
  pack, standalone export, diagnostics, and cross-platform behavior.
- `npm-distribution`: the npm distribution contract for prebuilt runtimes and
  the CLI — platform package names and contents, version pinning, host
  resolution and on-demand fetch, integrity, and tag-only publishing.

### Modified Capabilities

- None. The CLI consumes `standalone-export` (payload envelope),
  `resource-loading` (zip resource root), and the web host's entry/asset
  channels without changing their requirements. `player-runtime` and
  `verification` behavior is unchanged; the CLI has its own test suite.

## Non-goals

- No changes to the C player, engine core, script API, `efx.d.ts`,
  `docs/api/`, `docs/js-api.md`, shaders, fixed limits, or the rule that game
  scripts have zero browser/Node dependencies.
- No signing, notarization, icons, custom window title/size, or a Windows
  GUI-subsystem variant; the existing console behavior is documented.
- No web embedding SDK/component (`efx-web`), no live hot-swap (reload only),
  and no in-browser REPL.
- No cross-compilation; export only copies prebuilt bytes.
- No actual npm publish in this change (workflow, `npm pack` checks, and a dry
  run only; publishing is a tag-time credentialed step).
- No repository split now: `cli/` is an independent package inside this repo
  with its own version and release workflow. Moving it to its own repository
  is a future change once the interface is stable.
- No gallery changes.

## Docs / ADR

- New ADR `docs/decisions/0078-cli-and-npm-distribution.md` recording the
  independent Node CLI, the one-way artifact dependency, platform packages,
  independent versioning, the JavaScript footer mirror, the web dev-server
  model, and the repo-placement/exit path. It amends ADR 0023's release
  surface and clarifies ADR 0008 (Node remains a test/dev-tool launcher, never
  a game-script dependency).
- New `cli/README.md`; update the root `README.md` (Get EFX / quick start),
  `CONTRIBUTING.md` (CLI development, tests, publishing), and
  `docs/decisions/README.md` (ADR index); add `cli/` to the `AGENTS.md` repo
  map as a pointer only.
- No `docs/js-api.md`, `docs/api/`, or `gallery/src/api/efx.d.ts` changes.

## Impact

- New `cli/` tree with its own `package.json`/lockfile, sources, templates,
  tests, and README.
- New CI job(s): CLI unit tests on the three desktop OSes, a Linux e2e job
  (native run, pack, export, artifact boot, web server asset check), and
  `npm pack` content checks; tag-time publishing of `efx-player-*` and
  `efx-cli` from the existing release workflow.
- Generated npm metadata for platform packages from the existing native build
  artifacts; no CMake or engine source changes and no new native dependencies.
- Users gain `npx efx-cli new`, `npm start`, browser preview, and
  cross-platform export. The player remains fully usable without the CLI.
