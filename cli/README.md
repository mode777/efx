# efx-cli

An optional, independent development tool for EFX games. It scaffolds a
project, runs it with the native player, previews it in the browser, packs a
reproducible resource archive, and exports standalone artifacts.

The CLI is **not** part of the player or of a game's runtime. Games remain
plain resource roots with a `main.js`; the player runs them without the CLI,
and game scripts have no Node or browser dependencies.

## Requirements

- Node.js 20 or newer.
- A supported host: Linux x64/arm64, Windows x64/arm64, or macOS x64/arm64.

```sh
npx efx-cli new my-game
cd my-game
npm install
npm start
```

Or add it to an existing project:

```sh
npm install --save-dev efx-cli
npx efx init
```

## Commands

```sh
efx new <dir> [--template blank|3d|ts] [--no-install]
efx init [dir]
efx run [dir] [--script <file> | --repl] [--player <file>] [--no-build] [-- <args>]
efx run [dir] --web [--port <n>] [--host <addr>] [--open|--no-open] [--no-watch]
efx pack [dir] [--out <file|dir>] [--name <name>] [--no-build]
efx export [dir] --platform <target|all> [--arch <arch>] [--out <dir>]
           [--name <name>] [--version <version>] [--player <file>] [--no-build]
efx doctor [dir] [--json] [--port <n>]
```

Targets: `host`, `linux-x64`, `linux-arm64`, `win32-x64`, `win32-arm64`,
`darwin-x64`, `darwin-arm64`, `macos`, `web`, and `all` (the published native
targets of this CLI release).

### Project layout

`efx new` creates:

```
my-game/
  efx.json
  package.json
  game/
    main.js
  README.md
  .gitignore
```

`game/` is the resource root the player sees. `efx.json` holds CLI metadata
and is optional for a directory that itself contains `main.js`:

```json
{
  "name": "my-game",
  "root": "game",
  "version": "0.1.0",
  "build": "npm run build",
  "exclude": ["**/*.psd"],
  "player": "1.2.3"
}
```

`build`, when present, runs before `run`, `run --web`, `pack`, and `export`.
The TypeScript template uses it to emit CommonJS into `game/`.

### Running

`efx run` resolves the player for the host from the CLI's pinned engine
version, spawns it directly, and forwards its standard streams, signals, and
exit status. `--script` and `--repl` map to the player's existing desktop
modes; arguments after `--` pass through. The player is never compiled by the
CLI.

`efx run --web` packs the resource root, serves a same-origin development page
and the web player, and reloads the page when the archive changes. A reload is
the reset; the engine does not support a live script swap. The server binds
`127.0.0.1` by default. `--repl` and `--script` are desktop-only and are
rejected with `--web`.

### Packing

`efx pack` writes a deterministic store-only zip (sorted entries, fixed
timestamp) to `dist/<name>.zip` by default. Project metadata, npm tooling,
version-control data, TypeScript sources/maps, editor noise, and `exclude`
patterns are omitted. The archive is the same shape the player runs as a zip
resource root.

### Exporting

`efx export --platform <target>` fetches the prebuilt runtime for the target
(or uses the host's installed optional dependency), packs the game once, and
writes the ADR 0077 envelope `[player][game zip][24-byte footer]`.

Outputs live under a per-target directory so architectures cannot collide:

```
dist/linux-x64/my-game
dist/win32-x64/my-game.exe
dist/darwin-arm64/my-game.app
dist/web/{index.html,player_web.*,game.zip}
```

The macOS artifact is a minimal `.app` with `Contents/MacOS/<name>` and an
`Info.plist`. `--platform all` covers the published native targets; `web` is
exported separately (or with an explicit comma-separated list).

The CLI never compiles, signs, notarizes, or icons an artifact. **Signing must
happen after export**: appending the payload invalidates an existing Mach-O or
Authenticode signature. On Windows the player is a console executable, so a
double-clicked artifact may show a console window. POSIX executable bits are
set when the export host supports them; exporting a Linux/macOS artifact from
Windows cannot set those bits, so package or copy that output with a tool that
preserves file modes.

### Doctor

`efx doctor` reports the Node version, host target, CLI and pinned player
versions, the player binary and executable status, the runtime cache, the
resolved resource root and `main.js`, Linux display availability, and the dev
server port. It exits non-zero when a fatal check fails; `--json` is available
for tooling.

## Runtime packages and versions

The engine publishes `efx-player-<os>-<arch>` packages containing only the
prebuilt player. `efx-cli` declares the host package as an
`optionalDependency` at its pinned engine version, fetches other targets on
demand into a per-user cache, and never ships a compiler. A project may pin a
different compatible runtime in `efx.json`; the CLI verifies the package and
payload-format version before use.

`run --web` and the bundled ambient types use the CLI's own pinned version. A
project-level runtime override therefore does not change the web player or
type document; use the CLI release that matches the runtime you want.

The package names and the payload format are a public contract; the CLI does
not depend on the engine's source, CMake build, or quickjs.

## TypeScript authoring

The `ts` template uses the ambient declarations shipped with `efx-cli`:

```json
{
  "compilerOptions": {
    "target": "ES2020",
    "module": "CommonJS",
    "types": ["efx-cli"],
    "strict": true,
    "esModuleInterop": true,
    "verbatimModuleSyntax": true,
    "rootDir": "src",
    "outDir": "game"
  }
}
```

Keep the game project free of `@types/node`: the engine's `require`, `module`,
and `exports` are module-scoped script facilities, and the Node declarations
conflict with them. Game scripts are compiled to CommonJS; they do not run
under Node and cannot import npm packages.

## Development

```sh
npm --prefix cli ci
npm --prefix cli test
npm --prefix cli run stage:types
npm --prefix cli run stage:web     # needs EFX_WEB_BUILD or ../build-web
npm --prefix cli run stage         # stage npm package directories
```

`stage` expects prebuilt player binaries via
`--player <target>=<path>` and a `--version`; the release workflow supplies
both from the four-target gate. `check-packages` verifies the staged tarball
contents.

## Repository placement

The CLI is an independent package inside the EFX repository for now, with its
own version, tests, and release step. It consumes published runtime packages
and the versioned payload format, so moving it to its own repository later is
a packaging change, not an engine change.
