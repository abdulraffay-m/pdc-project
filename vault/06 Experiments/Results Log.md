# Results Log

Write a short entry every time you run something worth keeping. The raw numbers live in `results/*.csv`; this is for what they **mean**. The report gets written from here.

Template: `Templates/Result Entry.md`.

---

<!-- newest entries on top -->

## 2026-12-02: final T9 run, Ibrahim's laptop (Ibrahim)
- **Who / machine:** Ibrahim, Intel i5-8350U (4C/8T, 2017, 15 W), 16 GB physical RAM, WSL2 sees 11 GiB (default cap). On AC (checked afterwards: Windows reports AC, 98%), Windows power mode **Balanced** (Raffay used best performance). Code at `27328db`. `KCORE_MACHINE=ibrahim scripts/t9.sh`, `-r 5`, run 22:41–04:18. CSVs in `results/t9/ibrahim/`. Skipped as planned: com-Orkut (not downloaded, since WSL's 11 GiB is below t9.sh's limit for it), every 12-thread point (8 hardware threads). rmat-22 ran.
- **Correctness:** all 285 rows exact (valid = 1), 0 wrong answers.
- **⚠ 8 threads on this machine = every logical CPU, and it collapses.** B1 at 8 threads is slower than at 4 on every graph except rmat-21-flat: com-LiveJournal 3.31 s at 4 → 10.98 s at 8, com-Youtube 0.22 → 1.20 s, web-Google 0.34 → 1.33 s. All 31 rows with a repeat more than 2× another are at 8 threads. It reproduces on an idle machine (re-checked 2026-12-02 07:11: com-Youtube B1 0.42 / 0.23 / 0.84 s at 1 / 4 / 8 threads, one repeat 3.3 s). Same effect as Raffay's 12-thread note: with every logical CPU busy, any OS/WSL work stalls one thread and the whole round waits at the barrier. It hits the many-round graphs hardest (com-LiveJournal 3004 rounds); rmat-21-flat (60 rounds) keeps its 4-thread speed at 8 (2.61× vs 2.59×). **So the 8-thread rows from this machine are not a fair variant comparison.** t9.sh has no 4-thread point in E2–E5; the group should decide whether to add a 4-thread pass here (`-t 4`).
- **Overall speed:** about 3–4× slower than Raffay's laptop even at 1 thread (B0 on com-LiveJournal ≈ 6.0 s vs ≈ 1.8 s), and it slowed during the night (com-LiveJournal B1 at 1 thread 6.67 s at 22:45, 8.01 s at 02:00). Older CPU plus Balanced mode; possibly thermal. Compare ratios between machines, not seconds.
- **E2c control (counting off):** at 1 thread B2/B1 = 1.01–1.04×, C1/B1 = 1.07–1.13×. At 8 threads the ranges overlap widely (noise above).
- **E2 at 1 thread** (the reliable thread count here):
  - **star-1m:** C1/B1 = 0.99–1.15×, B2/B1 1.16–1.31×. B1 does speed up a little on 4 cores (B1 vtx 0.108 → 0.089 s, edge 0.143 → 0.097 s), and C1 is ~1.1× faster than B1 at 8 threads (0.90–0.92×), far from Raffay's 1.7–2.3×: with 4 cores there is less contention on the hub to remove.
  - **Skewed graphs:** C1 is 1.08–1.33× slower than B1 (rmat-22-skew 1.20–1.33×, rmat-21-skew 1.21–1.22×, com-Youtube 1.10–1.13×, web-Google 1.07–1.08×, rmat-20-skew 1.08–1.10×; disjoint ranges in several; com-LiveJournal level at 1.00–1.02×), while doing 42–69% fewer atomics on skewed R-MAT. Same pattern as Raffay: no contention to remove at 1 thread, so the private-counter work is pure extra.
  - **Flat graphs:** C1 and B2 = 0.89–1.07× B1, as expected (no hubs, same atomics).
  - **B2:** 1.26–1.75× slower than B1 on skewed graphs (disjoint in most), except com-LiveJournal (1.02–1.13×).
