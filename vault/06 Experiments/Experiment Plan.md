# Experiment Plan

## Method
- Time **only the kernel** with `omp_get_wtime()`, not loading or CSR building.
- Each configuration runs **at least 5 times** (`-r 5`); report the **median with the min–max range** (CSV columns `median_s`, `min_s`, `max_s`).
- **Only claim a difference between variants if it is larger than their ranges.** Identical runs on our laptops vary by up to ~30% (B1, R-MAT 20, 8 threads: 0.38–0.71 s over 8 runs; [[Results Log]], 2026-11-29).
- **Variants are interleaved:** `run.sh` runs B1, B2 and C1 of each configuration back to back and reverses their order on every other configuration. Running all of one variant first once inflated a B2/B1 ratio from ~1.2 to 1.43.
- Threads **1, 2, 4, 8, 12 on every machine**, pinned (`run.sh` sets `OMP_PROC_BIND=close`, `OMP_PLACES=threads`). 12 threads is slower and noisier than 8 on our 6- and 8-core laptops (two hyperthreads per core, a barrier every round); that is a finding to report, not a reason to drop 12 (see [[Machines]]).
- Speedup = T(B0) / T(variant), i.e. absolute, not self-relative. Efficiency = speedup / threads.
- Every run is validated against B0. Invalid runs are discarded and logged as bugs.
- Record the machine name in every CSV row.
- Close other heavy programs while benchmarking; on laptops, plug in the charger and use the high-performance power mode.

## Experiments
| # | Question | Variants | Graphs | Output |
|---|---|---|---|---|
| E1 | Does the paper's method scale on laptops? | B0, B1 | all | speedup vs threads |
| E2 | **Does C1 beat B1, and how does it compare with B2?** | B1, B2, C1 | **star-1m** (one hub, maximum contention: shows the problem exists), skewed SNAP, R-MAT with rising skew, roadNet-CA; both `-d vtx` and `-d edge` | time with range, atomics per round |
| E3 | Best threshold τ | C1 and B2 | R-MAT, web-Google, com-LiveJournal | time vs th ∈ {4,8,16,32,64}, plus B2 **"as #36's code does it"**: `th = 20000 / (2m/n)` from the graph's `n` and `m` columns, so only vertices of degree ≥ 20,000 are sampled (on com-LiveJournal none are, so B2 = B1 there, as in #36's Table 3) |
| E4 | Schedule × decomposition | B1, B2, C1 | roadNet-CA, com-LiveJournal, com-Orkut | time, imbalance ratio |
| E5 | Bucket window and block size | B1 | 2 graphs | time vs n_B, M |
| E6 | Anchor comparison with the papers | B1 (and GBBS if T10 done) | com-Orkut | ρ, speedup trend, our B1 vs their code |
| E7 | (Tier 2) Fewer rounds with C2? | B1, C2 | high-ρ graphs | ρ, time |

## Expected outcomes (from the proposal)
- B1 scales on large low-ρ graphs and is limited by round overhead on high-ρ graphs like com-Orkut.
- C1's gain over B1 grows with skew; little or no gain on roadNet-CA.
- Edge decomposition matters most on graphs with hubs.

Modest or negative results get reported and explained with the counters, not hidden.

## Figures for the report (plan now, make later)
1. Speedup vs threads, B1 and C1, per machine.
2. C1 vs B1 vs B2 time across graphs (bar chart).
3. Atomics per round, B1 vs C1.
4. Schedule × decomposition heatmap with imbalance.
5. com-Orkut anchor: ρ and speedup next to the papers' reported numbers.
