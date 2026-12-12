# 0079 — Bugs block feature work: a bug-first post-F14 roadmap

Status: Accepted (2026-12, `post-f14-bug-first-roadmap`)

## Context

The F1–F16 milestone ladder pinned feature order and per-milestone gates, but
said nothing about defects. A consumer (`efx-playground`) shipping against EFX
v0.6.0 on macOS ARM64 observed two correctness failures: a large 2D text batch
after a skinned-mesh 3D draw intermittently corrupts glyph atlases or drops a
frame (B1), and `--capture-frame` intermittently writes a blank or partial PNG
(B2). The consumer survives with ordering, mesh-avoidance, font-warm-up, and
capture-retry workarounds. Without a roadmap rule, a feature proposal could be
approved while both defects remain, and the workarounds could be mistaken for
fixes.

## Decision

The `feature-roadmap` capability defines a post-F14 bug-first priority ladder:
B1 and B2 are P0 release blockers, and every remaining feature item (F17–F20
and any future item) depends on both. No feature item may be proposed,
approved, scheduled, or started until B1 and B2 pass their four-target
regression gates. Any newly reported correctness bug is inserted ahead of all
feature items. B1 and B2 remain separate entries and separate follow-up
changes (`fix-render-order-glyph-corruption`,
`fix-capture-frame-determinism`), each with its own failing regression test,
even if they share a root cause. A bug is not closed by documenting a
consumer-side workaround; the upstream engine, player, or tooling must work
without it, and the consumer keeps the workaround until the upstream fix
lands. Already-completed and gated F15/F16 milestones are not retroactively
reordered.

## Consequences

- Roadmap order is enforceable: a proposal that skips B1/B2 is out of order by
  the same rule that already governs milestone predecessors.
- Feature work has no credible verification while rendering or capture is
  nondeterministic; the gate accepts delayed features as the cost of sound
  golden and repeated-run evidence.
- Bug triage gains a mandatory shape: type, priority, predecessors,
  reproducible evidence, acceptance test, affected capability spec(s), and
  required verification.
- A shared root cause still costs two acceptance gates, but prevents one
  symptom's test from masking the other.
- Consumer workarounds remain in place until the gate passes, so the upstream
  fix is proven against the same scenario the consumer actually hit.

## Rejected alternatives

- **Parallel feature work while B1/B2 are open** — bakes ordering constraints
  into consumer code and weakens every feature's golden evidence.
- **Documenting the consumer workarounds as the fix** — hides the defect and
  leaves other consumers exposed; explicitly forbidden by the roadmap.
- **One combined B1+B2 entry** — loses per-bug evidence and separate
  acceptance gates.
- **Renumbering F1–F16 to reuse the brief's F15–F18 IDs** — rewrites the
  historical ladder; new IDs start at F17 instead.
- **Keeping the backlog only in issues or `AGENTS.md`** — not enforceable by
  strict OpenSpec validation and splits the order of record.
