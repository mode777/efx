# Proposal

## Why

The completed milestone ladder (F1–F16) has no rule that forbids new feature
work while correct rendering and deterministic capture are still broken. The
`efx-playground` consumer hit two such defects on EFX v0.6.0 (macOS ARM64): a
large 2D text batch drawn after a skinned-mesh 3D draw intermittently
corrupts glyph atlases or drops a frame, and `--capture-frame` intermittently
writes a blank or partial PNG. The consumer survives by reordering UI draws,
avoiding custom 3D floor/grid/ring meshes, pre-warming fonts, and retrying
captures. Those are workarounds, not fixes, and without a roadmap gate the
next feature proposal can be approved while both defects remain.

This change appends a bug-first backlog to the `feature-roadmap` capability
so correctness work has an explicit, enforceable position ahead of every
feature item.

## What Changes

- **Append a Post-F14 bug-first backlog requirement** to the
  `feature-roadmap` spec without modifying, renumbering, renaming, or
  rewriting any existing requirement or scenario. F1–F16 stay exactly as
  recorded.
- **Add B1 (P0, 2D/3D draw-order and glyph-atlas corruption)** and
  **B2 (P0, deterministic headless capture)** as separate release-blocking
  backlog entries, each with its own reproducible evidence, acceptance test,
  affected capability specs, and follow-up OpenSpec change name.
- **Gate every new feature item on B1 and B2**: F17 (2D clipping/scissor),
  F18 (3D viewport/scissor), F19 (animation clip metadata), and F20
  (async/incremental resource loading) are P1 and MUST NOT be proposed,
  approved, scheduled, or started until both bugs pass their four-target
  regression gates.
- **Preserve the priority rule**: any newly discovered correctness bug is
  inserted ahead of all feature items; a bug is never closed by documenting a
  consumer-side workaround.
- **Record the governance decision** in ADR 0079 and point `AGENTS.md` at the
  backlog so an agent reading only the guidance file knows feature work is
  blocked behind B1/B2.

**ID note.** The brief names the new features F15–F18, but this repository
already defines and gates F15 (`animation-library`/`gltf-document`) and F16
(`standalone-export`). To keep milestone IDs unique and sequential, the new
feature entries are numbered F17–F20 in the same order; the brief's follow-up
change names are unchanged. This is the only ID adjustment.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `feature-roadmap`: appends one requirement defining the post-F14 bug-first
  priority ladder, its entries, and its gating scenarios. Every existing
  requirement and scenario is preserved verbatim.

## Impact

- `openspec/specs/feature-roadmap/spec.md` gains the new appended requirement
  (through this change's delta).
- `AGENTS.md` gains a short pointer to the backlog and its blockers; the
  maintenance rule keeps the detail in the roadmap spec and the ADR.
- `docs/decisions/0079-bug-first-roadmap-governance.md` (new) records the
  durable priority rule; `docs/decisions/README.md` indexes it.
- **No** engine, player, tooling, test, gallery, `gallery/src/api/efx.d.ts`,
  generated `docs/api/`, `docs/js-api.md`, or consumer changes. Each backlog
  item becomes its own follow-up change and names its own capability spec(s).
- **No four-target gate dispatch.** This is a spec/ADR/guidance change only;
  the applicable verification is `npx openspec validate
  "post-f14-bug-first-roadmap" --type change --strict` plus the archive-time
  spec validation. No runtime behavior changes.

## Non-goals

- No fix for B1 or B2, and no implementation of F17–F20.
- No API surface, type document, generated reference, or gallery change.
- No changes to the `efx-playground` consumer or its workarounds.
- No new capability spec for any backlog item; follow-up changes name their
  own capabilities (for example `render-order`, `golden-image`, `2d-draw`,
  `3d-core`, `animation-library`, `resource-loading`).
- No renumbering, renaming, or rewriting of F1–F16, and no dates or delivery
  commitments.
- No acceptance of consumer-side workarounds as fixes.

## ADR

New ADR `docs/decisions/0079-bug-first-roadmap-governance.md`: the bug-first
ordering and the "bugs block feature work" rule is a durable cross-cutting
governance decision that every future proposal must obey, so it belongs in
the ADR index rather than only in a change record.
