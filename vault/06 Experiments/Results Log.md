# Results Log

Write a short entry every time you run something worth keeping. The raw numbers live in `results/*.csv`; this is for what they **mean**. The report gets written from here.

Template: `Templates/Result Entry.md`.

---

<!-- newest entries on top -->

## 2026-11-28: B1 smoke test (Ibrahim)
- **What:** B1 vs B0 on a synthetic skewed graph (n = 1 M, 10 M edge pairs, skewed endpoints), `-O3`, on a 2-core cloud VM. Not a real benchmark; only a sanity check before T9.
- **Numbers:** B0 0.60 s. B1 0.73 s at 1 thread, 0.52 s at 2. 72 rounds, 9.26 M atomics. Output equal to B0 at 1, 2, 4 and 8 threads.
- **Meaning:** B1 at 1 thread is in B0's range (Correctness trap 5), and it speeds up on 2 cores. More threads than cores (4, 8) gives nothing, as expected. Real numbers come from T9 on our laptops.
