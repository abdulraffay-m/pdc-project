# plot.py fixes for the T9 figures (short design)

**Why:** the first figures from Raffay's final run would mislead. The variant bar chart and the schedule heatmap used "the most threads run" (12), where the laptop stalls (rmat-20-skew showed C1 2x faster than B1 only because B1 hit a stall); no figure showed the min-max range the Method requires; and passing several experiments' CSVs to one call lets "last row wins" mix rows that were not measured back to back.

**Goals:** variant comparisons at chosen thread counts (default 1 and 8); min-max range bars on the time, speedup and threshold figures; the one-experiment-per-call rule documented. **Non-goals:** new figures, new dependencies, changing the CSV. **Anti-goal:** a figure that shows a difference smaller than the noise as if it were real.

**Approaches:** (A, chosen by Claude when Raffay deferred) the time chart gets one panel per thread count in `-t`, default "1 8", so both the 8-thread "level" result and the 1-thread "C1 slower on skewed graphs" result have a picture; (B) one 8-thread panel, the 1-thread result only in prose. A chosen: B leaves half of the C1 finding without a figure.

**Design:**
- `-t` option: list of thread counts, default "1 8". For each machine, use the listed counts that were run; if none were, fall back to the most threads run (and say so).
- Time chart: one panel per selected count; whiskers from `min_s` to `max_s`.
- Atomics chart, schedule heatmap, threshold sweep: the largest selected count present.
- Speedup: whiskers T(B0)/max_s .. T(B0)/min_s (B0's own spread ignored, stated in the docstring).
- Threshold sweep: whiskers on each point.
- Docstring and Experiment Plan: run plot.py once per experiment, e.g. `plot.py -o results/plots/E2 results/t9/*/E2.csv`.

**Verification:** regenerate E1-E4 figures from `results/t9/raffay`; rmat-20-skew bars at 8 threads level and overlapping; a 1-thread panel present; whiskers visible; `-t 12` on E3 (only 8 run) falls back to 8 with a message.
