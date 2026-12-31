# Design

## Context

See `proposal.md` for motivation. `vendor/README.md` records each pinned
dependency and its consumed surface; ADR 0006 requires pinned snapshots and an
offline build. The three libraries in scope are independent: quickjs-ng is a
desktop-only static-library target (ADR 0022), dr_libs is two decoder headers
behind `src/audio/dr_impl.c`, and stb is four image/font headers behind
warning-relaxed implementation TUs. None of the snapshots carry local patches,
so replacement is file-for-file plus table updates.

Planning snapshots (re-confirm at apply; record the exact commit used in
`vendor/README.md`):
- quickjs-ng v0.19.0 (`1be9d97be830a174ac53ff64fa3d819d264c62df`)
- dr_libs master (`113db5ac2a9c63eaef3da104b42356fba636ff66`)
- stb master (`21866938dc8288aec83f31bb02e655a0d3847cd7`)

## Goals / Non-Goals

**Goals:**

- Land the upstream correctness/memory-safety fixes with the smallest possible
  delta: snapshot replacement, pin-table update, and only compile fixes if a
  header legitimately requires one.
- Keep the existing build surface, offline guarantee, four-target support, and
  current script/rendering behavior unchanged.
- Make a regression attributable by keeping one dependency's snapshot per
  commit on the change branch.

**Non-Goals:**

- Adopting new upstream APIs or features (new QuickJS APIs, new stb formats,
  new dr_libs interfaces) beyond what is required to compile and keep current
  behavior.
- Changing CMake warning policy, implementation-TU ownership, licenses, or
  adding any dependency; no spec/API/docs beyond `vendor/README.md`.

## Decisions

### D1 — Exact pins, releases where they exist

Use the `v0.19.0` release tarball for quickjs-ng, matching the existing
release-tarball consumption. Use master commits for dr_libs and stb because
neither has a newer tagged release; both are single-header projects whose
fixes land on master. Rejected: waiting for future tags (defers fixes
indefinitely) and pinning an older 0.18.x release (misses 0.19's security
fixes).

Before replacing each snapshot, compare the chosen commit to the upstream head;
if upstream moved since planning, record the newer commit and briefly note why
in the task log. The version recorded in `vendor/README.md` is the source of
truth.

### D2 — Replace snapshots wholesale; no feature adoption

Copy the upstream files for the consumed surface exactly as pinned
(quickjs-ng: the release snapshot files already used by the static target;
dr_libs: `dr_wav.h`, `dr_mp3.h`, `LICENSE` if changed; stb: the four used
headers). Do not modify upstream code, and do not delete unused upstream files
from quickjs-ng if the existing snapshot layout keeps them for its CMake
target. EFX source changes are allowed only when an upstream API/constness or
warning change breaks compilation, and must remain behavior-preserving.

Rejected: applying only selected bugfix patches — harder to audit and
diverges from the pinned upstream snapshot; ADR 0006 expects reviewable
snapshot refreshes.

### D3 — Verification order and golden policy

Run local headless unit tests where possible (`cmake -B build
-DEFX_HEADLESS=ON` and ctest, excluding golden targets), then verify on the SSH
server (`python3 tools/verify_remote.py all <branch>`), then dispatch the
four-target gate. The relevant regression nets are desktop quickjs/API/script
suites and the error catalog, dr_libs audio unit/smoke tests, stb image/load
goldens and font tests, and the web harness/goldens for the wasm builds of
stb/dr_libs (quickjs is desktop-only).

No golden image or error-message change is expected. If one appears, investigate
whether it is a legitimate upstream bugfix; only update an expectation with a
written reason in the change, and if it changes a script-visible contract,
stop and reconsider scope/specs instead of silently re-baselining.

### D4 — One dependency per commit, one change/gate

Keep quickjs-ng, dr_libs, and stb as separate commits on the change branch so a
regression can be bisected or reverted independently, but verify them together
in one change to avoid three four-target gate cycles for small, independent
header bumps. Rejected: three separate changes (gate cost outweighs isolation
risk for these small surfaces).

## Risks / Trade-offs

- **[QuickJS 0.19 changes exception or OOM semantics; tests assert exact error
  text]** → Run the full desktop suite and error catalog; distinguish EFX's own
  error text from QuickJS-generated messages. Accept upstream bugfix behavior
  only with an explicit note; if a project contract depends on old behavior,
  stop and reevaluate (e.g. consider 0.18.x) rather than patching QuickJS.
- **[stb header churn introduces new warnings or const-correctness call
  errors in the warning-relaxed TUs]** → Compile all four targets; adjust only
  EFX call sites/types needed, never relax the repo warning policy further.
  Image decode output could change on edge-case files; goldens/load tests
  catch it.
- **[dr_libs behavior on malformed/large media changes]** → Audio unit tests
  and smoke playback cover WAV/MP3 paths; record any behavior difference and
  verify it is a documented upstream fix.
- **[Pins drift between proposal and apply]** → Re-confirm and record exact
  commits in `vendor/README.md`; note any additional commits in the change.
- **[Web/Emscripten build ignores quickjs but uses stb/dr_libs]** → Ensure the
  verification includes the web harness/goldens (the standard gate does) and
  that no desktop-only headers leak into web TUs.

## Migration Plan

1. Create a branch for this change; confirm current `main` is green.
2. Refresh quickjs-ng snapshot, update its `vendor/README.md` row, build/run
   desktop tests (commit 1).
3. Refresh dr_libs headers, update README row, run audio/resource tests
   (commit 2).
4. Refresh stb headers, update README rows, run image/font/golden tests
   (commit 3).
5. Push and run `python3 tools/verify_remote.py all <branch>`, then dispatch
   the gate; fix forward on the branch.
6. Merge on green and archive the change.

Rollback is a straight revert of one or all snapshot commits; there is no data,
format, or schema migration. `vendor/README.md` moves back with the files.

## Open Questions

None blocking. The only apply-time variable is whether upstream moved between
planning and implementation; the pin table records the exact commits used.

## Applied amendments (apply phase)

- **QuickJS 0.19 uncatchable InternalError.** v0.19 makes `InternalError`
  uncatchable from script. EFX's `efx_api_generic_error` and the audio
  resource-root path used `JS_ThrowInternalError` for catchable lifecycle
  errors (missing assets, destroyed resources, update failures), which broke
  existing script contracts (e.g. `try/catch` around missing audio). Both now
  throw `JS_ThrowPlainError`, keeping the observable ES `Error` class and
  catchability; the error catalog and audio JS suite pass unchanged.
