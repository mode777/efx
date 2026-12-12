# Design

## Context

See `proposal.md` — Why. The current state that shapes the approach:

- **Run modes** live in `src/player/player.c` (ADR 0007): usage when `argc < 2`,
  `--script <file> [--root]`, `--repl [<root>]`, `--capture-frame` /
  `--capture-output` before an optional positional root, and the windowed
  `run_root_mode`. `run_root_mode` opens the root, reads `main.js`, and defers
  evaluation to `on_init_root` so the surface exists before entry code
  (ADR 0016).
- **The session and swap** are ADR 0057: one `efx_player_session` owns the
  runtime, provider, current/pending root, and the test-only
  `EFX_SWAP_SIM_ROOTS`; a drop is validated, then the old runtime is destroyed
  before the old provider is closed and the new root opens.
- **The provider** (`src/resource/resource.{c,h}`) has one `struct
  efx_resource` with a root string, `is_zip`, and an `mz_zip_archive`. Zip-file
  roots use `mz_zip_reader_init_file`; reads use
  `mz_zip_reader_locate_file` + `mz_zip_reader_extract_to_mem`. miniz's
  `mz_zip_reader_init_mem` borrows the caller's buffer. `EFX_RESOURCE_SOURCES`
  is part of `efx_core` on every target, including Emscripten.
- **Archive limits**: the dropped-root path in `player.c` rejects an archive
  above `EFX_DROP_MAX_ARCHIVE_BYTES` (256 MiB), with an `EFX_DROP_MAX_BYTES`
  test-only override. The provider itself has no cap; miniz decompresses whole
  entries into memory.
- **Packaging prior art**: `gallery/scripts/lib/zip.mjs` already writes
  deterministic stored zips (fixed timestamp, sorted names, hand-rolled CRC),
  and the gate packages the player per target (ADR 0023). There is no
  standalone artifact tool yet.
- **Accepted-ADR conflict**: ADR 0007 says that `player --repl` with no root
  "start[s] with the bare namespace". This change makes REPL prefer an
  embedded payload when one exists. Resolution: keep ADR 0007 as the run-mode
  record but add an amendment note to it, and let the new ADR 0077 own the
  payload-boot rule. No other accepted ADR conflicts: ADR 0016's
  surface-before-entry order is preserved, ADR 0031's provider is extended
  (not replaced), ADR 0056's archive cap is reused, ADR 0057's swap ordering is
  preserved, and ADR 0023's release archives are unchanged.

## Goals / Non-Goals

**Goals:**

- Make the envelope decoder pure C that can be tested against synthetic
  buffers without a player, filesystem, GPU, or quickjs.
- Read only the executable trailer and payload bytes, never the whole
  executable, and never write a temporary file.
- Keep every existing invocation (explicit root, `--script`, golden capture)
  behaviorally unchanged when no payload is present.
- Keep the memory root and decoder in `efx_core` for all four targets while
  confining the self-executable logic to desktop.

**Non-Goals:**

- A general CLI, archive rewriter, installer, or self-updater.
- Signing/notarization, icons, custom window title/size, or bundle metadata
  beyond the minimal macOS skeleton.
- Compression, encryption, obfuscation, hot-swap of an embedded payload, or
  web standalone export.
- Changing the provider's zip semantics, the script API, the renderer, or the
  release workflow.

## Decisions

### D1 — Keep the proposed appended envelope unchanged

The artifact is `[prebuilt player bytes][game zip bytes][24-byte footer]`, with
the exact layout in the `standalone-export` spec. The footer is little-endian
by definition, independent of host endianness. The payload offset is
`file_size - 24 - payload_size`, computed in `uint64_t` with overflow checks.
`payload_size` must be in `(0, 256 MiB]`, the offset must be `> 0`, and the
region must end exactly at the footer. `flags` stays reserved at `0` and
`format_version` is `1`.

Why append: the player's executable format is untouched, no relocations or
section rewriting are needed, the packager only copies bytes, and the footer
can be found with a 24-byte read at EOF. Why a fixed footer instead of a zip
comment: a zip comment is at most 64 KiB, requires locating the central
directory, and mixes the game archive's own metadata with the envelope. Why not
prepend: the player must be the executable's entry, and prepending would force
relocation or a stub.

Rejected alternatives:

- **PE resource / Mach-O section / ELF note**: requires linker participation,
  platform-specific embedding code, and a rebuild per game; breaks the
  "copy prebuilt bytes" contract and complicates signing.
