# Decision Log

Newest first. Add a row whenever we decide something the others need to know. Never delete a row; if we change our minds, add a new one that replaces it.

| Date | Decision | Why | Decided by |
|---|---|---|---|
| 2026-11-29 | C1 flushes each thread's hub counts into `cnt[v]` with one atomic per (thread, hub) per round, instead of the design's merge that summed every hub over all threads; `o.st.atom` counts the flushes too | Measured on R-MAT 20 skewed: the merge was ~30% of C1's edge time at 8 threads, because it read every thread's counter line per hub and needed a sequential dedupe pass. The flush reads only the thread's own counters, cut C1 from 1.06–1.16× to 1.00–1.03× B1 (vtx), and makes the gather and clamp B1's code again. Still exact (same additions, before the clamp). Inside `hybrid.cpp` only; no interface change. See [[C1 Hybrid Update]] | Hadeed |
| 2026-11-28 | B1, B2 and C1 will share one round loop with hook points, extracted after B2 and C1 exist as code; until then B2 and C1 copy B1's loop and keep it structurally identical | One loop guarantees the variants differ only in how they count, so the comparison is fair by construction, and a fix lands once. Extracting it after B2 and C1 exist means the hooks fit real code instead of design notes; the fuzz harness re-verifies all three | Group (proposed by Raffay) |
| 2026-11-28 | B2 returns B1's answer if its recount detects a sampling error (instead of #36's restart with a larger μ) | Always exact, little code; errors should be rare and are counted. Needed because our buckets jump levels, which #36's one-level-at-a-time `Validate` doesn't cover (see [[B2 Sampling Baseline]]) | Raffay |
| 2026-11-28 | Add a `-ch` chunk-size flag, and `ch` and `M` columns to the CSV row (`...,sched,ch,dec,nb,M,th,...`); chunk sweep only with `-d vtx -s dynamic`, `ch` ∈ {0, 64, 1024} | Without the columns, E5 block-size rows and chunk-sweep rows look identical and `plot.py` keeps only the last one. No results existed yet, so the order could still change. In edge mode a chunk counts pieces, not vertices, so it isn't comparable there | Raffay (asked by Hadeed) |
| 2026-11-28 | B1 counts degree drops with one atomic increment per edge, not Julienne's histogram (semisort); the report calls B1 "Julienne-style" and says so | Simpler OpenMP code; it is the usual shared-memory baseline, and it is the cost C1 targets. C1 is framed as degree-aware private counters vs plain atomics, with Julienne's histogram as the third, atomic-free option | Ibrahim (raised by Hadeed) |
| 2026-11-28 | `for_edges` returns `double` (this round's max/mean edges per thread) instead of `void` | It takes `const Opts&`, so it had no way to report the imbalance the S study needs; returning it keeps every existing call compiling | Ibrahim |
| 2026-11-27 | Tier 1 freeze on Wed 2 Dec 2026; final deadline Fri 4 Dec 2026 (replaces the proposal's 30 Nov freeze) | The proposal's dates slipped; the guide fixes the deadline at 4 Dec | Raffay |
| 2026-11-27 | GBBS submodule URL is `https://github.com/ParAlg/gbbs` (the proposal and vault had `ParAlgo`, which doesn't exist) | Typo found when adding the submodule | Raffay |
| 2026-11-27 | Variants return `std::vector<int>` instead of `int*` (changes the earlier plan) | No manual memory handling, same speed | Raffay |
| 2026-11-27 | GBBS goes in as a git submodule under `external/gbbs`, used only for reading and the reference run | Keeps their code clearly separate from ours; satisfies acknowledgement rules | Raffay |
| 2026-11-27 | We reimplement from the papers' ideas; no code is taken from GBBS or #36's code | OpenMP is needed for the S study; the viva needs code we can explain; the proposal commits to it; the course comment said to avoid the full framework | Group |
| 2026-11-27 | com-Orkut is the anchor graph for comparison with both papers | Teacher's defence question on datasets; it fits in 16 GB | Group |
| 2026-11-27 | Thread counts 1, 2, 4, 8, 12 | Teacher's defence comment | Group |
| 2026-11-27 | Raffay is group lead; T0 repo setup moves to Raffay and README to Ibrahim |  Raffay owns the repo and leads coordination | Raffay |
| 2026-11-27 | Rebalanced work split (see [[Roles]]) | The proposal's split overloaded Hadeed and left two members without a contribution to defend | Group |
| 2026-11-27 | Submitted code is commented | Milestone 3 grades "proper comments" | Group |
| Milestone 2 | Scope is k-core only, not Δ-stepping | More traffic through buckets; exact output makes checking easy | Group |
| Milestone 2 | No MPI | k-core needs a global sync every round, over thousands of rounds | Group |
| Milestone 2 | Paper #36's sampling is baseline B2 | Project guide: a newer paper on the same idea becomes the baseline | Group |
