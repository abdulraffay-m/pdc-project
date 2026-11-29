# Overview

## The problem
**k-core decomposition** gives every vertex a *core number*: the largest k such that the vertex survives in a subgraph where everyone has at least k neighbours. It's computed by **peeling**: repeatedly delete the lowest-degree vertex, and the level at which it's deleted is its core number. Background is in [[k-core and Peeling]].

Peeling is hard to parallelise because each round depends on the one before it.

## The paper (Julienne, #20)
Julienne keeps vertices in **buckets** by current degree, so each round only touches what changed. That makes parallel k-core **work-efficient**: O(n + m) total work, the same as the sequential BZ algorithm. Details in [[Paper 20 - Julienne]].

## The newer paper (#36)
Liu, Dong, Gu and Sun (SIGMOD 2025) name two problems. Julienne's batched ("offline") peel synchronises all threads every subround, which **VGC** (local queues) reduces. Faster "online" peels that decrement degrees with atomics (ParK, PKC) suffer **hub contention**, which **sampling** reduces. Julienne itself has no contention problem: it counts degree drops in a batch, without atomics (see the correction in [[Paper 20 - Julienne]]). The project guide says a newer paper on the same idea becomes our baseline, so we use a simplified version of its sampling as **B2**. Details in [[Paper 36 - Liu et al 2025]].

## What we build
| Id | What | Whose idea |
|---|---|---|
| B0 | Sequential BZ peeling, the reference | Batagelj and Zaversnik |
| B1 | Julienne-style OpenMP peeling | Julienne |
| B2 | Simplified sampling baseline | Paper #36 |
| **C1** | **Degree-aware hybrid hub update** | **Ours** |
| **S** | **Scheduling and decomposition study** | **Ours** |
| C2 | Local-queue peeling (stretch) | Paper #36 (VGC), credited |

Full table: [[Variants]].

## Our claim, in one sentence
C1 limits the contention on any hub to at most one atomic per thread per round, regardless of the hub's degree, exactly and without randomness. The contention problem is real: on a graph with one huge hub, B1 stops scaling while C1 and #36's sampling are 1.3–1.9× faster at 8–12 threads (1.6–1.9× with the vertex split). On our SNAP and R-MAT graphs at laptop thread counts it isn't the bottleneck: C1 does 40–60% fewer atomics and roughly matches B1 at 8 threads, but is about 10–30% slower at 1 and 12 threads and on com-LiveJournal (first, single-run measurements, no ranges yet); #36's sampling costs extra unless it is restricted to extreme hubs, as #36's own code does.

**To confirm in T9.** First evidence: [[Results Log]], 2026-11-29 entries (Raffay: star graph, thread counts, B2 threshold; Hadeed: C1 merge vs flush). This replaces the proposal's claim that C1 "runs faster than B1" on power-law graphs, which the first measurements did not support.

## Honest framing
- #36 already found the hub contention problem. Our contribution is a **different, exact** fix (no randomness, no recount) and a measured comparison, not the discovery of the problem.
- The contention C1 removes is in **our B1**, which counts with one atomic per edge (simpler OpenMP), not in Julienne, which counts in a batch without atomics. B1 is "Julienne-style": Julienne's bucket structure, atomic counting. Say this plainly in the report.
- We build on the papers' **ideas** and write our own **code**. See [[Decision Log]].

## Tiers
- **Tier 1** (must finish): B0, B1, B2, C1, S, all experiments. This is a complete project on its own.
- **Tier 2** (only after the Tier 1 freeze): C2.

The freeze date is in [[Timeline]].
