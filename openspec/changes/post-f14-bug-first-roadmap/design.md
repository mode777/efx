# Design

## Context

The `efx-playground` consumer shipped against EFX v0.6.0 on macOS ARM64 and
reported two correctness defects: interleaved 2D text and skinned-mesh 3D
draws can corrupt glyph atlases or drop a frame (B1), and `--capture-frame`
can intermittently write a blank or partial PNG (B2). The consumer's
`docs/feasibility.md` and `README.md` record the workarounds it currently
needs. The existing `feature-roadmap` spec ends at the F16 milestone and says
nothing about defects, so the roadmap cannot stop a feature proposal from
being approved on top of broken rendering and capture.

The roadmap is the repository's declared system of record for milestone
order (`AGENTS.md` points at it; the spec pins the order). Appending the
backlog there, rather than adding an external issue list, keeps one authority
for "what may be worked on next" and lets strict OpenSpec validation enforce
the gate.

## Goals / Non-Goals

**Goals:**

- Make B1 and B2 explicit, separately tracked P0 release blockers.
- Make every remaining feature item depend on both blockers.
- Keep each item's evidence, acceptance test, affected capabilities, and
  follow-up change name in one place.
- Make the rule durable through ADR 0079 and a short `AGENTS.md` pointer.
- Preserve F1–F16 verbatim.

**Non-Goals:**

- No engine, player, harness, tooling, gallery, type-document, generated
  reference, or consumer change.
- No root-cause analysis or fix design for B1/B2; the follow-up changes do
  that with a failing test first.
- No implementation detail or scheduling dates for F17–F20.
- No new capability specs; each follow-up change names its own.

## Decisions

### D1 — Correctness bugs are P0 and block all remaining feature work

The priority ladder is B1, B2, then F17–F20. B1 and B2 have no predecessors
and no feature item may start before both pass their four-target regression
gates. This is stronger than ordinary milestone ordering because a bug can be
discovered at any time and a green feature gate elsewhere says nothing about
render-order or capture correctness.

F15 and F16 are already implemented, gated, and archived; the spec explicitly
states that the new policy binds F17–F20 and future work rather than
retroactively invalidating completed milestones. Without that clause the
requirement would contradict the two existing F15/F16 requirements.

### D2 — B1 and B2 stay separate entries and separate changes

They may share a root cause (for example, a display-list/readback
synchronization seam), but they have different observable symptoms,
different acceptance tests, and different affected capabilities. Combining
them would let one test mask the other and would violate the requirement that
each bug carry its own reproducible acceptance test. If investigation finds a
shared root cause, the two follow-up changes may share a fix, but each still
closes on its own gate.

### D3 — New feature IDs start at F17

The brief labels the four features F15–F18, but F15 (`animation-library`,
`gltf-document`) and F16 (`standalone-export`) already exist and are gated.
Reusing either ID would make the ladder ambiguous. The entries are therefore
numbered F17–F20 in the brief's order, and the follow-up change names from the
brief are kept unchanged. This is the only ID adjustment and it preserves the
required priority order.

### D4 — Evidence is recorded as consumer-observed behaviour, not as a spec of the fix

The backlog records what the consumer observed (EFX v0.6.0, macOS ARM64,
`efx-playground`) and what upstream behaviour is required, but it does not
prescribe the fix. The failing regression test and root-cause work belong to
the follow-up changes; this keeps the roadmap from freezing an implementation
guess.

### D5 — A durable governance rule gets an ADR

The bug-first ordering applies to every future proposal and outlives this
change. It is therefore recorded as ADR 0079 and indexed in
`docs/decisions/README.md`. The spec remains the normative requirement; the
ADR records why parallel feature work and workaround-as-fix were rejected.

### D6 — Verification is the docs/spec path only

No runtime file changes, so the four-target gate is not dispatched (ADR 0023
trigger policy). Verification is strict change validation before apply and
spec validation through archive, plus a scope check that no engine, API, or
generated file changed. The docs job (`docs:check`, `check:ts-samples`) is not
triggered because `gallery/src/api/efx.d.ts` and the docs pipeline inputs do
not change.

### D7 — Unmanaged resources

Not applicable: this change exposes no resource, class, or slot bank to
scripts and adds no native allocation. The ADR 0011/0012 memory discipline is
unchanged.

## Rejected alternatives

- **Parallel feature work** — letting F17–F20 proceed while B1/B2 are open
  would bake ordering constraints into consumer code and make later fixes
  breaking. Rejected because correctness is the prerequisite for credible
  feature verification.
- **Documenting the consumer workarounds as the fix** — reordering UI draws,
  avoiding meshes, pre-warming fonts, and retrying captures hide the defect
  and leave other consumers exposed. Rejected by the explicit requirement that
  upstream works without the workaround.
- **One combined B1+B2 entry** — loses per-bug evidence and per-bug
  acceptance gates. Rejected in favour of two entries and two changes.
- **Renumbering/rewriting F1–F16 to make room for the brief's IDs** — rewrites
  the historical ladder and breaks every existing milestone reference.
  Rejected; new IDs start at F17.
- **Keeping the backlog outside OpenSpec (issues or AGENTS.md only)** — cannot
  be enforced by strict validation and splits the order of record. Rejected;
  the roadmap spec is the authority and `AGENTS.md` only points at it.
- **Adding ADR-free governance** — the rule changes how every future proposal
  is sequenced; leaving it only in a change record would lose it at archive.
  Rejected; ADR 0079 records it.

## Risks / Trade-offs

- **Evidence is macOS-only today.** The acceptance gates require all four
  targets, so the fix cannot be declared complete on the strength of the
  original report alone.
- **A shared root cause may make two fixes land together.** The spec still
  requires two separately passing regression gates; the changes may coordinate
  but not collapse.
- **Roadmap entries can age.** The follow-up changes own reproduction and
  may refine the evidence when they start; the roadmap keeps the symptom and
  gate, not a frozen stack trace.
