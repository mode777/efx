# Tasks

## 1. Generator and checks

- [x] 1.1 Emit `docs/api/index.jsonl` from the model (one sorted symbol per line, same JSON shape as an `index.json` entry), write it in `generate()`, and include it in `copyToSite()`. Verify: `wc -l docs/api/index.jsonl` equals `symbolCount` in `index.json`, every line parses with `JSON.parse`, and `grep -c '"name": "efx.graphics.setCamera3D"' docs/api/index.jsonl` is 1.
- [x] 1.2 Change the cheatsheet sort to a kind rank within each group (namespace, then method/property, then interface/type, then name). Verify: every `interface`/`type` line in a group follows that group's operation lines, and two consecutive `docs:markdown` runs produce identical bytes.
- [x] 1.3 Add the two assertions to `check-docs.mjs`: every `symbol.doc` path (anchor stripped) exists under the generated `docs/api`, and every symbol has a non-empty summary. Verify: a clean run passes; breaking either condition in a scratch copy of the generator output (or a temporary declaration edit) fails with the offending symbol named, then restore and re-run green.
- [x] 1.4 Add TSDoc prose and `@group Values` to `AmbientChannel` in `gallery/src/api/efx.d.ts` (comment only — no type/signature change). Verify: the regenerated `index.json` shows `AmbientChannel` under `Values` with a non-empty summary.
- [ ] 1.5 Regenerate via `npm --prefix gallery run docs:markdown` and commit `index.jsonl`, the updated `index.json`/`cheatsheet.md`/`docs/api/` pages, and `llms-full.txt`. Verify: `npm --prefix gallery run docs:check` is green and `git diff --stat` contains only intended docs/tooling files.

## 2. CI and site

- [x] 2.1 Add the `docs` job to `.github/workflows/ci.yml` (checkout, Node 20, `npm ci --prefix gallery`, `docs:check`, `check:ts-samples`). Verify: the workflow YAML parses (`python3 -c "import yaml,sys; yaml.safe_load(open('.github/workflows/ci.yml'))"` or an equivalent YAML parser) and the job has no build/emsdk steps.
- [x] 2.2 Add `Cheatsheet` and `Agent map` entries to `gallery/typedoc.html.json` and make `docs:html` run `gen-agent-docs.mjs --site` first. Verify: `npm --prefix gallery run docs:html` leaves `gallery/dist/llms.txt`, `gallery/dist/docs/api/cheatsheet.md`, `gallery/dist/docs/api/index.json`, and `gallery/dist/docs/api/index.jsonl` in place, and `dist/api/index.html` contains both nav labels.
- [x] 2.3 Record the new job in `AGENTS.md` (gate description and the docs-pipeline bullet) and `CONTRIBUTING.md` (continuous integration). Verify: both files name the docs job and say docs-pipeline changes need a gate dispatch.

## 3. Verification

- [x] 3.1 Run `npm --prefix gallery run docs:check`, `npm --prefix gallery run check`, and `npx openspec validate "polish-agent-docs-pipeline" --type change --strict`; record the output in the change summary.
- [ ] 3.2 Commit and push the branch, dispatch the gate with `gh workflow run ci.yml --ref <branch>`, and confirm the new `docs` job passes; fix and re-dispatch if it fails. Record the run URL.
- [ ] 3.3 Confirm scope: `git diff --name-only` touches only docs/tooling files plus the TSDoc-only `efx.d.ts` change (no C/JS runtime source, specs, or ADRs); record "No ADR — workflow placement and generated-output polish; ADR 0023/0048 unchanged" in the change summary.
