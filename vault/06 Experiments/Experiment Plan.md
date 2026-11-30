# Experiment Plan

## Method
- Time **only the kernel** with `omp_get_wtime()`, not loading or CSR building.
- Each configuration runs **at least 5 times** (`-r 5`); report the **median with the min–max range** (CSV columns `median_s`, `min_s`, `max_s`).
- **Only claim a difference between variants if it is larger than their ranges.** Identical runs on our laptops varied from about −20% to +45% around the median (B1, R-MAT 20, 8 threads: 0.38–0.71 s over 8 runs, median 0.49 s; [[Results Log]], 2026-11-29).
- `min_s`/`max_s` come from the repeats inside **one** process; separate processes vary more (memory and thread placement differ). For the headline comparisons (E1, E2), run the `run.sh` sweep **twice** and check that the conclusion holds in both.
- **Variants are interleaved:** `run.sh` runs B1, B2 and C1 of each configuration back to back and reverses their order on every other configuration. Running all of one variant first once inflated a B2/B1 ratio from ~1.2 to 1.43.
- Threads **1, 2, 4, 8, 12, up to each machine's hardware threads** (Raffay and Hadeed: 12; Ibrahim: 8; see [[Machines]]). `run.sh` skips any thread count above the machine's (oversubscribed runs were measured ~100× slower) and pins threads (`OMP_PROC_BIND=spread`, `OMP_PLACES=threads`). 12 threads is slower and noisier than 8 on the 12-thread laptops (two hyperthreads per core, a barrier every round); that is a finding to report, not a reason to drop 12.
- Speedup = T(B0) / T(variant), i.e. absolute, not self-relative. Efficiency = speedup / threads.
- Every run is validated against B0. Invalid runs are discarded and logged as bugs.
- Record the machine name in every CSV row.
- Close other heavy programs while benchmarking; on laptops, plug in the charger and use the high-performance power mode.

## How to run the final set (T9)
Every machine runs the same script, so all three produce the same rows:
```
KCORE_MACHINE=<name> scripts/t9.sh                  # E2c E2 E1 E3 E4 E5, ~3.5 h on the 7.3 GB laptop
KCORE_MACHINE=<name> T9_PASS=2 scripts/t9.sh E2 E1  # the second pass of the headline experiments
```
Output: `results/t9/<machine>/<exp>.csv` (second pass in `pass2/`), log in `t9.log` next to them. After an interruption, run it again: finished experiments are skipped, the unfinished one starts over. Missing graphs and graphs too big for the machine are skipped and noted in the log. The exact grid of each experiment is in the script; most of the time is loading graphs, since every row is a fresh process.

**Figures:** run `plot.py` once per experiment, with every machine's file for it, e.g. `python3 scripts/plot.py -o results/plots/E2 results/t9/*/E2.csv`. Never pass several experiments together: they share some configurations, and `plot.py` keeps only the last row of a configuration, so B1 from E5 could land next to C1 from E2. Variants are compared at `-t "1 8"` (default), not 12, which stalls on the 12-thread laptops; whiskers show the fastest and slowest repeat.

## Experiments
| # | Question | Variants | Graphs | Output |
|---|---|---|---|---|
| E1 | Does the paper's method scale on laptops? | B0, B1 | all | speedup vs threads |
| E2 | **Does C1 beat B1, and how does it compare with B2?** | B1, B2, C1 | **star-1m** (one hub, maximum contention: shows the problem exists), skewed SNAP, R-MAT with rising skew, roadNet-CA; both `-d vtx` and `-d edge`. **Control rows:** C1 and B2 with `-th 1e9` (no hubs, nothing sampled, so both count exactly like B1) on R-MAT 20 skewed and com-LiveJournal at 1 and 8 threads; they must match B1 within the ranges. That shows the three loop copies cost the same, in place of the shared loop ([[Shared Loop (deferred)]]) | time with range, atomics per round |
| E3 | Best threshold τ | C1 and B2 | R-MAT, web-Google, com-LiveJournal | time vs th ∈ {4,8,16,32,64}, plus B2 **with #36's degree threshold**: `th = 20000 / (2m/n)` from the graph's `n` and `m` columns, so only vertices of degree ≥ 20,000 are sampled (on com-LiveJournal none are, so B2 = B1 there, as in #36's Table 3). Only the threshold matches #36's code: our μ stays 4c·ln n ≈ 183 samples before a recount, against ≈ 3,600 in their code ([[Results Log]], 2026-11-29, item 4) |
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
