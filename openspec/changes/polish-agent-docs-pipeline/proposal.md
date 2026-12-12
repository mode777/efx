# Proposal

## Why

The agent-facing docs change landed the index, cheatsheet, and `llms` maps, but
four gaps remain: `docs:check` runs only in the Pages deploy (so drift can merge
and fail after merge), the new artifacts are unreachable from the rendered API
site, `index.json` doc links are not validated, and the generated output still
has one empty summary, interleaved type records, and no grep-friendly form.
These are small, independent hardening items that make the new surface
trustworthy and easier to consume.

## What Changes

- **`docs:check` in the gate** — add a dedicated `docs` job to
  `.github/workflows/ci.yml` (Node 20 + `npm ci --prefix gallery`) running
  `docs:check` and `check:ts-samples`. It joins the existing tag/manual-dispatch
  gate; the trigger policy (ADR 0023) and four-target matrix are unchanged.
- **Doc-link and summary assertions** — `check-docs.mjs` verifies every
  `symbol.doc` page exists in the generated tree and that no emitted symbol has
  an empty summary.
- **Grep-friendly index** — emit `docs/api/index.jsonl` (one symbol per line)
  alongside `index.json`, include it in the drift check, and publish it with the
  other site copies.
- **Cheatsheet ordering** — within a group, list namespaces and operations
  before type records, so the one-page view reads as API surface then data
  shapes.
- **Fill the one empty summary** — add TSDoc prose to `AmbientChannel`
  (comment only; no type or signature change) and group it under `Values`.
- **HTML API navigation** — add `Cheatsheet` and `Agent map (llms.txt)` links to
  `gallery/typedoc.html.json` so the rendered site points at what agents use.
- **Process docs** — note the `docs` gate job in `AGENTS.md` and
  `CONTRIBUTING.md`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

None. This is a docs/tooling change: no script-facing behavior, runtime
behavior, or pinned requirement changes. The `AmbientChannel` edit is TSDoc
prose on an existing alias. The change sets `skip_specs: true` in
`.openspec.yaml`.

## Impact

- **CI**: `.github/workflows/ci.yml` (new `docs` job).
- **Docs pipeline**: `gallery/scripts/gen-agent-docs.mjs` (JSONL, ordering),
  `gallery/scripts/check-docs.mjs` (assertions), `gallery/package.json`
  (`docs:site` copy list), `gallery/typedoc.html.json` (nav links).
- **Generated (committed)**: `docs/api/index.jsonl` (new) plus regenerated
  `index.json`, `cheatsheet.md`, `docs/api/README.md`, `llms-full.txt`, and the
  `docs/api/` pages affected by the `AmbientChannel` group move.
- **Declaration**: `gallery/src/api/efx.d.ts` TSDoc only — no declaration,
  signature, or behavior change.
- **Guidance**: `AGENTS.md`, `CONTRIBUTING.md`.
- **No** change to C/JS runtime source, `openspec/specs/`, or ADRs. **No ADR** —
  this is workflow placement and generated-output polish; ADR 0023 still governs
  when the gate runs, and ADR 0048 already pins the generated reference.

## Non-goals

- No per-push CI workflow and no change to ADR 0023's tag/manual-dispatch policy.
- No ADR frontmatter/index, sample API tagging, expanded `@example` coverage, or
  pitfalls document — those remain separate follow-up changes.
- No restructuring of the per-symbol pages or the `index.json` shape; JSONL is
  an additional view, not a replacement.
- No runtime, script-facing, or verification-gate behavior changes.
