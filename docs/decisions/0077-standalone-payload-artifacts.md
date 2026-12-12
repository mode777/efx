# 0077 — Standalone games are a prebuilt player plus an appended payload

Status: Accepted (2026-12, change `standalone-export`)

Supports: vision.md (a game is a resource root; packaging as one artifact);
ADR 0007 (run modes and exit codes; amended here for no-argument boot and
`--repl`); ADR 0016 (loading `main.js` is the implicit init); ADR 0020 (the
four-target gate); ADR 0031 (the dir/zip provider); ADR 0056/0057 (dropped
roots and the archive cap); ADR 0023 (release archives unchanged).

## Context

An EFX game ships as a resource root plus a separate player binary. That is
fine for development but not for distribution: the user needs to know which
binary to run, where the zip is, and that the working directory matters. The
engine already reads a zip synchronously through one pure-C provider and runs
`main.js` after the surface exists, so the missing piece is a packaging
contract and a boot path, not a new runtime.

Appending data to a native executable is portable across PE, ELF, and Mach-O;
none of the loaders interpret trailing bytes. A fixed footer at EOF lets the
player locate the payload without scanning the zip or trusting a sidecar path.

## Decision

- **Envelope.** A standalone artifact is
  `[prebuilt player bytes][game zip bytes][24-byte footer]`. The footer is
  little-endian: `payload_size` (u64), `format_version` = 1 (u32), `flags` = 0
  (u32), magic `EFXPKG1\0` (8 bytes at EOF). The payload starts at
  `file_size - 24 - payload_size`, is non-empty, and is capped at
  `EFX_RESOURCE_MAX_ARCHIVE_BYTES` (256 MiB), shared with dropped archives.
  The zip is copied byte-for-byte; no compression, encryption, or rewriting.
- **Pure decoder.** `src/resource/payload.{c,h}` decodes/validates the footer
  and archive (`main.js` present, readable, unencrypted, not a directory) with
  no player/runtime dependency. A trailer is a payload candidate when the
  magic matches or the remaining fields are a plausible version-1 shape, so a
  plain player reads as "no payload" while a single damaged magic is still a
  diagnostic. `efx_payload_write_footer` is the one canonical writer.
- **Memory root.** `efx_resource_open_memory(data, size, err)` borrows
  caller-owned zip bytes, reuses the existing zip read/path-safety code, and
  never copies or frees the buffer. The caller keeps it valid until close. It
  is part of `efx_core` on all four targets.
- **Desktop boot.** `src/player/payload_self.{c,h}` reads only the executable's
  last 24 bytes and the declared payload region (no full-file read, no mmap,
  no temp file) using `/proc/self/exe` on Linux, `_NSGetExecutablePath` on
  macOS, and `GetModuleFileNameW` + `_wfopen` on Windows. The self-boot is
  compiled out on Emscripten. Precedence: explicit positional root > embedded
  payload; `--script` never inspects the payload; `--repl` without a root
  prefers the payload; capture without a positional root may use it; no
  payload and no root still prints usage. A present-but-invalid payload is a
  diagnostic and exit 1, never usage.
- **Lifetime.** The payload buffer is session-owned and backing storage for the
  memory provider. Teardown and an in-place drop swap close the provider
  before freeing the buffer; a failed swap preflight leaves both untouched.
  The existing `EFX_DROP_SIM_ROOT` / `EFX_SWAP_SIM_ROOTS` seams keep working.
- **Packager.** `efx_pack` (`tools/pack_standalone.c`) is a dependency-free C
  host tool that copies a prebuilt player and a validated game zip, writes the
  footer, and produces `MyGame.exe`, `MyGame`, or a minimal `MyGame.app`
  (`Contents/MacOS/<name>` plus a fixed `Info.plist`). It never compiles,
  signs, or rewrites the inputs. Identical input bytes produce identical
  output; a reproducible game zip remains the producer's responsibility
  (`gallery/scripts/lib/zip.mjs` is the prior art). No cross-compilation:
  the player must already be built for the selected platform.
- **No script surface.** The payload and memory root are host-level. No `efx`
  function, class, property, `js-api` spec, `efx.d.ts`, `docs/api/`, or
  `docs/js-api.md` change accompanies this ADR. No unmanaged resource is
  exposed to scripts, so ADR 0011/0012 have nothing new to cover.
- **ADR 0007 amendment.** Its `--repl` no-root "bare namespace" clause now
  yields to an embedded payload, and no-argument boot is a payload root source.
  The rest of ADR 0007's modes and exit codes are unchanged.

## Consequences

- A game can ship as one native file per desktop platform; it needs no
  launcher, no separate root, no working-directory assumption, and writes no
  temporary file. The web builds keep their existing host/resource-root boot.
- The player holds the whole game zip in RAM while the embedded root is active
  (one copy; the provider borrows it), bounded by the same 256 MiB cap as a
  dropped archive. This is accepted for PS2-era asset sizes.
- Appending bytes to a signed Mach-O may invalidate a signature; artifacts are
  unsigned development output, and any future signing/notarization must run
  after packing. `MyGame.app` is a minimal skeleton: no icon, custom bundle
  version, or hardened-runtime setup.
- A trailer whose magic *and* shape fields are both corrupted is
  indistinguishable from a plain player and reads as "no payload"; the
  no-payload path is then usage rather than a payload diagnostic. The format's
  single EOF marker accepts this ambiguity; the single-field cases are tested.
- The release workflow (ADR 0023) and its player archives are unchanged; a
  future `efx-cli export --standalone` can call the same format and packager.
- F16 is recorded in the roadmap as the standalone-export milestone.

## Rejected alternatives

- **PE resource / Mach-O section / ELF note**: requires linker participation
  and a rebuild per game, breaking the copy-prebuilt-bytes contract.
- **Zip comment or sidecar marker**: the comment is fragile across zip writers
  and has no clean version/flags fields; a sidecar defeats the single artifact.
- **Prepending the payload**: the player must remain the executable entry;
  prepending would force relocation or a stub.
- **Writing the payload to a temp file and calling `efx_resource_open`**:
  violates the no-temp-file requirement and adds cleanup/race concerns.
- **Copying the payload into a provider-owned buffer**: doubles peak memory for
  no isolation benefit; the borrowed lifetime is enforced at the one call site.
- **A launcher/self-extracting shell or PowerShell stub**: platform-specific
  code execution, anti-virus friction, and temp-file extraction.
- **`MACOSX_BUNDLE` at build time**: export must combine prebuilt bytes, not
  relink a player per game.
- **Python/Node packager**: adds a runtime dependency to a C-only build and to
  the native test jobs; Node stays a test launcher, not a general build tool.
- **Signing/notarization in this change**: out of scope; signing after assembly
  is the only correct order and needs platform credentials.
