# Tasks

## 1. Roadmap requirement

- [x] 1.1 Append the `Post-F14 bug-first backlog` requirement to
  `openspec/specs/feature-roadmap` through
  `specs/feature-roadmap/spec.md`: the priority ladder, the B1/B2 P0
  blockers, the F17–F20 P1 feature entries (the brief's F15–F18 renumbered
  because F15/F16 already exist), the per-entry problem/evidence/desired
  behaviour/acceptance/capability/verification fields, and the required
  scenarios. Verify: `git diff` on the spec delta is additions only, and
  every existing F1–F16 requirement and scenario name still appears verbatim
  in `openspec/specs/feature-roadmap/spec.md` after apply.
- [x] 1.2 Confirm the feature entries carry their follow-up change names
  (`add-2d-clip-rect`, `add-3d-viewport-scissor`,
  `add-animation-clip-metadata`, `add-async-resource-loading`) and that B1/B2
  carry `fix-render-order-glyph-corruption` and
  `fix-capture-frame-determinism`. Verify: all six names appear once in the
  new requirement and the table order is B1, B2, F17, F18, F19, F20.

## 2. Governance records

- [x] 2.1 Write `docs/decisions/0079-bug-first-roadmap-governance.md` using
  `docs/decisions/TEMPLATE.md` (context, decision, consequences, rejected
  alternatives) and add its row to `docs/decisions/README.md`. Verify: the ADR
  link resolves, the index row is last, and the ADR states the bug-first rule,
  separate bug entries, and the no-workaround-as-fix rule.
- [x] 2.2 Add the short post-F14 blocker pointer to the `AGENTS.md` status
  block, leaving the detailed order in the roadmap spec and ADR. Verify: the
  pointer names B1, B2, F17–F20, and ADR 0079, and restates no roadmap detail
  that belongs in the spec.

## 3. Verification and archive

- [x] 3.1 Run `npx openspec validate "post-f14-bug-first-roadmap" --type
  change --strict` and record the output. Verify: it reports the change valid
  with zero errors.
- [x] 3.2 Confirm the change is planning-only: `git diff --name-only` touches
  only the OpenSpec change, `openspec/specs/feature-roadmap/spec.md` (via
  archive), `AGENTS.md`, and `docs/decisions/`; no `src/`, `gallery/`,
  `docs/api/`, `docs/js-api.md`, test, or consumer file changes. Record that
  no four-target gate dispatch is required (no runtime behavior change).
- [x] 3.3 Apply and archive with `npx openspec archive
  "post-f14-bug-first-roadmap" --yes`, then validate the updated spec. Verify:
  the change moves under `openspec/changes/archive/` with all existing
  requirements intact and the new requirement present in
  `openspec/specs/feature-roadmap/spec.md`, and the follow-up order is
  recorded as B1 → B2 → F17–F20.