- **Zip archive comment as the marker**: fragile across zip writers and
  rewrites; no clean place for the version/flags fields.
- **Separate sidecar file**: defeats the single-artifact goal.
- **Changing the 24-byte layout**: no benefit found; the layout already covers
  size, version, flags, and magic with a fixed read.

### D2 — A pure decoder with footer and archive stages

New `src/resource/payload.{c,h}` exposes:

```c
typedef enum {
    EFX_PAYLOAD_NONE = 0,       /* no plausible trailer */
    EFX_PAYLOAD_OK,
    EFX_PAYLOAD_ERR_TRUNCATED,  /* file smaller than a footer */
    EFX_PAYLOAD_ERR_MAGIC,
    EFX_PAYLOAD_ERR_VERSION,
    EFX_PAYLOAD_ERR_FLAGS,
    EFX_PAYLOAD_ERR_SIZE,
    EFX_PAYLOAD_ERR_LIMIT,
    EFX_PAYLOAD_ERR_RANGE,
    EFX_PAYLOAD_ERR_ARCHIVE,
    EFX_PAYLOAD_ERR_ENTRY,
    EFX_PAYLOAD_ERR_IO,
    EFX_PAYLOAD_ERR_NOMEM
} efx_payload_status;

typedef struct {
    uint64_t offset;
    uint64_t size;
    uint32_t version;
    uint32_t flags;
} efx_payload;

efx_payload_status efx_payload_decode_footer(const uint8_t footer[24],
                                             uint64_t file_size,
                                             efx_payload *out);
efx_payload_status efx_payload_validate_archive(const uint8_t *data,
                                                 size_t size);
const char *efx_payload_status_message(efx_payload_status status);
```

`decode_footer` validates the envelope arithmetic only. `validate_archive`
opens the region with `mz_zip_reader_init_mem`, locates `main.js`, rejects
directory and encrypted entries, and extracts it through a discard callback so
the compressed stream and CRC are proven readable without holding the file in
memory. Splitting the stages keeps the math testable without a zip and the zip
testable without a player, and lets the player read only 24 bytes before
deciding whether a payload exists.

**No-payload vs bad-magic.** A normal player's trailing bytes must not be
reported as a broken payload. The decoder treats a trailer as a payload
candidate when either the magic matches, or the remaining fields form a
plausible version-1 envelope (`version == 1`, `flags == 0`, `0 < size <= cap`,
valid offset/range). A candidate with damaged magic returns
`EFX_PAYLOAD_ERR_MAGIC`; a trailer that is not a candidate returns
`EFX_PAYLOAD_NONE`. A file whose magic *and* shape fields are both corrupted is
indistinguishable from a plain player and reads as `NONE`; this is documented
as the accepted cost of a marker-at-EOF format. Tests pin both a
single-damaged-magic trailer (error) and random trailer bytes (none).

Rejected alternatives:

- **One decoder over the whole file**: forces reading the entire executable
  into memory and prevents the stream-friendly self-reader.
- **Only the player validates the zip**: leaves corruption diagnostics
  untestable without a built artifact and duplicates the zip walk.
- **A checksum over the payload**: adds a second integrity mechanism without
  addressing the "is there a payload at all" signal; the zip already has CRCs.

### D3 — Desktop self-reader reads the trailer, then the payload

New `src/player/payload_self.{c,h}`, compiled into the windowed player only,
with the implementation wrapped in `#if !defined(__EMSCRIPTEN__)`:

- Linux/BSD: open `/proc/self/exe` directly.
- macOS: `_NSGetExecutablePath` (inside a `.app` this is
  `Contents/MacOS/<name>`) then `fopen`.
- Windows: `GetModuleFileNameW(NULL, ...)` then `_wfopen`; 64-bit
  `_fseeki64`/`_ftelli64`.
- POSIX uses `fseeko`/`ftello` with the existing `_POSIX_C_SOURCE=200809L`
  definition.

The reader seeks to EOF, reads the last 24 bytes, calls `decode_footer`, and
— only on `EFX_PAYLOAD_OK` — allocates `payload_size` bytes and reads that
region. A failure to open or seek/tell the executable is treated as
`EFX_PAYLOAD_NONE` (a plain player keeps its usage behavior); a failure to read
a payload region whose footer already validated is `EFX_PAYLOAD_ERR_IO` and a
diagnostic. No mmap and no temp file.

