# Tasks

## 1. Package foundation

- [x] 1.1 Create `cli/package.json` for `efx-cli` (`bin.efx`, `type: module`, `engines.node >= 20`, MIT, `files` allowlist, `scripts.test`, `scripts.stage`) and generate `cli/package-lock.json` with `npm --prefix cli install --package-lock-only`; verify `npm --prefix cli pack --dry-run --json` lists only the intended bin/lib/templates/web/type/license files.
- [x] 1.2 Add `cli/bin/efx.js` and `cli/lib/cli.js` with `util.parseArgs` command dispatch, `--help`, `--version`, and unknown-command/error exit conventions; verify with `node --test cli/test/cli.test.js`.
- [x] 1.3 Add `cli/lib/platform.js` for target ids (`linux-x64`, `linux-arm64`, `win32-x64`, `darwin-arm64`, `darwin-x64`, `web`), `macos` alias rules, runtime package names, binary/extension names, and per-OS cache directories; verify with unit tests covering every target and a path with spaces.
- [x] 1.4 Add shared command context (project root, manifest, logger, exit codes) used by all commands; verify a `--help` smoke test exits 0 and an unknown command exits non-zero with a usage hint.

## 2. Project model and scaffolding

- [x] 2.1 Implement `efx.json` parsing/validation and resource-root resolution: explicit `root`, default `game`, bare directory containing `main.js`, and clear errors for a missing/ambiguous root; verify with unit tests for manifest, bare-folder, missing-`main.js`, and escaping-root cases.
- [x] 2.2 Implement `efx new <dir>` with `blank`, `3d`, and `ts` templates, `--template`, `--no-install`, and refusal to overwrite a non-empty directory; verify the generated trees with unit tests and `npm --prefix cli test`.
- [x] 2.3 Implement `efx init [dir]` for an existing resource root, adding `efx.json`/`package.json` scripts without rewriting `main.js`; verify with a fixture tree and a test asserting unchanged game bytes.
- [x] 2.4 Add `cli/scripts/stage-types.mjs` to copy the canonical `gallery/src/api/efx.d.ts` into the staged CLI package and to fail if the copies differ; add a `--check` mode; verify the check passes on the current declaration and fails on a mutated temp copy.
- [x] 2.5 Add the TypeScript template and a fixture typecheck using the CLI's `typescript` devDependency: `module: CommonJS`, `target: ES2020`, `esModuleInterop`, `verbatimModuleSyntax`, `types: ["efx-cli"]`, `src/` to `game/` emit; verify `tsc --noEmit` on the fixture and that the compiled `game/main.js` runs.
- [x] 2.6 Implement the manifest `build` hook used before `run`, `run --web`, and `export` (cwd project root, inherited streams, non-zero stops the command); verify with a fixture command that writes a file and one that exits non-zero.

## 3. Runtime resolution and npm distribution

- [x] 3.1 Implement runtime resolution order: `--player`/`EFX_PLAYER_BIN` override, installed host `optionalDependency`, cache, then on-demand fetch; verify exact-version/format checks and clear mismatch errors with unit tests using fake package directories.
- [x] 3.2 Implement the on-demand fetch through the npm CLI into an isolated cache prefix with `--no-save --ignore-scripts --no-audit --no-fund`, cleanup on failure, and offline cache reuse; verify with a fake `npm` executable on `PATH` (success, failure, cached) so tests need no network.
- [x] 3.3 Add `cli/scripts/stage-packages.mjs` to generate `dist/npm/efx-player-<platform>` packages (binary, `os`/`cpu`, license/notice, no scripts) and `dist/npm/efx-cli` (bin, lib, templates, web assets, `efx.d.ts`, optional dependencies, stamped `playerVersion`); verify each staged directory with `npm pack --dry-run --json`.
- [x] 3.4 Add tarball content checks for both package kinds: runtime binary present and executable, CLI bin/templates/web/types present, no `build/`, `.git`, secrets, or repository-only files; verify the checks fail on an injected stray file and pass on the staged output.

## 4. Native run

