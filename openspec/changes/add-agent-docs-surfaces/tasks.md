# Tasks

## 1. Generator and normalized model

- [x] 1.1 Create `gallery/scripts/gen-agent-docs.mjs` with a `buildModel(rawJson)` step that walks the TypeDoc JSON, builds `efx.*` names from `Efx`'s reference targets, drops reflections carrying `@hidden`, and sorts by group then name. Verify: run it against a pinned-TypeDoc JSON in `.tmp/`, `docs/api/index.json` parses, the symbol count equals the public page/symbol set (record the number), and no numeric reflection ids or absolute paths appear in the output.
- [x] 1.2 Implement deterministic signature rendering (parameter types, optional markers, defaults, return type), summary flattening (plain text, no `{@link}` markup), and `throws` extraction. Verify: spot-check `setCamera3D`, `drawMesh`, `setLight`, and `createFont` against `docs/api/interfaces/EfxGraphics.md`, including a required parameter, an optional parameter, and a defaulted option-bag field.
- [x] 1.3 Render `docs/api/cheatsheet.md` from the model grouped by `groupOrder`, one line per symbol, first summary sentence only. Verify: the line count equals the `index.json` symbol count, the file contains no Markdown links, and its size is reported for the record.
- [x] 1.4 Render `llms.txt` from the curated template (with generated symbol count) and `llms-full.txt` from the fixed ordered set with a "do not edit" header and `# ---- <path> ----` separators. Verify: every repo-relative link in `llms.txt` resolves to an existing file, `llms-full.txt` begins with the header, and its size is reported.

## 2. Pipeline integration

- [x] 2.1 Wire `gallery/package.json`: `docs:markdown` runs TypeDoc with `--out ../docs/api --json ../.tmp/typedoc-api.json` and then the generator; add `docs:site` to copy the two `llms` files into `gallery/public/`; add the same copy to `prebuild`; add `public/llms.txt` and `public/llms-full.txt` to `gallery/.gitignore`. Verify: `npm --prefix gallery run docs:markdown` produces all four artifacts and `git status --short` shows only the expected generated files.
- [x] 2.2 Refactor `gallery/scripts/check-docs.mjs` to render the Markdown and derived files through the shared `generate()` into a temp dir and byte-compare all outputs, with a failure message naming the stale artifact and the regeneration command. Verify: a clean run passes and reports the checked file count; a one-character edit to `docs/api/cheatsheet.md` makes it fail and names that file; revert the edit.
- [x] 2.3 Add the structural assertions to check mode: `index.json` parses with the expected `schemaVersion`, and every `llms.txt` link exists. Verify: deleting a linked file from a temp copy fails the check with that path.
- [x] 2.4 Regenerate and commit `docs/api/index.json`, `docs/api/cheatsheet.md`, `llms.txt`, and `llms-full.txt` together with the script changes. Verify: `npm --prefix gallery run docs:check` is green and `git diff --stat` matches only the intended docs/tooling files.

## 3. Agent guidance

- [x] 3.1 Add a "Where to look" intent table to `AGENTS.md` before the change lifecycle, mapping call-an-API, see-it-working, required-behavior, rationale, and change-the-API intents to exact files and commands. Update the existing docs-pipeline bullet to mention `index.json`, `cheatsheet.md`, and the root `llms.txt`. Verify: every path in the table exists, and no fact is restated from `docs/js-api.md` or the specs.
- [x] 3.2 Add the two-line "this is design guidelines, not the reference" banner at the top of `docs/js-api.md` linking `docs/api/README.md`, `docs/api/cheatsheet.md`, and `docs/api/index.json`; keep the existing Role section. Verify: the links resolve and the first lines make the distinction unambiguous.
- [x] 3.3 Add cheatsheet/index pointers to the reference landing source `gallery/src/api/README.md`, regenerate, and confirm `docs/api/README.md` carries them. Verify: `npm --prefix gallery run docs:check` passes and the generated landing page contains both links.

## 4. Verification

- [x] 4.1 Add the site copy check to the workflow if needed and verify `npm --prefix gallery run docs:site` writes `gallery/public/llms.txt` and `gallery/public/llms-full.txt`, and that `gallery/.gitignore` keeps them untracked. Confirm `pages.yml` already runs `docs:check` before the gallery build (no gate change expected).
- [x] 4.2 Run `npm --prefix gallery run docs:check`, `npm --prefix gallery run check`, and `npx openspec validate "add-agent-docs-surfaces" --type change --strict`; record the output in the change summary. No four-target gate dispatch is required — no runtime or script-facing change (ADR 0023 trigger policy).
- [x] 4.3 Confirm scope: `git diff --name-only` touches only docs/tooling files (no `gallery/src/api/efx.d.ts`, C/JS source, specs, or ADRs); record "No ADR — generated, drift-checked docs retrieval; ADR 0048 already covers the generated reference" in the change summary.