Rejected alternatives:

- **`argv[0]`**: may be relative, a bare name, or a symlink, so it violates the
  no-cwd-assumptions requirement.
- **`mmap`/`MapViewOfFile`**: platform-specific lifetime and page faults for no
  benefit at a 256 MiB cap; a single malloc'd read is simpler.
- **Reading the whole executable**: wastes memory on quickjs + vendor code that
  is not the payload.
- **Failing usage on an unreadable self-path**: makes an ordinary player's
  no-argument behavior depend on how it was launched; treating it as "no
  payload" preserves the existing test contract.

### D4 — The memory root is a borrowing sibling of the zip-file root

`efx_resource_open_memory(data, size, err)` allocates the same
`efx_resource`, sets `is_zip = 1`, a new `is_memory = 1`, and calls
`mz_zip_reader_init_mem` over the caller's range. `root` stays `NULL`;
`efx_resource_close` ends the miniz reader and frees only the struct. Reads use
the existing `zip_read` path and `path_is_safe`; nothing in the provider frees
or mutates the buffer. The header states the lifetime contract: the caller
keeps the bytes valid and unmodified until close.

Why a sibling rather than a new provider type: path safety, error codes, zip
extraction, and the synchronous `load*` contract stay in one implementation.
Why borrow rather than copy: the payload is already in memory and capped at
256 MiB; copying it would double peak memory for no isolation benefit, since
the provider is process-private.

Rejected alternatives:

- **Write the payload to a temp file and call `efx_resource_open`**: explicitly
  forbidden by the requirement and leaves cleanup/race concerns.
- **Copy into a provider-owned buffer**: doubles memory; the lifetime contract
  is easy enough to state and enforce at the single player call site.
- **A separate memory-zip implementation**: duplicates every path rule and
  error mapping.

### D5 — Payload boot is a root source, not a new run mode

`efx_player_main` keeps its current mode dispatch and treats the payload as a
fallback root source only when no positional root governs the run. The
precedence table is:

| Invocation | Root source |
|---|---|
| `player` (no args) | payload if present; corrupt payload is an error; usage only when no payload |
| `player <root>` | explicit root; payload never inspected |
| `player --script <file> [--root <r>]` | script directory or `--root`; payload never inspected |
| `player --repl` | payload if present; corrupt payload is an error; bare only when no payload |
| `player --repl <root>` | explicit root |
| `player --capture-frame N --capture-output F` | payload if present; corrupt payload is an error; usage only when no payload |
| `player --capture-frame ... <root>` | explicit root |
| `EFX_DROP_SIM_ROOT` set | the simulated dropped root, as today |

`run_root_mode` is refactored to accept an already-open provider plus an
optional owned payload buffer (or a small `player_boot_source` struct) rather
than opening the root itself. The provider is still opened and `main.js` read
before `efx_platform_run`, preserving the current "bad root never opens a
window" behavior; evaluation still happens in `on_init_root` after the surface
exists (ADR 0016). For an embedded source, `session.root` is a bookkeeping
label (`"<embedded>"`) that a later drop replaces.

The payload buffer is session-owned. At teardown and in `player_swap`, the
provider is closed before the buffer is freed; a swap preflight failure leaves
both the running provider and the buffer untouched. The drop path
(`EFX_DROP_SIM_ROOT`, `EFX_SWAP_SIM_ROOTS`) is otherwise unchanged, and a packed
player passes through the same `run_root_mode`, so the existing swap seam also
covers the embedded-to-file transition.

A valid footer followed by an invalid archive is reported as a payload failure
with exit code 1, not usage. `--script` intentionally never inspects the
payload so authoring and tests are isolated from the distribution artifact.

Rejected alternatives:

- **A new `--standalone` mode**: the artifact must work with no arguments and
  double-click; a mode flag defeats the goal and adds a CLI surface.
- **Mounting the payload in `--script`**: would make script tests depend on the
  distribution binary and violate the stated precedence.
- **Silently falling back to usage on a corrupt payload**: hides packaging
  failures and violates the required diagnostic behavior.
- **Reusing the path-based provider by rewriting the artifact's path**: no
  stable path to a game zip exists inside the artifact.

### D6 — `efx_pack` is a small dependency-free C tool

Add `tools/pack_standalone.c` and a host target `efx_pack` (built when
`NOT EMSCRIPTEN`, independent of `EFX_HEADLESS`):

