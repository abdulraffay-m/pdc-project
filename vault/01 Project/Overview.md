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
C1 limits the contention on any hub to at most one atomic per thread per round, regardless of the hub's degree, exactly and without randomness. The contention problem is real: on a graph with one huge hub, B1 doesn't speed up past one thread, while C1 is 1.7–2.3× faster than B1 at 8–12 threads and #36's sampling 1.6–1.9×. On our SNAP and R-MAT graphs on 6-core laptops it isn't the bottleneck: C1 does up to 40–60% fewer atomics but runs level with B1 within the noise (0.92–1.24×; clearly slower only at 1 thread on skewed graphs, where there is no contention to remove); #36's sampling is 1.1–1.4× slower unless it is restricted to extreme hubs, as #36's own code does, which makes it level with B1.

**Confirmed on Raffay's machine in T9** ([[Results Log]], 2026-11-30, final run on mains, after the C1 fix of the same day). Ibrahim's and Hadeed's runs pending. This replaces the proposal's claim that C1 "runs faster than B1" on power-law graphs, which the measurements do not support.

## Honest framing
- #36 already found the hub contention problem. Our contribution is a **different, exact** fix (no randomness, no recount) and a measured comparison, not the discovery of the problem.
- The contention C1 removes is in **our B1**, which counts with one atomic per edge (simpler OpenMP), not in Julienne, which counts in a batch without atomics. B1 is "Julienne-style": Julienne's bucket structure, atomic counting. Say this plainly in the report.
- We build on the papers' **ideas** and write our own **code**. See [[Decision Log]].

## Tiers
- **Tier 1** (must finish): B0, B1, B2, C1, S, all experiments. This is a complete project on its own.
- **Tier 2** (only after the Tier 1 freeze): C2.

The freeze date is in [[Timeline]].
