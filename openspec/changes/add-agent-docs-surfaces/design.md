# Design

## Context

See `proposal.md` — Why. Three facts shape the approach:

- `gallery/src/api/efx.d.ts` is the single source of truth for per-symbol
  prose. TypeDoc 0.28.20 + `typedoc-plugin-markdown` 4.13.1 already render it
  to the committed `docs/api/`, and `gallery/scripts/check-docs.mjs`
  regenerates into a temp dir and byte-compares. Any new artifact must be a
  deterministic function of the same run to inherit that guarantee.
- A probe of the pinned TypeDoc with `--json` confirmed it emits the same
  render alongside Markdown (one invocation can produce both) and that the
  JSON contains `Efx` and its property graph even though `@hidden @inline`
  removes those pages. Namespace-qualified names (`efx.graphics.setCamera3D`)
  can therefore be derived mechanically from `efx`'s reference targets rather
  than a hand-maintained map.
- `gallery/public/` is Vite's static directory; generated content there
  (`player/`, `samples/`) is gitignored, while the canonical generated docs
  are committed. `pages.yml` already runs `docs:check` before `build`, so a
  site copy can rely on the committed artifacts being current.

## Goals / Non-Goals

**Goals:**

- One `docs:markdown` run produces every generated docs artifact; one
  `docs:check` run proves all of them current.
- A deterministic, small, human-readable JSON index that does not leak
  TypeDoc reflection ids or absolute paths.
- A cheatsheet that fits one context window and preserves exact signatures.
- An `llms.txt` that routes by intent, not by directory listing.
- Zero change to the declaration, the per-symbol pages, or normative specs.

**Non-Goals:**

- No new prose catalog: summaries, signatures, and defaults all come from
  TSDoc.
- No ADR frontmatter, sample API tags, or expanded `@example` coverage
  (separate changes).
- No rename of `docs/js-api.md` and no touch to archived change records.
- No hand-verified content checks — only generated-output comparison and a
  small set of structural assertions (links point at existing files).

## Decisions

### D1 — Commit a normalized `docs/api/index.json`, not the raw TypeDoc JSON

`typedoc --json` produces ~812 KB of reflection graph with numeric ids,
`variant` fields, and internal groups. The generator reads that as an
intermediate (in a temp dir or `.tmp/`) and writes a stable projection:

```json
{
  "schemaVersion": 1,
  "source": "gallery/src/api/efx.d.ts",
  "symbols": [
    {
      "name": "efx.graphics.setCamera3D",
      "kind": "method",
      "group": "Graphics",
      "signature": "setCamera3D(pos: Vec3, target: Vec3, fov: number): void",
      "summary": "Set the single 3D camera (separate from the 2D frame).",
      "params": [{ "name": "pos", "type": "Vec3", "required": true,
                   "description": "Camera position in world units." }],
      "returns": "void",
      "example": true,
      "doc": "docs/api/interfaces/EfxGraphics.md#setcamera3d"
    }
  ]
}
```

- Names are built by walking `Efx`'s children: a reference target maps to its
  namespace (`graphics` → `EfxGraphics`), root members stay `efx.log`, etc.
- Reflections carrying `@hidden` (option bags, `Efx` itself, module
  plumbing) are omitted; they have no page and are documented inline.
- Types, defaults, and summaries are flattened to plain text with a small,
  deterministic renderer (no ids, no link markup). `throws` is included when
  a summary contains the existing "throws `Error`…" convention.
- **Alternative rejected:** commit the raw JSON. It is unstable across
  versions, larger, and invites agents to key on TypeDoc internals.

### D2 — Cheatsheet as the whole-surface view

`docs/api/cheatsheet.md` renders one line per public symbol from the same
model, grouped in `groupOrder`:

```md
## Graphics

- `setCamera3D(pos: Vec3, target: Vec3, fov: number): void` — Set the single 3D camera.
- `setLight(slot: number, opts: PointLightOptions | null): void` — Set a point-light slot.
```

- First sentence of the summary only; full prose stays in the page.
- No links, no front matter, no per-symbol headings — it is a grep target and
  a context-window-sized overview.
- **Alternative rejected:** reuse the generated Markdown index. It is split
  across 94 files, link-heavy, and already longer than the cheatsheet.

### D3 — `llms.txt` is curated; `llms-full.txt` is generated

`llms.txt` follows the conventional shape (H1, blockquote, linked sections)
and is authored in the generator as a small template with generated counts
(e.g. symbol total) so the prose stays intent-oriented:

```
# EFX
> Fixed-function PS2-era 3D engine with an embedded ES6 scripting layer …

## Start Here
- [Quickstart](README.md): a resource root with main.js
- [API cheatsheet](docs/api/cheatsheet.md): every symbol on one page
- [API reference](docs/api/README.md): per-symbol pages
- [API index](docs/api/index.json): machine-readable signatures

## Authoring
- [API design guidelines](docs/js-api.md)
- [Runnable samples](gallery/samples/curated/)
- [Type declarations](gallery/src/api/efx.d.ts)

## Requirements & rationale
- [Specs](openspec/specs/)
- [ADRs](docs/decisions/README.md)

## Build & verify
- [AGENTS.md](AGENTS.md) and [CONTRIBUTING.md](CONTRIBUTING.md)
```

