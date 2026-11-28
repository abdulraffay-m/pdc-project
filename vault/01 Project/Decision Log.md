# Decision Log

Newest first. Add a row whenever we decide something the others need to know. Never delete a row; if we change our minds, add a new one that replaces it.

| Date | Decision | Why | Decided by |
|---|---|---|---|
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
