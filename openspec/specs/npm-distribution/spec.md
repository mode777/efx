# npm-distribution Specification

## Purpose
Defines how prebuilt EFX player runtimes and the optional `efx-cli`
development tool are published, versioned, resolved, and cached through npm,
so installing a development tool also provisions the correct native player
without compiling the engine or coupling the runtime to Node.

## Requirements

### Requirement: Platform runtime packages

The release process SHALL publish one npm package per supported native target,
named `efx-player-<os>-<arch>` using npm's `process.platform` and
`process.arch` spellings (for example `efx-player-linux-x64`,
`efx-player-win32-x64`, `efx-player-darwin-arm64`). Each package SHALL contain
only the prebuilt player binary for that target, the repository license, and
any required third-party notices. Each package SHALL declare matching `os` and
`cpu` constraints and SHALL NOT require a postinstall script or a compiler.
The `efx-cli` package SHALL declare the host target as an `optionalDependency`
and SHALL NOT declare a dependency on the engine's source, CMake build, or
quickjs.

#### Scenario: Host platform install

- **WHEN** `efx-cli` is installed on a supported host
- **THEN** npm installs the matching `efx-player-<os>-<arch>` package and the
  CLI can spawn its binary without a build step

#### Scenario: Unsupported platform

- **WHEN** a user installs the CLI on a platform or architecture with no
  published runtime
- **THEN** installation either omits the optional package or the CLI reports
  the unsupported target clearly; no incompatible binary is executed

#### Scenario: Runtime package contents

- **WHEN** a platform runtime package is inspected
- **THEN** it contains the player executable plus license/notice files and no
  engine sources, Node wrapper, or development tooling

### Requirement: Exact version pinning

Each `efx-cli` release SHALL pin one engine/runtime version and SHALL request
the same exact version for every target it runs or exports. The CLI SHALL
reject a runtime whose version or payload-format version is incompatible with
the CLI instead of writing or running a mismatched artifact. A project MAY
declare an explicit compatible runtime version in `efx.json`; when it does,
the CLI SHALL use it and SHALL verify compatibility before running or
exporting.

#### Scenario: Pinned host runtime

- **WHEN** a CLI release is installed
- **THEN** its host optional dependency resolves to the exact engine version
  the CLI was released against

#### Scenario: Non-host target

- **WHEN** the CLI exports for a target other than the host
- **THEN** it requests that target at the same exact version, not `latest`

#### Scenario: Incompatible override

- **WHEN** a project pins a runtime version with an unsupported payload format
  or an incompatible engine version
- **THEN** the CLI refuses to run or export and explains the mismatch

### Requirement: On-demand fetch and cache

For a target that is not installed as an optional dependency, the CLI SHALL
fetch the exact runtime package from npm into a per-user cache, verify the
package integrity through npm's normal metadata, and reuse the cached copy on
later runs. The fetch SHALL NOT use a postinstall script, a GitHub-release
scrape, or an unverified download. After a successful fetch, `run` for that
host and subsequent exports SHALL work offline. A failed fetch SHALL leave no
partial binary and SHALL report the registry/target/version that failed.

#### Scenario: First cross-target export

- **WHEN** the CLI needs a runtime that is not installed
- **THEN** it fetches the exact version into the cache and completes the
  export

#### Scenario: Cached reuse

- **WHEN** the same target and version are needed again
- **THEN** the CLI uses the cached runtime without network access

#### Scenario: Failed fetch

- **WHEN** the registry is unreachable or the package is absent
- **THEN** the CLI reports the target and version and produces no partial
  artifact

### Requirement: Tag-only publishing with provenance

Publishing SHALL occur only for release tags matching the repository's
version convention, never for ordinary branch pushes or pull requests. Runtime
packages SHALL be published at the version encoded in the release tag, and the
CLI SHALL be published at its own package version with its runtime pin
updated to that tag's version. Packages SHALL be published with npm provenance
and public access. A version that already exists SHALL be skipped or failed
without overwriting it. Non-release/manual gate runs SHALL NOT publish a
`latest` tag.

#### Scenario: Release tag publishes runtimes

- **WHEN** a `v*` release tag passes the four-target gate
- **THEN** one runtime package per built target is published at that version,
  plus the CLI package

#### Scenario: Manual gate run does not publish

- **WHEN** the gate is dispatched manually for a development ref
- **THEN** no `latest` npm dist-tag is moved

#### Scenario: Existing version

- **WHEN** a package version is already present on the registry
- **THEN** the release job does not overwrite it and reports the condition

### Requirement: Verifiable package contents

The release process SHALL verify each tarball with `npm pack` before
publishing: the platform package contains the expected executable with its
executable bit, the CLI contains its bin entry, templates, web assets, type
document, license, and notices, and no package contains build directories,
secrets, or repository-only files. The CLI package SHALL declare its supported
Node range and SHALL NOT install native build tooling.

#### Scenario: Platform tarball check

- **WHEN** a platform runtime tarball is packed for verification
- **THEN** the player is present and executable and no unrelated files are
  included

#### Scenario: CLI tarball check

- **WHEN** the CLI tarball is packed for verification
- **THEN** the `efx` bin, templates, web player assets, and `efx.d.ts` are
  present and the package can be installed and invoked

### Requirement: Independence from the runtime

The npm distribution SHALL keep the CLI optional: the player package and the
web player SHALL have no dependency on `efx-cli`, Node, or npm at runtime.
Installing a game or running a player SHALL require neither the CLI package
nor the runtime packages' development metadata. The CLI's own version and
release cadence SHALL be independent of the engine's, subject only to its
pinned runtime version.

#### Scenario: Player has no CLI dependency

- **WHEN** a player archive or platform runtime package is installed
- **THEN** it runs without `efx-cli` or Node installed

#### Scenario: Independent CLI version

- **WHEN** the CLI is released with a new UX change but the engine version is
  unchanged
- **THEN** its package version can advance while pinning the same runtime
  version