`llms-full.txt` concatenates a fixed, ordered set — `README.md`,
`vision.md`, `docs/api/cheatsheet.md`, `docs/api/README.md`,
`docs/js-api.md`, `AGENTS.md`, the ADR index — with `# ---- <path> ----`
separators and a single header: `Generated by npm --prefix gallery run
docs:markdown; do not edit.` No commit hash, so ordinary commits do not churn
the file.

- **Alternative rejected:** auto-walk the tree into `llms.txt`. Link soup
  does not answer "where do I start"; the map is short enough to curate and
  still generated so drift is caught.

### D4 — One generator, two modes, existing check harness

Add `gallery/scripts/gen-agent-docs.mjs` exporting `generate({ rawJson,
outDir })` and a CLI: `--check` compares against the committed files.

- `docs:markdown` becomes `typedoc --options typedoc.markdown.json --out
  ../docs/api --json <tmp> && node scripts/gen-agent-docs.mjs --json <tmp>`.
  The temp JSON is deleted after generation.
- `gallery/scripts/check-docs.mjs` keeps its job (regenerate Markdown + the
  four derived files into a temp dir, byte-compare) and delegates the derived
  files to the same `generate()`, so generation logic exists once.
- Structural assertion in check mode: every repo-relative path in
  `llms.txt` exists, and `index.json` parses with the expected
  `schemaVersion`.
- **Alternative rejected:** a second script for the JSON/cheatsheet. Two
  renderers of the same model drift.

### D5 — Publish the site copy through `gallery/public/`

The canonical `llms.txt` / `llms-full.txt` live at the repo root (agents read
GitHub raw). `gen-agent-docs.mjs --site` copies them into
`gallery/public/llms.txt` and `gallery/public/llms-full.txt`, which
`gallery/.gitignore` marks generated; `prebuild` runs that copy so
`vite build` serves both at the site root. `pages.yml` already runs
`docs:check` first, so the copied content is current.

- **Alternative rejected:** copy into `dist/` after `vite build` (couples the
  docs step to build ordering and bypasses Vite's static handling).

### D6 — Router in `AGENTS.md`, banner in `docs/js-api.md`; no rename

`AGENTS.md` gains a "Where to look" table before the change lifecycle:

| I want to… | Read |
|---|---|
| call an API correctly | `docs/api/cheatsheet.md`, then the symbol page |
| see it working | `gallery/samples/curated/<name>/main.js` |
| know what is required | `openspec/specs/<capability>/spec.md` |
| know why it is this way | `docs/decisions/README.md` → the ADR |
| change the script API | `docs/js-api.md` + `gallery/src/api/efx.d.ts`, then `docs:check` |

`docs/js-api.md` gains a two-line blockquote banner at the very top pointing
at `docs/api/README.md`, `docs/api/cheatsheet.md`, and
`docs/api/index.json`. The existing Role paragraph stays; the banner is the
first thing both humans and retrieval hit.

- **Alternative rejected:** rename to `docs/api-design.md`. The path is
  pinned by several `js-api` requirements and referenced ~100 times; a
  normative spec delta for a retrieval improvement is not worth the churn.
  The banner plus router removes the practical failure mode.

### D7 — No spec delta, no ADR

`skip_specs: true`: no script-facing, runtime, or pinned requirement
changes. No ADR: the durable decision is "generated docs are drift-checked
and index-shaped", already embodied by ADR 0048 (generated reference) and
enforced by `docs:check`; a new ADR would restate the tooling.

## Risks / Trade-offs

- **TypeDoc JSON ids shift on any declaration edit.** → The normalized index
  carries names and signatures, never ids; output is sorted by group then
  name, so regeneration is stable except for real API changes.
- **A TypeDoc upgrade changes the JSON shape.** → Pinned version; the
  generator fails loudly on missing fields, and `docs:check` blocks the
  change until the projection is updated. `schemaVersion` makes the
  projection's own shape explicit.
- **`llms-full.txt` roughly doubles the docs payload (~120–150 KB) and
  churns when any included doc changes.** → It is generated and drift-checked;
  the header says so. Agents that cannot take it use `llms.txt` or the
  cheatsheet.
- **Flattening TSDoc to plain text loses `{@link}` relationships.** → `doc`
  URLs carry navigation; the cheatsheet is intentionally link-free.
- **The banner can go stale if the reference moves.** → Relative links and
  the intent router both point at it; `docs:check` protects generated files,
  and the banner is two lines to maintain.
- **`npm --prefix gallery run build` now depends on generated site copies.** →
  They are written by `prebuild` from committed root files, so a fresh clone
  builds without a prior `docs:markdown`.

## Migration Plan

Docs-only, single commit series; rollback is `git revert`.

1. Implement the generator and wire `docs:markdown` / `docs:check`.
2. Run `docs:markdown`, commit the four artifacts.
3. Add the router, banner, and site copy.
4. `docs:check`, `check`, and `openspec validate --strict` must pass; no
   four-target gate dispatch (no runtime or script-facing change).

## Open Questions

None blocking. Exact summary truncation for the cheatsheet (sentence vs. fixed
character count) can be settled during apply without changing the approach.