- **E1, B1 scaling (speedup over B0):** at 1 thread 0.42–0.99× B0. Best speedups at 4 threads: rmat-21-flat 2.61×, web-Google 1.82×, com-LiveJournal 1.81×, rmat-21-skew 1.52×, com-Youtube 1.43×, roadNet-CA 1.09×. 8 threads: see the warning above.
- **E3, threshold (8 threads, so noisy):** C1 is best at `th` 32–64 (com-LiveJournal 8.37 s, rmat-21-skew 4.29 s, web-Google 1.11 s) and slowest at `th = 4`. B2 is fastest with #36's own threshold on all three graphs (rmat-21-skew 3.86 s, web-Google 1.12 s, com-LiveJournal 8.29 s), as on Raffay's machine. One outlier: B2 com-LiveJournal `th = 8` 25.8 s (repeats 9.4–29.4 s).
- **E4, schedule × decomposition (8 threads, noisy):** roadNet-CA best is B1 `vtx guided` 0.49 s; `static` 0.54 s. com-LiveJournal best is B1 `edge guided` 7.40 s, then `vtx static` 7.85 s. `dynamic` with the default chunk is worst on com-LiveJournal (13.8–18.2 s); chunk 64 helps (10.6–11.6 s), 1024 does not (15.5–18.3 s). The edge split lowers imbalance (com-LiveJournal 2.49 → 1.01) as on Raffay's machine.
- **E5, bucket window (8 threads, noisy):** `nb` = 256 is best on both graphs (com-LiveJournal 8.19–8.35 s, rmat-21-skew 3.86–4.78 s); `nb` = 16 is slowest (10.1–10.6 s, 5.6–5.9 s). The default (128, 2048) is 10.25 s and 5.24 s. Agrees with Raffay that 128–256 is the right range.
- **Goes in report?** Yes, as the third machine for the 1-thread and 1→4-thread results and the star-1m comparison, and as evidence that using every logical CPU breaks the per-round barrier. Its 8-thread variant comparisons should carry the caveat above (or be replaced by a 4-thread pass).

