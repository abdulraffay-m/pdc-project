# Shared Round Loop for B1, B2, C1 (deferred)

Status: **deferred** on 2026-11-29 (Raffay). Not built before the freeze. Kept here so we can come back to it. See [[Decision Log]].

## What it is
One round loop (next bucket, peel, edge loop, gather, clamp, re-file) used by B1 (`julienne.cpp`), B2 (`sample.cpp`) and C1 (`hybrid.cpp`), so the three differ **only** in how they count a lost neighbour. Any speed difference would then come from the counting by construction.

## Why it was deferred
- **Time:** about half a day to a day (design, plan, three variants, review, re-benchmarking), right before the Wed 2 Dec freeze, pushing final T9 runs back by the same amount.
- **Risk:** it changes Ibrahim's B1, Hadeed's C1 and Raffay's B2 just before the freeze; all three would have to re-learn the loop for the viva.
- **Low drift today:** B2 was checked line by line against B1, and C1 marks every line that differs from B1 with `C1:`.
- **Noise:** variant differences are ~±10% while identical runs vary −20% to +45%, so small loop differences can't change a conclusion.

**Replaced by a control experiment** ([[Experiment Plan]], E2): switch each variant's special counting off and check it runs at B1's speed. C1 with `th = 1e9` has no hubs and counts exactly like B1; B2 with `th = 1e9` samples nothing and counts exactly like B1. If both match B1 within their ranges, the loop copies cost the same, which is measured evidence rather than a code-structure argument.

## When to come back to it
- The control experiment shows C1 or B2, with its counting switched off, **slower than B1 by more than the ranges**: the copies have drifted, and the comparison needs the shared loop.
- An examiner or reviewer questions whether the three variants are comparable.
- After the deadline, for the optional research-paper version, or if the code is reused.

## How the three variants differ today (recon, 2026-11-29)
| Point in the round | B1 | C1 | B2 |
|---|---|---|---|
| Before peeling starts | — | pick hubs, per-thread counters | per-vertex samplers |
| New level, before peeling | — | — | check 2 (may fall back to B1) |
| Edge loop, hub target | atomic `cnt[v]++` | private count | random sample (`smp_cnt`, `stamp`) |
| After the edge loop | — | flush: one atomic per (thread, hub) | — |
| After the clamp | — | — | recounts (may fall back to B1) |
| End of round | — | — | check 1, re-file |
| Atomics counted | sum of `cnt` | non-hub `cnt` + flushes | sum of `cnt` + sample and stamp atomics |

## The two options considered
**A. One loop template, each variant supplies a small "policy"** (preferred if we do it).
- `src/peel.h` holds the loop once: `template <class Policy> std::vector<int> peel(const G&, Opts&, Policy&)`. `jul`, `smp` and `hyb` become a short policy struct each plus a one-line wrapper.
- Hook points: setup; new level (may abort); count a lost neighbour in the edge loop; after the edge loop (C1's flush); after the clamp (B2's recounts, may abort); end of round (B2's check 1); finish (add counters to `o.st`). "Abort" means: run the same loop with B1's policy and return that answer.
- The compiler inlines the hooks, so there is no speed cost, and the loop code is identical by construction.
- Cost: templates are more to explain in the viva; everyone has to understand `peel.h`.

**C. Shared helper functions only.**
- The peel step, gather and clamp become shared functions; each file keeps its own edge loop and control flow.
- Less to explain, but the three loops can still drift apart, so "identical code" is not guaranteed, which weakens the reason for doing it at all.

Ruled out: hooks through function pointers or `std::function`. An indirect call per edge would slow every variant and skew the comparison.

## Pitfalls to remember if we build it
- **`gone` vs `state`:** B1 and C1 use a `gone` byte; B2 uses one `state` byte (live / peeled / sampled) so its edge loop reads one byte per edge. The shared loop should own the `state` byte for all three (B1 and C1 simply never set "sampled").
- **Atomics:** unify how `o.st.atom` is counted (C1 must not double-count its flushes in the clamp's `cnt` sum).
- **Speed must be measured, not assumed:** B1, B2 and C1 before and after, alternated (ABBA), with ranges; no variant may get slower beyond the noise.
- **Verification:** fuzz harness, test_jul / test_smp / test_hyb grids, and the mutation checks used for B2.
- B2's two known minor items (a test that a frontier hub is never re-filed; check 2's per-level scan) would be handled there; see [[B2 Sampling Baseline]].