- [x] 4.1 Implement `efx run [dir]`: resolve root, run the optional build hook, spawn the player directly without a shell, inherit stdio, forward SIGINT/SIGTERM, and exit with the child status; verify with a fake player that prints its argv and exits with a chosen code.
- [x] 4.2 Implement `--script <file>`, `--repl`, and arguments after `--`, and reject `--web` combined with those native-only modes; verify each form with the fake player and assert the reconstructed argv.
- [x] 4.3 Add actionable diagnostics for a missing runtime package, omitted optional dependency, wrong-platform binary, missing `main.js`, and a windowed run without a display on Linux; verify the messages and non-zero exits with unit tests.
- [x] 4.4 Add the local-player seam (`--player`/`EFX_PLAYER_BIN`) for tests and advanced use, and make the e2e suite use it; verify the seam does not change the normal optional-dependency path.

## 5. Deterministic pack

- [x] 5.1 Port the store-only deterministic zip writer from `gallery/scripts/lib/zip.mjs` into `cli/lib/zip.mjs` with attribution and tests for CRC32, local/central records, sorted entries, and the fixed timestamp; verify the output archive opens in the native player.
- [x] 5.2 Implement the root walk with built-in exclusions, manifest `exclude` globs, symlink resolution restricted to the root, `main.js` presence, and the 256 MiB cap; verify with fixtures for each exclusion, an escaping symlink, a missing entry, and an oversized input.
- [x] 5.3 Implement `efx pack [dir]` writing `dist/<name>.zip` atomically and excluding its own output; verify two runs on unchanged inputs are byte-identical with `cmp`.
- [x] 5.4 Verify a packed archive runs as a native zip resource root with the built player; add this to the Linux e2e fixture.

## 6. Web development server

- [x] 6.1 Add `cli/web/dev.html` (or a generated page) that sets `globalThis.__efx_assets` and `Module.locateFile`, loads the bundled `player_web.js`, and reports `console.error`/`window.onerror` to a log endpoint; verify the served HTML contains the archive and asset channels.
- [x] 6.2 Implement the HTTP server for `/`, `/player/*`, `/game.zip`, `/__efx/events`, `/__efx/log`, and 404s, with localhost binding by default and `--port`/`--host`/`--open`/`--no-open`; verify with `fetch` integration tests and a port-collision error.
- [x] 6.3 Implement the watcher: debounce resource/manifest changes, rebuild the archive, bump the revision, and emit an SSE `reload`; verify a test edits a file and observes a reload and a changed archive hash.
- [x] 6.4 Reject `--repl` and `--script` with `--web` before starting the server; verify the diagnostic and that no port is bound.
- [x] 6.5 Verify the browser path with the existing headless web harness or a manual browser check: the page boots the fixture, the archive loads, and a change reloads into a fresh instance; record the command used. (Verified with Chrome headless on the verification server against the dev server: the game logged `cli-web-ok`, the canvas was 800x600, and a resource edit produced a second boot after reload.)

## 7. Standalone export

- [x] 7.1 Implement the JavaScript payload writer and validator exactly per ADR 0077 (little-endian size/version/flags, trailing `EFXPKG1\0`, 256 MiB cap) and a committed footer test vector; verify exact 24-byte output for a known size and rejection of bad magic/version/flags/size.
- [x] 7.2 Implement export staging: resolve every requested runtime before writing, produce per-target output directories, validate artifact names, and remove staging on failure; verify no partial artifact after a simulated fetch failure.
- [x] 7.3 Implement the Linux and Windows native artifacts (player bytes + zip + footer, executable bit on POSIX, no signing/icon) and verify the macOS `.app` skeleton and `Info.plist` keys match the `efx_pack` contract.
- [x] 7.4 Add an e2e test that exports the host artifact, moves it to an unrelated working directory, and runs it with no arguments under Xvfb using a fixture game that quits; verify stdout and exit 0.
- [x] 7.5 Implement `--platform web` static output (`index.html`, bundled web player assets, `game.zip`) with no SSE; verify the directory plus archive contents and, if feasible, load it with the headless browser harness.
- [x] 7.6 Implement cross-target export, `--platform all` for published native targets, the `macos` alias, and unsupported-target errors; verify with fake runtime packages and assert the exact target list in the error.
- [x] 7.7 Verify byte-for-byte parity with `efx_pack` on a fixture (same player, zip, name, platform) unless the design-approved per-target directory layout differs; record the comparison and any intentional difference.

