# Results Log

Write a short entry every time you run something worth keeping. The raw numbers live in `results/*.csv`; this is for what they **mean**. The report gets written from here.

Template: `Templates/Result Entry.md`.

---

<!-- newest entries on top -->

## 2026-11-29: driver runs jul and smp, verified against B0 (Hadeed)
- **Who / machine:** Hadeed, i5-13420H (8C/12T), WSL2 Ubuntu 24.04, gcc 13.3, `-O3 -march=native`.
- **Command:** `bin/kcore -g <graph> -a <bz|jul|smp> -t <1|2|4|8> -s <static|dynamic|guided> -d <vtx|edge> -r 3`, every combination, on `tiny.txt`, the slide example, a star with 10⁵ leaves, R-MAT scale 16 skewed (a = 0.57) and R-MAT scale 16 flat (a = 0.25).
- **What we saw:** 360 runs, 0 failed. Every repeat equals B0 and passes `is_core`, so the driver's `Opts` hookup (T7b) passes the settings through correctly. `make test`: 2495 run, 0 failed.
- **Side finding (1 repeat, small graph, not a benchmark):** on R-MAT 16 skewed at 4 threads with `-s dynamic -d vtx`, imbalance rises with the chunk size: 1.70 (`ch` 0), 3.47 (`ch` 64), 3.94 (`ch` 1024), and B1's time goes 12 → 17 → 22 ms. Most of the 285 rounds have small frontiers, so a big chunk hands the whole frontier to one thread. Worth checking in the E4 chunk sweep on the real graphs.
- **Goes in report?** The verification yes (correctness section, with T9's runs). The chunk effect only if T9 confirms it on real graphs.

## 2026-11-29: B2 vs B1, first speed check (Raffay)
- **Who / machine:** Raffay, Ryzen 5 5625U, WSL2 (graph in the WSL filesystem), `-O3 -march=native`, default parameters (`th = 16`).
- **Command:** throwaway program (not the driver: `jul` and `smp` aren't hooked into it yet), B1 and B2 alternated (B2 B1 B1 B2 ×2) so heat and order can't favour either; median of 4.
- **What we saw** (B2 time / B1 time; all runs exact, no fallbacks):

  | Graph | 1 thread | 8 threads | Atomics B1 → B2 |
  |---|---|---|---|
  | R-MAT 20 skewed | 1.25 (1.07 s → 1.33 s) | 1.17 (0.32 s → 0.38 s) | 15.1 M → 10.2 M (−33%) |
  | com-LiveJournal | 1.09 (5.31 s → 5.81 s) | 1.12 (1.45 s → 1.61 s) | 33.3 M → 32.5 M (−2%) |

  Final code (after the review fixes, which also count B2's stamp atomics). An earlier run of the same comparison, before those fixes, gave 1.20 / 1.11 and 1.06 / 1.14: differences of about ±5% in both directions, while B1 itself ran ~5% slower in the later session, so treat ±5% as noise between sessions.

- **Why we think it happened:** at 1 thread there is no contention, so B2's extra time is overhead: mostly recounts (on R-MAT ~32 M neighbour reads, as many as the edge loop; #36's validity rule recounts a hub after it loses ~25% of its neighbours) and setting up the per-vertex samplers. The gap shrinks with threads on R-MAT, consistent with sampling paying off only under heavier contention; #36 measured on 96 cores. At default `th`, LiveJournal has few hub edges, so sampling barely applies (−2% atomics).
- **Before two overhead fixes** the ratios were 1.31 / 1.19 (R-MAT) and 1.17 / 1.12 (LJ): a separate sampler flag per vertex cost an extra memory read per edge, and check 1 re-scanned all ~13 k hubs every round. Both fixed (see T4 PR). A first naive measurement that always ran B1 first overstated the gap (up to 1.43); alternate order in all comparisons.
- **Goes in report?** Yes: E2 discussion (B2 vs B1), after T9 confirms it with the driver on all machines, plus the τ sweep (E3), since `th` decides how many edges are sampled.

## 2026-11-28: all SNAP graphs verified, B0 baselines (Raffay)
- **Who / machine:** Raffay, Ryzen 5 5625U, WSL2 Ubuntu 22.04 (4.8 GB visible), gcc 11.4
- **Command:** `KCORE_MACHINE=raffay bin/kcore -g data/<graph>.txt -a bz -r 3`
- **What we saw:**

  | Graph | n | m | B0 median | Peak RSS |
  |---|---|---|---|---|
  | roadNet-CA | 1,965,206 | 2,766,607 | 0.24 s | 0.32 GB |
  | com-Youtube | 1,134,890 | 2,987,624 | 0.21 s | 0.17 GB |
  | web-Google | 875,713 | 4,322,051 | 0.33 s | 0.29 GB |
  | com-LiveJournal | 3,997,962 | 34,681,189 | 3.11 s | 1.68 GB |

  Every n and m equals SNAP's published count, and every run is `valid=1` (B0 passes `is_core`).
- **Why it matters:** the loader is right on real data (web-Google is directed on SNAP, so its m confirms symmetrise + dedupe), and com-LiveJournal fits in 4.8 GB with room to spare, so Raffay's machine can run every graph except com-Orkut.
- **Download note:** SNAP limits the speed of each connection (5-9 KB/s each, while the same line gets ~890 KB/s from a CDN). `get_data.sh` uses aria2c with up to 16 connections when installed; all four graphs then took 15 minutes instead of an estimated 7-8 hours.
- **Goes in report?** n and m checks in the correctness section; B0 times are the T_serial for every speedup.

## 2026-11-28: first real graph, B0 on roadNet-CA (Raffay)
- **Who / machine:** Raffay, Ryzen 5 5625U, WSL2 Ubuntu 22.04, gcc 11.4
- **Command:** `KCORE_MACHINE=raffay bin/kcore -g data/roadNet-CA.txt -a bz -r 5`
- **What we saw:** n = 1,965,206 and m = 2,766,607, exactly SNAP's published counts (its header lists 5,533,214 directed entries = 2m), so `get_data.sh` and `load()` are right on real data. B0 median 0.216 s, `is_core` passes.
- **Side finding:** a run takes ~9.6 s wall, almost all graph loading from `/mnt/c`; from the WSL filesystem it is ~3.4 s. Kernel times are unaffected. Advice for T9 is in [[Machines]].
- **Goes in report?** The n, m check yes (correctness section); the time is just B0's baseline for roadNet-CA.

## 2026-11-28: B1 smoke test (Ibrahim)
- **What:** B1 vs B0 on a synthetic skewed graph (n = 1 M, 10 M edge pairs, skewed endpoints), `-O3`, on a 2-core cloud VM. Not a real benchmark; only a sanity check before T9.
- **Numbers:** B0 0.60 s. B1 0.73 s at 1 thread, 0.52 s at 2. 72 rounds, 9.26 M atomics. Output equal to B0 at 1, 2, 4 and 8 threads.
- **Meaning:** B1 at 1 thread is in B0's range (Correctness trap 5), and it speeds up on 2 cores. More threads than cores (4, 8) gives nothing, as expected. Real numbers come from T9 on our laptops.
