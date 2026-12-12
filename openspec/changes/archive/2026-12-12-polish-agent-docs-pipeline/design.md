# Design

## Context

See `proposal.md` — Why. The previous change established one generated docs
pipeline: `docs:markdown` writes the reference, `index.json`, `cheatsheet.md`,
and the root `llms*.txt`; `docs:check` regenerates into a temp tree and
byte-compares. Four facts shape this follow-up:

- The four-target gate (ADR 0023) runs on tags and manual dispatch only, and
  `ci.yml` has no Node setup in the native matrix; the existing `samples` job
  already demonstrates the Node-20 + `npm ci --prefix gallery` pattern.
- `docs:site` copies the agent artifacts into `gallery/public`; Vite serves
  that tree at the site root (`llms.txt`, `docs/api/…`), while `docs:html`
  renders to `dist/api`.
- `index.json` is a single 216 KB document; grep cannot isolate one symbol
  without parsing it.
- The only empty summary is `AmbientChannel`, whose alias has no TSDoc and
  therefore lands in the ungrouped `Type Aliases` bucket.

## Goals / Non-Goals

**Goals:**

- Make `docs:check` part of the gated signal without changing when the gate
  runs.
- Make the new artifacts discoverable from the rendered API site and cheap to
  query with shell tools.
- Turn the two remaining docs-quality rules (resolvable `doc` links, non-empty
  summaries) into check failures.

**Non-Goals:**

- No per-push workflow, no new trigger policy, no ADR.
- No change to the `index.json` schema, the per-symbol pages, or the `llms`
  content set.
- No new documentation prose beyond the `AmbientChannel` summary and the CI
  process notes.

## Decisions

### D1 — A dedicated `docs` job in `ci.yml`

Add a fourth job alongside `native`, `emscripten`, and `samples`:

```yaml
  docs:
    name: docs (generated reference + agent views)
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-node@v4
        with:
          node-version: '20'
          cache: npm
          cache-dependency-path: gallery/package-lock.json
      - run: npm ci --prefix gallery
      - run: npm --prefix gallery run docs:check
      - run: npm --prefix gallery run check:ts-samples
```

- **Why:** it keeps Node out of the native matrix, runs in parallel, and reuses
  the `samples` job's caching pattern. The gate's trigger policy is untouched.
- **Trade-off:** docs-pipeline changes now need a gate dispatch to get the
  check on a branch; that is recorded in `AGENTS.md`. Local `docs:check`
  remains the fast signal.
- **Alternatives rejected:** a step inside the Linux native job (adds Node/npm
  to every matrix leg and serializes docs behind the build); a new path-filtered
  workflow (changes ADR 0023 and needs its own ADR).

### D2 — `index.jsonl` is an additive, committed view

`gen-agent-docs.mjs` writes `index.jsonl` by serializing each model symbol on
its own line, in the same sorted order as `index.json`. It is committed, copied
by `docs:site`, and drift-checked automatically because it lives in
`docs/api/`.

- **Why:** `grep setCamera3D docs/api/index.jsonl` answers a single-symbol
  lookup without parsing 6,600 lines; `jq` still reads the canonical object.
- **Trade-off:** roughly doubles the committed index bytes. Accepted: both are
  derived, deterministic, and small relative to `docs/api/`.
- **Alternative rejected:** replacing `index.json` with JSONL. Object access
  (`jq '.symbols[]'`) and schema validation are worth keeping.

### D3 — Order the cheatsheet by surface, then shapes

Within each group, sort by a kind rank — namespace, then method/property, then
interface/type — and by name inside each rank. The signature text already
distinguishes `interface X` and `type X`, so no extra marker is needed.

- **Why:** the current order interleaves `interface EfxFont` between
  `EfxFont.destroy` and `EfxFont.measure`, which reads as noise in the one-page
  view.
- **Alternative rejected:** a separate trailing `Types` section. It would break
  the domain grouping that makes the cheatsheet useful.

### D4 — Two new check assertions

`check-docs.mjs` gains structural checks on the generated tree:

1. Every `symbol.doc` value (anchor stripped) names a file under the generated
   `docs/api/`.
2. Every emitted symbol has a non-empty `summary`.

- **Why:** a page rename currently leaves dangling links in the index, and a
  symbol without prose silently degrades the cheatsheet and index.
- **Consequence:** `AmbientChannel` must gain a TSDoc summary; future symbols
  without one fail `docs:check` (intended).
- **Alternative rejected:** warnings only. The generation contract has been
  fail-closed since `gen_prelude.py --check`; stay consistent.

### D5 — HTML navigation links, backed by the site copy

`gallery/typedoc.html.json` gains:

```json
"navigationLinks": {
  "Gallery": "..",
  "Cheatsheet": "../docs/api/cheatsheet.md",
  "Agent map": "../llms.txt"
}
```

`docs:html` runs `gen-agent-docs.mjs --site` first, so the two targets exist in
`dist/` both locally and in Pages (the Pages step already runs `prebuild`).
Paths are relative to `dist/api/`, matching the existing `Gallery: ".."`.

- **Why:** the rendered site currently hides the artifacts agents are pointed
  at.
- **Alternative rejected:** absolute `mode777.github.io` URLs. Relative paths
  keep local previews and forks working.

### D6 — `AmbientChannel` gains prose and a group

Add a TSDoc block above the alias — "An ambient channel: a base color and/or a
sampled map plus channel, strength, and UV controls; at least one of `color` or
`map` is required." — with `@group Values`. No type or signature changes.

- **Why:** it is the only empty summary, and without `@group` it is the sole
  occupant of the ungrouped `Type Aliases` bucket.
- **Effect:** the reference index regroups it under `Values`; regeneration
  updates `docs/api/` and the cheatsheet.

### D7 — No spec delta, no ADR

`skip_specs: true`: workflow placement, generated-output shape, and TSDoc prose
change no pinned behavior. No ADR: ADR 0023 still owns the trigger policy and
ADR 0048 still owns the generated reference; this change only adds a job to the
existing gate and hardens the generator.

## Risks / Trade-offs

- **The docs job adds ~30–60 s to gate runs.** → It runs in parallel and only
  installs the gallery's Node deps; no compiler or emsdk.
- **`index.jsonl` duplicates committed data.** → Both are deterministic and
  drift-checked; the JSONL is the grep view, the JSON is the schema view.
- **Non-empty-summary enforcement could block a legitimate future symbol.** →
  That is the intended quality gate; the fix is a one-line TSDoc addition.
- **HTML nav links depend on `docs:site` having run.** → `docs:html` invokes it
  first, and Pages' `prebuild` already does; verify both files exist after the
  build task.
- **Regrouping `AmbientChannel` shifts the reference index and counts.** →
  Expected and drift-checked; no ordering assumptions elsewhere.

## Migration Plan

Docs-only, single commit series; rollback is `git revert`.

1. Land the generator/check changes and the `AmbientChannel` TSDoc.
2. Regenerate and commit the derived artifacts (including `index.jsonl`).
3. Add the CI job, HTML nav links, and process notes.
4. `docs:check`, `check`, and `openspec validate --strict` pass; dispatch the
   gate so the new `docs` job runs. No four-target-specific behavior changed.

## Open Questions

None blocking. Whether to eventually add a per-push docs lint can be revisited
if post-merge drift recurs; it would need an ADR 0023 amendment.
