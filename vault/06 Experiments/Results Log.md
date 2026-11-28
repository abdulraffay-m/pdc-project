# Results Log

Write a short entry every time you run something worth keeping. The raw numbers live in `results/*.csv`; this is for what they **mean**. The report gets written from here.

Template: `Templates/Result Entry.md`.

---

<!-- newest entries on top -->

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