```
efx_pack --player <file> --game <zip> --name <name>
         --platform windows|linux|macos --out <dir>
```

It validates its inputs, then writes `<out>/<name>.exe`,
`<out>/<name>`, or `<out>/<name>.app`. The game zip is read once (capped),
checked with `efx_payload_validate_archive`, and appended unchanged. The player
is streamed into the output, then the zip bytes, then the footer. The tool needs
only `efx_payload.c` + `efx_miniz`, not `efx_core`, the player, or quickjs.
`--out` is created if missing. `--name` is restricted to
`[A-Za-z0-9._-]+` so it is safe both as a path segment and inside the plist.

The macOS skeleton is created directly: `Contents/MacOS/<name>` plus a fixed
`Contents/Info.plist` with `CFBundleExecutable`/`CFBundleName` = `<name>`,
`CFBundleIdentifier` = `org.efx.<name>`, `CFBundlePackageType` = `APPL`,
`CFBundleShortVersionString` = `1.0`, `CFBundleVersion` = `1`, and
`NSHighResolutionCapable` = `true`. The executable and directories get `0755`
on POSIX; on Windows only the outer `.exe` is written. No `PkgInfo`, icon, or
signature is emitted.

Determinism is over identical input bytes: no timestamps, names are fixed,
the footer is fixed, and the outputs are exact copies plus constants. The tool
does not normalize the game zip; reproducible game archives remain the job of
the deterministic packer (`gallery/scripts/lib/zip.mjs` is the prior art and
the release samples pipeline already uses it).

Rejected alternatives:

- **Python or Node packager**: adds a language runtime requirement to a C-only
  build and to the native test jobs; the repo's rule is that Node is a test
  launcher, not a general build dependency.
- **A CMake `-P` packager**: CMake strings cannot carry arbitrary NUL bytes, so
  binary concatenation is not expressible.
- **Separate POSIX shell and PowerShell scripts**: two implementations and two
  quoting/path models to test.
- **Linking `efx_core` into the packager**: pulls quickjs and the whole engine
  into a host-only file utility; the payload module and miniz are sufficient.

### D7 — Artifact shapes and the macOS bundle boundary

Windows and Linux artifacts are the packed player itself; the Linux file is
marked executable. macOS uses a minimal `.app` because a bare Mach-O launched
from Finder opens a terminal or is not treated as an application. The inner
`Contents/MacOS/<name>` carries the appended payload, so the existing
`_NSGetExecutablePath` self-read finds it. No launcher, wrapper script, or
extracted copy exists at runtime.

Signing/notarization is a separate step that must run **after** assembly,
because appending bytes to a signed Mach-O can invalidate the signature; this
change deliberately emits unsigned development artifacts. The macOS gate's
end-to-end test is the practical check that a packed unsigned bundle still
launches.

Rejected alternatives:

- **`MACOSX_BUNDLE` at CMake build time**: export must combine a prebuilt
  player and a game zip, not relink a player per game.
- **A launcher executable plus a sibling zip**: violates the one-artifact and
  no-launcher requirements.
- **Self-extracting shell/PowerShell stub**: platform-specific code execution,
  anti-virus friction, and temp-file extraction.

### D8 — One archive cap constant

Move the default `256 MiB` from `player.c` to
`EFX_RESOURCE_MAX_ARCHIVE_BYTES` in `src/resource/resource.h`. The drop
validation uses it (the `EFX_DROP_MAX_BYTES` override stays test-only), the
payload decoder uses it for `EFX_PAYLOAD_ERR_LIMIT`, and `efx_pack` uses it to
reject inputs. Keeping three copies would let the drop path and the standalone
path drift. The cap is a byte limit on the stored archive, not on decompressed
entries; that matches the existing drop semantics and the provider's miniz
behavior.

Rejected alternatives:

- **A per-artifact cap in the footer**: the footer already has `flags` but no
  cap field; adding one would expand the format for a value the engine already
  fixes.
- **No cap**: a malformed or hostile artifact could make the player allocate
  unbounded memory at boot.

### D9 — No script-facing resource and no new unmanaged exposure

The payload and the memory provider are host-level. No API function, class,
namespace member, or `efx` property is added, and no script can observe whether
its root came from a directory, a zip file, or a memory range. No new
dynamic-count resource exists, so the ADR 0011/0012 rule (GC-finalized classes
with `destroy()` for dynamic resources, pre-allocated banks for fixed limits)
has nothing new to expose. Consequently there is no `js-api` delta, no
`efx.d.ts` change, no `docs/api/` regeneration, and no `docs/js-api.md` update.