## 2026-12-02: final T9 run, Hadeed's laptop (Hadeed)
- **Who / machine:** Hadeed, i5-13420H (4 P-cores + 4 E-cores, 12 threads), WSL2 12 GB, graphs in the WSL filesystem, **on mains the whole run** (Windows log: no power-source change), best performance, sleep Never, other apps closed. Code at `27328db`. `KCORE_MACHINE=hadeed scripts/t9.sh`, `-r 5`, run 00:06–03:43 (3 h 37 min). CSVs in `results/t9/hadeed/`. **Nothing skipped:** this run has every graph, including com-Orkut (needs ~6.9 GB by the 4× rule, limit 7.3 GB) and rmat-22.
- **Screen-off:** Windows entered Modern Standby at 00:16 (screen off), but timings did not drop. B1, com-LiveJournal, 8 threads, same settings: 1.24 s in E2c (before 00:16), 1.04 s in E2, 1.25 s in E4, 1.21 s in E5. That spread (up to ~20%) is ordinary run-to-run noise, not the 1.7× battery slowdown in Raffay's rejected run.
- **Correctness:** all 459 rows exact (valid = 1), 0 wrong answers.
- **E2c control (`th = 1e9`):** B2/B1 and C1/B1 = 0.91–1.04×, identical atomics, ranges overlap. One noisy row: B2, com-LiveJournal, 8 threads (1.87–8.79 s, median 2.05× B1); the same setting in E2 is 1.08×.
- **E2, B1 vs B2 vs C1:**
  - **star-1m:** C1 is **1.5–2.0× faster** than B1 at 8–12 threads (B1 0.022–0.029 s, C1 0.011–0.015 s; ranges disjoint at 8 vtx, 8 edge, 12 vtx). B2 is 1.5–1.8× faster (ranges overlap). B1 doesn't speed up at all: 0.022 s at 1 thread, 0.022 s at 8, 0.026 s at 12. At 1 thread C1 = 0.95× B1. Same picture as Raffay's machine.
  - **SNAP and R-MAT:** C1 is never clearly faster than B1. On this machine it is **slightly slower on the skewed graphs even at 8 threads**: C1/B1 = 1.02–1.21×, ranges disjoint in 4 cases (com-LiveJournal vtx 1.08×, web-Google vtx 1.08×, rmat-21-skew edge 1.21×, rmat-22-skew vtx 1.18×). Flat graphs and roadNet-CA: 0.99–1.07×. C1 still saves atomics: 38–50% on skewed R-MAT at 8–12 threads (57–69% at 1), 24–40% on com-Youtube, 16–21% on web-Google, 3–8% on com-LiveJournal, 2–4% on com-Orkut, none on flat graphs.
  - **B2:** 1.2–1.65× slower than B1 on the skewed graphs (R-MAT skew, com-Youtube, web-Google; disjoint in most), ~1.0× on flat graphs, com-LiveJournal and com-Orkut.
  - **com-Orkut:** B1 4.1–4.3 s at 8 threads; C1 1.07–1.12×, B2 1.00–1.05×, all overlapping. **5,666 rounds** (Julienne's table lists 5,667). Few atomics are hub atomics on Orkut, so neither variant has anything to remove.
- **E1, B1 scaling:** at 1 thread B1 is 0.50–0.82× B0. Best speedup over B0 is **2.05×** (web-Google, 12 threads), then rmat-21-flat 1.72×, rmat-21-skew 1.63×, com-Orkut 1.47× (8 threads), com-Youtube 1.42×, com-LiveJournal 1.33× (8 threads), roadNet-CA 1.09×. Over B1 at 1 thread: 1.9–2.9×. com-LiveJournal and com-Orkut are slower at 12 threads than at 8. These speedups are lower than Raffay's (best 3.22×). A likely reason, not measured: only 4 cores are P-cores, and each round waits at the barrier for the slowest thread, which is often on an E-core.
- **E3, threshold (8 threads):** C1 is best at `th` 32–64 on all three graphs (com-LiveJournal 1.23 s at 64, web-Google 0.111 s, rmat-21-skew 0.49 s) and slowest at `th = 4` (com-LiveJournal 1.56 s, rmat-21-skew 0.61 s). B2 is fastest with #36's own threshold on rmat-21-skew (0.37 s) and web-Google (0.109 s). On com-LiveJournal B2 samples nothing at that threshold (its atomics equal B1's) and matches `th = 16` (1.31 s). This agrees with Raffay's run.
- **E4, schedule × decomposition:** `vtx` with `static` or `guided` is best for B1 (com-Orkut 3.90 s, com-LiveJournal 1.21 s, roadNet-CA 0.095 s at 8 threads). `dynamic` with the default chunk is worst on roadNet-CA (0.173 s, 1.8× slower), and chunks of 64–1024 fix it (0.100–0.109 s). On com-LiveJournal and com-Orkut, `ch = 1024` is worst (1.24–1.44× slower, imbalance 7.7). The edge split brings imbalance to ~1.0 (com-Orkut 2.02 → 1.00) but isn't faster.
- **E5, bucket window (B1, 8 threads):** `nb` 64–256 are within ~5% of each other on com-LiveJournal (1.20–1.23 s; the default 128/2048 is 1.21 s). `nb = 16` is 1.2× slower there and 1.9× slower on rmat-21-skew, because `t_bkt` grows (com-LiveJournal 0.52 → 0.78 s). Best on rmat-21-skew is `nb = 256` (0.32 s). Buckets are ~45% of B1's time on com-LiveJournal.
- **Noise:** the same configuration can differ by up to ~30% between experiments (B1 web-Google 8 threads: 0.079 s in E2, 0.103 s in E1), so compare variants within one experiment, where they are interleaved. At 12 threads, 6 of 133 rows had a repeat over 2× slower than another (worst: C1, com-Orkut, dynamic edge, 4.1–12.0 s), against 0 of 151 at 8 threads. With everything closed, 12 threads is usable but noisier, as on Raffay's machine. Draw variant comparisons from 1 and 8 threads.
- **Goes in report?** Yes: the main results section, together with Raffay's and Ibrahim's runs. This run supplies the com-Orkut anchor (E6) and rmat-22.

## 2026-11-30: final T9 run, Raffay's laptop (Raffay)
- **Who / machine:** Raffay, Ryzen 5 5625U (6C/12T), WSL2 4.8 GB, **on mains the whole run** (Windows power log: AC from 08:10, no change; run 08:14–09:32), best performance, code at `65df58a` (#22, C1 fix). `KCORE_MACHINE=raffay scripts/t9.sh`, `-r 5`. CSVs in `results/t9/raffay/`. Skipped as planned: rmat-22 (memory), com-Orkut (not on this machine).
- **Correctness:** all 357 rows exact (valid = 1).
- **E2c control (counting off, `th = 1e9`):** B2/B1 and C1/B1 = 0.92–1.06×, ranges overlap everywhere. The three loop copies cost the same, now including C1.
- **E2, B1 vs B2 vs C1 (1 and 8 threads; see the 12-thread note):**
  - **star-1m:** C1 is **1.7–2.3× faster** than B1 at 8–12 threads (B1 0.019–0.021 s, C1 0.009–0.012 s, ranges disjoint in 3 of 4); B2 1.6–1.9× faster (overlapping). B1 doesn't speed up past 1 thread at all. At 1 thread both are ~1.1–1.2× slower (no contention to remove).
  - **SNAP and R-MAT:** C1 = 0.92–1.24× B1, mostly overlapping; never clearly faster. Clearly slower only at 1 thread on the skewed graphs (com-Youtube 1.19–1.24×, rmat-21-skew 1.12–1.18×, web-Google edge 1.14×), where there is no contention and the private-counter work is pure extra. C1 still does 40–60% fewer atomics on skewed R-MAT, 17–40% on com-Youtube and web-Google, ~3–8% on com-LiveJournal, none on flat graphs.
  - **B2:** 1.1–1.4× slower than B1 on skewed graphs (disjoint ranges in most), ~1.0× on flat graphs.
  - **Meaning:** removing hub atomics pays off only when one hub takes a large share of the edges; on real graphs at 6 cores the hub atomics aren't the bottleneck, so cutting them saves too little to show.
- **E1, B1 scaling (speedup over B0):** at 1 thread B1 is 0.50–0.76× B0 (the bucket structure costs more than BZ's array). Best speedup **3.22×** (rmat-21-flat, 60 rounds, 12 threads) and 2.96× (web-Google); the many-round graphs scale worst: com-LiveJournal (3004 rounds) 1.99×, com-Youtube 1.73×, roadNet-CA 1.74×. Matches Julienne: each round costs a barrier and a bucket step, so graphs with more rounds scale less.
- **E3, threshold:** C1 is best at `th` 16–64; `th = 4` (more hubs) is slowest (com-LiveJournal 1.17 s vs 0.97–1.0 s). B2 is fastest with **#36's own threshold** (degree ≥ 20,000) on all three graphs (com-LiveJournal 0.97 s, rmat-21-skew 0.36 s, web-Google 0.080 s), level with B1, because then it samples almost nothing (on com-LiveJournal, nothing: B2's atomics equal B1's).
- **E4, schedule × decomposition (8 and 12 threads):** best is `vtx` with `static` or `guided` everywhere (com-LiveJournal B1 0.91 s, roadNet-CA 0.084 s at 8). The edge split lowers imbalance (com-LiveJournal 2.49 → 1.01) but isn't faster (0.997 s): the uneven work isn't the bottleneck at 8 threads. `dynamic` with OpenMP's default chunk (1) is worst on roadNet-CA (0.140 s vs 0.084 s); chunks of 64–1024 fix it (0.089–0.091 s). On com-LiveJournal ch 64 is best (0.92 s) and ch 1024 worst (1.16 s).
- **E5, bucket window:** `nb` = 128–256 with `M` = 1024 is best (com-LiveJournal 0.92 s, rmat-21-skew 0.31–0.32 s); `nb` = 16 is 25–85% slower. The default (128, 2048) is within ~5%. The bucket structure is about half of B1's time on com-LiveJournal at 8 threads (`t_bkt` 0.46 of 0.92 s).
- **12 threads:** 9 of 96 rows at 12 threads had a repeat over 2× slower than another (worst: C1, rmat-21-flat, edge: 0.63 s to 12.6 s), against 4 of 108 at 8. On the small graphs the 12-thread median was 1.4–2.4× the 8-thread one. 12 threads uses every logical CPU, so any OS or WSL work takes a CPU from one thread, and the whole round waits at the barrier. Report 12-thread points with this caveat; draw variant comparisons from 1 and 8 threads.
- **Goes in report?** Yes: the main results section, from all three machines once Ibrahim's and Hadeed's runs are in.

## 2026-11-30: C1's per-edge `hid` read removed (Raffay, with Hadeed's OK)
- **Who / machine:** Raffay, Ryzen 5 5625U, WSL2, on AC, best performance, `run.sh` (interleaved, pinned), `-r 5`, every configuration twice.
- **Before** (control `-th 1e9`, no hubs, so C1 should count exactly like B1): com-LiveJournal C1/B1 = 1.14× and 1.10× at 1 thread, 1.19× and 1.21× at 8, ranges disjoint in 3 of 4; R-MAT 20 skewed 1.00–1.10×, overlapping. B2/B1 0.97–1.08× throughout.
- **Cause:** C1's edge loop read `hid[v]` for every edge. `hid` is 4 bytes × n: 16 MB on com-LiveJournal, so each read misses cache; 4 MB on R-MAT 20 mostly fits, hence the small effect there. B2 keeps its flags in one byte.
- **Fix:** one `state` byte (live / peeled / live hub) replaces `gone`; the edge loop reads it per edge and `hid[v]` only for hubs.
- **After:** com-LiveJournal C1/B1 = 1.05× and 0.96× at 1 thread, 1.02× and 1.04× at 8; R-MAT 20 0.96–1.02×; ranges overlap everywhere. With hubs (`th = 16`): 1.01–1.12×.
- **Meaning:** most of C1's measured slowdown on large graphs was this implementation cost, not the hub counting. **This corrects the 2026-11-29 control entry below**, whose "C1's slowdown comes from its hub counting, not its copy of the loop" was wrong: that run (R-MAT 20, laptop busy) was too small and too noisy to show it.
- **Goes in report?** Yes, as a lesson in the C1 section: the cost of a branch is the memory it reads.

## 2026-11-30: overnight T9 run on battery, rejected for timing (Raffay)
- **What happened:** mains power was lost at 22:52 (Windows log: `AcOnline=false`) and came back at 01:37 with the battery at 10%. `t9.sh` ran 00:02–01:53, so E2c–E4 ran on a draining battery. Identical configurations were up to 1.7× slower mid-run (B1, com-LiveJournal, 8 threads: 0.90 s in E2c, 1.49 s in E2/E4, 0.89 s in E5 on mains).
- **Kept:** all 357 rows were exact (valid = 1), which is a correctness result. E5 ran on mains: best `nb = 128`, `M = 1024` on both graphs (0.89 s and 0.32 s); `nb = 16` is 25–85% slower.
- **Rejected:** E1–E4 timings. Rerun on mains after the C1 fix above.
- **Rule for everyone:** run on mains for the whole sweep (battery power limits drop the CPU clock, more so as the charge falls); check for load-shedding.

## 2026-11-29: control run, the three loop copies cost the same (Raffay)
- **Who / machine:** Raffay, Ryzen 5 5625U, WSL2, `run.sh` (interleaved, pinned), `-r 5`.
- **Command:** `KCORE_MACHINE=raffay scripts/run.sh -g rmat20skew -a "jul smp hyb" -t "1 8" -th 1e9 -r 5`. With `th = 1e9` C1 has no hubs and B2 samples nothing, so both count exactly like B1.
- **What we saw:** all three did exactly 15,132,494 atomics. Medians (ranges): 1 thread B1 1.075 s (1.05–1.30), B2 1.071 s (1.02–1.08), C1 1.102 s (1.07–1.32); 8 threads B1 0.411 s (0.33–0.42), B2 0.347 s (0.33–0.44), C1 0.342 s (0.34–0.42). All ranges overlap.
- **Meaning:** with their special counting switched off, B2 and C1 run at B1's speed, so the three loop copies cost the same. This is the measured fairness evidence used in place of a shared loop ([[Shared Loop (deferred)]]). It also means C1's ~10% slowdown at 1 thread (2026-11-29 entry below) comes from its hub counting, not from its copy of the loop.
- **Goes in report?** Yes, one sentence in the methodology / E2: "with counting switched off all variants run at B1's speed".

## 2026-11-29: where hub contention matters, 12 threads, and #36's real threshold (Raffay)
- **Who / machine:** Raffay, Ryzen 5 5625U (6 cores / 12 threads), WSL2, graphs in the WSL filesystem, `-O3 -march=native`, default `th = 16`, static schedule. All runs `valid=1`.
- **Command:** `bin/kcore -g <graph> -a <jul|smp|hyb> -t <1|8|12> -d <vtx|edge> -r 3`, variants run twice in rotated order per configuration, best of the two medians; thread test: 8 single runs per setting.

**1. Thread counts (B1, R-MAT 20 skewed):**

| Threads | Median | Range |
|---|---|---|
| 8 | 0.49 s | 0.38–0.71 |
| 11 | 0.56 s | 0.47–0.65 |
| 12 | 0.73 s | 0.60–1.04 |
| 12 pinned (`OMP_PROC_BIND=close OMP_PLACES=threads`) | 0.61 s | 0.56–0.78 |

12 threads is slower and noisier than 8 even on this homogeneous chip; pinning helps. Also: identical 8-thread runs range from about −20% to +45% around the median, so only differences larger than the ranges count (now built into `run.sh` and the CSV).

Follow-up the same day (after the T9-readiness review):
- **`close` vs `spread` pinning** (B1, R-MAT 20, 5 runs each): 2 threads 0.78 vs 0.74 s, 4 threads 0.58 vs 0.51 s (spread also tighter); at 12 threads, alternated, 1.48 vs 1.55 s, i.e. the same. Logical CPUs 0 and 1 are hyperthreads of one core, so `close` doubles up low thread counts. `run.sh` now uses `spread`.
- **12-thread runs under background load** (load average ~2.2): ranges of 0.5–3.6 s with either pinning. 12 threads only gives usable numbers on an otherwise idle machine.
- **Oversubscription** (the reviewer's simulation of an 8-thread machine): 12 pinned threads on 8 hardware threads took 17.4 s against 0.17 s at 8 (R-MAT 19). `run.sh` now skips thread counts above the machine's.

**2. Where contention matters (B1 / B2 / C1, seconds):**

| Graph | 1 thread vtx | 8 threads vtx | 8 threads edge | 12 threads vtx | Atomics B1 / B2 / C1 (8 t) |
|---|---|---|---|---|---|
| star-1m (one hub, 10⁶ leaves) | 0.046 / 0.057 / 0.054 | **0.046** / 0.024 / 0.029 | 0.046 / 0.035 / 0.029 | 0.045 / 0.024 / 0.026 | 1,000,000 / 191 / 8 |
| R-MAT 20 skewed (a = 0.57) | 0.99 / 1.21 / 1.12 | 0.33 / 0.35 / 0.33 | 0.28 / 0.35 / 0.34 | 0.44 / 0.72 / 0.54 | 15.1 M / 10.2 M / 8.7 M |
| R-MAT 20 extreme (a = 0.75) | 0.32 / 0.44 / 0.36 | 0.12 / 0.14 / 0.13 | 0.12 / 0.14 / 0.12 | 0.25 / 0.27 / 0.26 | 7.0 M / 4.6 M / 3.4 M |

- On the star, **B1 does not scale at all** (0.046 s at 1, 8 and 12 threads): every thread queues on one counter. **C1 and B2 are 1.6–1.9× faster** at 8–12 threads with the vertex split (1.3–1.6× with the edge split). Hub contention is real, and both fixes remove it.
- On R-MAT, even with extreme skew, B1 is as fast or faster: the hubs carry too small a share of the total work for their contention to dominate at ≤ 12 laptop threads. C1 cuts atomics by about half; it roughly matches B1 at 8 threads but is 10–25% slower at 1 and 12 threads (single runs, no ranges). B2 is slower.

**3. B2's threshold (com-LiveJournal, 8 threads):** B1 1.34 s; B2 at `th = 16` (hubs > 278) 1.49 s; B2 at `th = 256` (hubs > 4,400) 1.45 s. Sampling fewer vertices shrinks B2's overhead; the rest is fixed cost (per-vertex samplers, per-level checks). C1: 1.77 s / 1.57 s (single runs, so within noise of earlier 1.59 s).

**4. #36's code defaults** (`ucrparlay/Parallel-KCore`, `KCore/kcore.h`, read 2026-11-29): a vertex is sampled only if `0.1 × degree ≥ 2000`, i.e. **degree ≥ 20,000**; samples before a recount `32 · ⌈log₂(d − k)⌉² / 2` (≈ 3,600 for a degree-20,000 hub); r = 0.1; VGC queue 128. Our B2 follows the paper's text (μ = 4c·ln n ≈ 183) and the shared τ = 16 × average degree, so it samples far more, and far smaller, hubs than #36's code; com-LiveJournal's largest degree (~14,800) is below #36's cut-off, which matches #36's Table 3 (sampling makes no difference on LJ).

- **Why we think it happened:** contention only dominates when one location receives a large share of all updates (the star). On SNAP / R-MAT at our scale the hub updates are spread over many hubs and many rounds, and an uncontended atomic costs about as much as a plain increment, so removing them saves little; B2's sampling adds recounts and bookkeeping that #36 only pays on extreme hubs.
- **Goes in report?** Yes: the star result as the "the problem exists" figure for E2; the thread table for E1 (12 threads); the threshold point and #36's defaults in the B2 discussion and E3. To be confirmed with the full T9 sweep on all machines.

## 2026-11-29: C1 first timing, merge vs flush (Hadeed)
- **Who / machine:** Hadeed, i5-13420H (WSL sees 6 cores / 12 threads), WSL2 Ubuntu 24.04, gcc 13.3, `-O3 -march=native`, graph in the WSL filesystem, laptop on charge.
- **Graph:** R-MAT scale 20 skewed (`gen_rmat -s 20`, a = 0.57): n = 645,857, m = 15,699,352, 639 rounds. At `th = 16`, τ ≈ 778 and there are 6,196 hubs.
- **Command:** `bin/kcore -g rmat-20-skew.txt -a <jul|smp|hyb> -t <1|4|8|12> -d <vtx|edge>`, static schedule, two passes with the variant order reversed in the second. All runs `valid=1`.
- **Run 1, first C1 (merge), r = 3:** C1 / B1 = 1.02, 1.22, 1.43 at 1, 4, 8 threads (vtx); 1.17, 1.15, 1.33 (edge). B2 / B1 = 1.19–2.10. Atomics 15.1 M → 4.7 M (−69%). Passes differed by 15–70%, so only the direction is trustworthy.
- **12 threads is unusable:** a random variant stalls 1–4 s in each pass (all 12 logical CPUs busy, competing with Windows). Use at most 8 threads on this machine, or close everything else for 12.
- **Profile (scratch build, not committed), 8 threads vtx:** C1's edge loop 0.079–0.088 s vs B1's 0.087–0.118 s, so no faster despite −69% atomics; the merge added 0.039 s (sequential dedupe 0.008 s, sum over threads 0.030 s). With `th = 1e9` (no hubs) C1 ≈ B1, so the extra `hid[v]` read alone is small. ~2,170 distinct hubs touched per round, 4.0 M touched entries in total.
- **Run 2, merge vs flush, r = 5 (passes within a few %):**

  | Threads | Split | B1 s | Merge / B1 | Flush / B1 | Atomics flush |
  |---|---|---|---|---|---|
  | 1 | vtx | 0.435 | 1.06 | 1.03 | 6.1 M |
  | 1 | edge | 0.415 | 1.11 | 1.15 | 6.1 M |
  | 4 | vtx | 0.217 | 1.16 | 1.01 | 7.7 M |
  | 4 | edge | 0.243 | 1.09 | 0.97 | 7.7 M |
  | 8 | vtx | 0.180 | 1.10 | 1.00 | 8.7 M |
  | 8 | edge | 0.186 | 1.19 | 1.35* | 8.7 M |

  \* passes 0.288 / 0.213 s, noise. B1 does 15.1 M atomics everywhere.
- **Why we think it happened:** removing hub atomics doesn't pay on 8 laptop threads, because B1's hub atomics aren't contended enough to be the bottleneck there (#36 measured on 96 cores). The merge moved the cross-core traffic instead of removing it (it read every thread's counters for every hub); the flush only reads a thread's own counters and costs one atomic per (thread, hub) per round. What is left is ~10–20% extra edge-loop time from the hub test per edge.
- **Decision:** keep the flush (Decision Log, 2026-11-29).
- **Goes in report?** Yes, after T9 confirms on real graphs: the atomics reduction (figure 3), C1 vs B1 time, and merge vs flush as a short ablation. Open for T9: real power-law graphs, the τ sweep (E3), and whether the result changes on Raffay's and Ibrahim's machines.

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
