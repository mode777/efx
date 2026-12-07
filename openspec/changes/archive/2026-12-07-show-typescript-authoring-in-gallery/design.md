# Design

## Context

See `proposal.md` for motivation and the `web-gallery` delta for the required
behavior. The gallery currently reads `main.js` verbatim into the catalog,
always opens Monaco in JavaScript mode, and sends the editor text to the
runner. The TypeScript sample already ships committed `main.js` output and a
build-time `tsc` drift check; the missing piece is presenting and executing the
authored `.ts`.

Monaco is already loaded from a pinned CDN (0.52.2) and its TypeScript worker
is available through `monaco.languages.typescript`. The TypeScript compiler is
therefore already a browser-side capability; no new npm dependency or runtime
change is needed.

## Goals / Non-Goals

**Goals:**

- The TypeScript showcase opens as `main.ts`, not compiled JavaScript.
- Editing `main.ts` and pressing Run executes the edited TypeScript.
- Type information comes from the canonical `efx.d.ts`; sibling modules and
  JSON resolve for diagnostics.
- The player continues to run only the committed JavaScript; no compiler
  enters the player or sample packs.
- One gallery smoke path proves the editor is TypeScript mode and that an
  edited marker runs.

**Non-Goals:**

- A multi-file editor with tabs or editable library modules.
- Full project-wide type checking in the browser; Monaco diagnostics are
  advisory and the committed sample remains checked by `tsc` in CI.
- Replacing the build-time compile/drift workflow.
- Loading TypeScript in the runner or player.
- New sample packs or assets.

## Decisions

### Catalog carries authored source plus runtime JavaScript

`gen-catalog.mjs` detects a curated `main.ts`. When present, it sets:

- `source` to the authored `main.ts`,
- `runtime` to the committed `main.js`,
- `language: 'typescript'` and `entry: 'main.ts'`,
- `files` to the sample's other `.ts` and `.json` modules.

Plain JavaScript and golden samples keep `source` as before and have no
`runtime`. `App.svelte` uses `runtime` for the initial selection run and for
Reset, while the editor receives `source`. This keeps selection immediate and
does not require the TypeScript worker before the sample is visible.

Alternative: derive the runtime source in the browser on selection. Rejected
because selection would wait for the compiler and because the committed output
is the canonical player path.

### Use Monaco's TypeScript worker for in-browser compilation

The editor configures Monaco's TypeScript defaults with ES2020, CommonJS,
`esModuleInterop`, `resolveJsonModule`, and the `efx.d.ts` extra library. On
Run, it asks the TypeScript worker for `getEmitOutput` on the current model and
sends the emitted JavaScript to the existing runner. JavaScript samples keep
the direct path.

The worker already exists in the pinned Monaco distribution. This avoids
adding a second compiler or bundling `typescript` into the gallery, and it
keeps the build-time compiler as the authority for the committed sample.

Alternative: bundle the npm `typescript` package into the gallery. Rejected
because it adds a large lazy chunk and Node-oriented package handling for a
capability Monaco already provides.

Alternative: a read-only TypeScript tab next to the editable JavaScript.
Rejected because the gallery's contract is that the edited source is what
runs; a read-only tab would still fail the demo's purpose.

### Register sibling files as read-only Monaco models

The editor creates models for `lib/*.ts` and `data/*.json` at stable
`file:///` URIs, then creates the editable `main.ts` model. Relative imports
therefore resolve for the TypeScript language service, while only the main
model is attached to the editor. The models are disposed when the selected
sample changes.

Alternative: leave imports unresolved. Rejected because the demo would open
with red diagnostics and would not demonstrate typed module authoring.

### Keep the runner protocol unchanged

`Frame.svelte`, `runner.html`, and the player receive JavaScript exactly as
before. The transpilation happens in the gallery shell before the existing
`run` message. This confines the compiler dependency to the editor and keeps
the in-iframe host minimal.

### Fallback is explicit

If Monaco fails to load (the existing textarea fallback), the editor cannot
transpile TypeScript. The initial selection still runs the committed
JavaScript, but pressing Run on a TypeScript sample reports that the
TypeScript compiler is unavailable instead of sending TS text to the runner as
JavaScript.

## Risks / Trade-offs

- **Monaco's TypeScript version differs from the pinned `tsc`.** The committed
  sample is still produced and checked by the repo's TypeScript; edited
  playground code uses Monaco's compiler. Mitigation: the drift/type check
  remains the source of truth, and the sample uses only stable ES2020 syntax.
- **The TypeScript worker is loaded from the pinned CDN on demand.** If the
  CDN is unavailable, the editor falls back and Run reports the error.
  Mitigation: the initial run uses committed JavaScript and the existing
  Monaco load already has an error path.
- **Sibling modules are read-only.** Visitors can edit `main.ts` but not
  `lib/*.ts` in this iteration. Mitigation: the sample is designed so the
  editor surface is the meaningful entry; multi-file editing is a separate
  feature.
- **Diagnostics are not a gate.** Browser edits are not type-checked before
  execution. Mitigation: Monaco surfaces diagnostics interactively, and the
  committed sample is type-checked in CI.
- **Model lifecycle churn.** Switching samples disposes and recreates models.
  Mitigation: a single tracked URI set and a set-model-before-dispose order
  avoid attaching a disposed model.

## Migration Plan

No runtime migration. Merge and deploy through the normal Pages workflow.
Rollback restores the previous catalog/editor behavior; the sample and player
artifacts are unchanged.

## Open Questions

None.