### D10 — Test seams

- **`efx_payload_tests`** (all targets): links `payload.c`, `resource.c`, and
  `efx_miniz`; embeds `tests/fixtures/root_zip.zip` and a main.js-less zip at
  configure time (the audio/video fixture pattern) and builds synthetic
  footers in memory. Cases cover the valid envelope, no trailer, damaged
  magic, version 2, nonzero flags, zero size, over-cap size, truncated file,
  range/overflow failures, a non-zip region, a zip without `main.js`, memory
  root reads, borrowed-buffer lifetime, path safety, and NULL/zero inputs.
  Registered through the existing `efx_add_test_exe` + `EFX_CASE` machinery,
  so Emscripten runs the same cases under Node.
- **`efx_standalone_fixture`** (desktop test tool): copies the built player
  and emits an artifact with a selected mode (valid, bad-magic, bad-version,
  bad-flags, bad-size, truncated, not-zip, no-main-js). This keeps the
  production packager strict while still letting the end-to-end suite exercise
  every player diagnostic.
- **`tests/run_standalone.cmake`**: prepares an artifact in the build
  directory, runs it, and asserts exit/stdout/stderr like `run_test.cmake`.
  Cases: no-argument boot, explicit root precedence, `--script` isolation,
  `--repl` and capture payload use, corrupt diagnostics, and the
  embedded-to-dropped swap through `EFX_SWAP_SIM_ROOTS`.
- **Existing tests**: `smoke_no_args` runs against a player with no payload and
  must still see usage; `smoke_root_*`, `smoke_script_*`, and the golden
  capture invocations remain explicit-root runs and are untouched. The
  Emscripten suite gains only the portable unit target; no web boot change.

No golden image is needed. The artifact checks are exit-code/stdout checks on
the native desktop targets, matching ADR 0007's harness.

### D11 — Documentation and ADR plan

New ADR `docs/decisions/0077-standalone-payload-artifacts.md` records the
envelope, the boot precedence, the borrowed-buffer lifetime, the packager
boundary, and the desktop-only guard; add it to the index. Add an amendment
note to ADR 0007 for no-argument payload boot and `--repl` without a root.
Update `CONTRIBUTING.md` (run modes and how to pack/test a standalone game)
and the `AGENTS.md` run-mode/milestone pointers for F16. No script API docs.

## Risks / Trade-offs

- **Magic ambiguity**: a trailer with both a damaged magic and damaged shape
  fields is indistinguishable from a plain player → documented; tests pin the
  single-field and random-trailer cases. The cost of a false "no payload" is a
  usage message; the cost of a false "payload" is a diagnostic.
- **Full payload in RAM**: up to 256 MiB duplicated only once (the file is read
  into memory; the provider borrows it). Accepted for PS2-era assets; the cap
  is the existing drop cap.
- **Self-path differences**: three OS APIs and a possible non-ASCII Windows
  path → use the wide API on Windows and validate on each desktop target in the
  gate.
- **Appending to a signed Mach-O**: may invalidate an existing signature →
  emit unsigned artifacts and require any future signing step to run after
  packing; signing is explicitly out of scope.
- **`--repl` behavior change**: only payload-bearing artifacts are affected,
  but it contradicts ADR 0007's wording → amend ADR 0007 and document the new
  rationale in ADR 0077.
- **Drop swap lifetime**: freeing the payload too early would leave miniz with
  a dangling buffer → close the provider first, free after; covered by the
  swap end-to-end test.
- **Packager input determinism**: identical outputs require an identical game
  zip → document that the packer copies bytes and point at the deterministic
  zip writer; no normalization inside `efx_pack`.
- **Usage regression**: a plain player's no-argument path must keep printing
  usage → the detection heuristic and `smoke_no_args` protect this.

## Migration Plan

Additive. No existing game artifact or run mode changes; a player without a
payload behaves as before, and existing explicit-root/`--script`/capture
invocations never inspect the payload. Rollback is removing the payload boot
and `efx_pack` targets; the memory root can remain unused. No data migration,
no release-archive change (ADR 0023), and no change to the four-target gate
beyond the new tests.

## Open Questions

None. The format, cap, precedence, packager shape, and macOS skeleton are
settled here; signing and the full `efx-cli` are explicit future work.
