# Proposal

## Why

EFX is developed primarily by AI agents (vision.md), but its documentation is
optimized for humans reading a rendered site: the per-symbol reference is 94
generated pages (~452 KB, 532 symbols) with no aggregate view, `AGENTS.md` has
no intent router, and `docs/js-api.md` matches searches for the API reference
while actually holding design guidelines. An agent asked "what are the exact
arguments to `setCamera3D`?" or "where do I start?" must either load a
directory tree or read the wrong document. The content is good; the retrieval
surface is not. This change adds generated, machine-first views on top of the
existing TypeDoc pipeline and routes agents to the right document.

## What Changes

- **Generated API index** — emit `docs/api/index.json` from TypeDoc's JSON
  output: one record per public symbol with kind, group, signature, summary,
  parameter names/types/defaults, return type, throws, `@example` presence,
  and doc URL. Committed and drift-checked like the Markdown.
- **Compact cheatsheet** — emit `docs/api/cheatsheet.md`: one line per
  symbol grouped by domain, so the whole surface fits in a single context
  window.
- **`llms.txt` and `llms-full.txt`** — a curated map at repo root (and copied
  into the gallery's Pages build) pointing at the reference, cheatsheet,
  samples, ADR index, specs, and the build/verify commands; `llms-full.txt`
  concatenates the curated set for agents that can take a larger payload.
- **One generation command, one drift check** — `docs:markdown` emits all
  four artifacts and `docs:check` fails on any drift, extending the existing
  committed-output pattern (`docs/api/`, `gen_prelude.py --check`).
- **Agent intent router** — a "Where to look" table in `AGENTS.md` mapping
  common intents (call an API, see it working, know if it is allowed, know
  why, change the script API) to the exact file and verification command,
  complementary to the existing repo map and lifecycle.
- **Naming-trap banner** — a prominent banner at the top of
  `docs/js-api.md` stating it is design guidelines, not the per-symbol
  reference, with direct links to `docs/api/README.md` and
  `docs/api/cheatsheet.md`. The filename is intentionally kept so no pinned
  spec path or existing link changes.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

None. This is a docs/tooling change: no script-facing behavior, runtime
behavior, or pinned requirement changes. The `js-api` spec already requires
`docs/js-api.md` to be guidelines and `docs/api/` to be generated; adding a
banner and generated index files does not alter those requirements. The
change therefore sets `skip_specs: true` in `.openspec.yaml`.

## Impact

- **Docs pipeline**: `gallery/package.json` (`docs:markdown`, `docs:check`),
  `gallery/scripts/check-docs.mjs`, and a new generator entry point
  (likely `gallery/scripts/gen-agent-docs.mjs` or an extension of the
  existing check script).
- **Generated artifacts (committed)**: `docs/api/index.json`,
  `docs/api/cheatsheet.md`, `llms.txt`, `llms-full.txt`.
- **Site**: `pages.yml` / gallery build copies `llms.txt` and
  `llms-full.txt` to the published root.
- **Guidance**: `AGENTS.md` (intent router), `docs/js-api.md` (banner).
- **No** change to `gallery/src/api/efx.d.ts`, any C/JS source, the generated
  per-symbol pages, `docs/decisions/`, or `openspec/specs/`.
- **No ADR** — this is documentation retrieval and tooling, not a durable
  cross-cutting architecture invariant. The generation contract is recorded
  in the repo's docs and enforced by `docs:check`.

## Non-goals

- No hand-written second catalog; every generated artifact derives from the
  declaration and fails CI on drift.
- No rename of `docs/js-api.md`, no changes to normative spec text, and no
  updates to archived change records.
- No ADR frontmatter/index, no sample API tagging, no expanded `@example`
  coverage, no pitfalls document, and no local verification wrapper — those
  are separate follow-up changes.
- No change to the structure or content of the generated per-symbol pages.
- No runtime, script-facing, or verification-gate behavior changes; the
  four-target gate is not required beyond the docs checks.