## 8. Diagnostics

- [x] 8.1 Implement `efx doctor [dir]` with Node/platform/arch, CLI and pinned runtime versions, player package/binary path and executable status, cache location, resource root/`main.js`, Linux display, and port availability; verify with injected probes for healthy and fatal cases.
- [x] 8.2 Verify `doctor` exits non-zero for a missing runtime or invalid project and zero for a healthy fixture; cover both in unit tests.

## 9. CI and release

- [x] 9.1 Add a `cli` unit job on Ubuntu, Windows, and macOS running `npm --prefix cli ci` and `npm --prefix cli test`; verify the workflow YAML parses and the job runs on a dispatched branch.
- [x] 9.2 Add a Linux e2e job needing `native` that downloads the built player artifact, stages a local runtime package, and runs `new`/`run --script`/`pack`/`export` + boot/`run --web`/`doctor`; verify it passes on a dispatched gate run.
- [x] 9.3 Add `npm pack` content checks to CI for the staged runtime and CLI packages; verify a tampered fixture fails and the real staging passes.
- [x] 9.4 Add a `publish-npm` job on `v*` tags (`needs: [native, emscripten, cli]`, `id-token: write`, `NPM_TOKEN`) that stages packages, stamps the runtime version from the tag, publishes runtimes before the CLI with `--provenance --access public`, and skips existing versions; verify a dry run on a non-tag ref publishes nothing.
- [x] 9.5 Verify manual/dev gate runs never move `latest` and the existing GitHub release archive/job behavior is unchanged; inspect the workflow diff and the release job dependencies.

## 10. Documentation and decisions

- [x] 10.1 Write `docs/decisions/0078-cli-and-npm-distribution.md` per `TEMPLATE.md` (independent Node CLI, one-way artifact dependency, platform packages, versioning, JS footer mirror, web dev server, repo extraction path, rejected alternatives) and add it to `docs/decisions/README.md`; verify the index row and ADR links resolve.
- [x] 10.2 Write `cli/README.md` covering install, `new`/`init`/`run`/`run --web`/`pack`/`export`/`doctor`, project layout, signing-after-export, the Windows console caveat, the `types`/`@types/node` caveat, and the extraction note; verify every documented command matches `efx --help`/`--version`.
- [x] 10.3 Update the root `README.md` quick start, `CONTRIBUTING.md` (CLI development, tests, staging, publishing), and the `AGENTS.md` repo map with a pointer to `cli/`; verify no per-change history is added and all links resolve.
- [x] 10.4 Confirm no `docs/js-api.md`, `docs/api/`, or `gallery/src/api/efx.d.ts` change is needed and state that in the ADR; if any generated docs are touched, run `npm --prefix gallery run docs:check` and verify it passes.

## 11. Verification

- [x] 11.1 Run `npm --prefix cli ci && npm --prefix cli test` and the Linux e2e suite; verify all unit and integration tests pass without network access.
- [x] 11.2 Run the `npm pack` checks and install the packed CLI tarball into a temporary prefix; verify `efx --version`, `efx new`, and the staged runtime/binary paths work from the installed tarball.
- [x] 11.3 Confirm `git diff --stat` shows no changes under `src/`, `CMakeLists.txt`, `tests/`, or the gallery API type document; run the existing Linux ctest suite (or the next dispatched gate) to verify no engine regression.
- [x] 11.4 Run `npx openspec validate "project-cli" --type change --strict` and verify the change is valid with both capability deltas.
- [x] 11.5 Run the four-target gate on the branch (`gh workflow run ci.yml --ref <branch>`) and iterate Linux → Windows → macOS; verify the CLI jobs and the existing C tests pass before merge.
