# T9 readiness: trustworthy measurements and honest docs (short design)

Approved by Raffay, 2026-11-29. A small change; the shared round loop for B1/B2/C1 is a separate piece of work that follows.

**Corrected after the final review (2026-11-29):** "12 threads on every machine" was wrong: Ibrahim's laptop has 8 hardware threads, and 12 threads there was measured ~100x slower. Thread counts now go up to each machine's hardware threads, and `run.sh` skips higher counts. Pinning is `spread`, not `close` (logical CPUs 0 and 1 share a core). The E3 setting is "#36's degree threshold", not "as #36's code does it" (our mu still differs). The lines below are updated accordingly.

## Intent
Before anyone collects final T9 numbers, make comparisons between variants trustworthy and make every project document match the evidence gathered on 2026-11-29.

Evidence behind it (Raffay's Ryzen, all runs exact):
- Single runs vary a lot (B1, R-MAT 20, 8 threads: 0.38 to 0.71 s over 8 identical runs); `run.sh` runs all configurations of one variant before the next, so heat and order can favour a variant (an earlier B2 vs B1 comparison was inflated from ~1.2 to 1.43 this way).
- 12 threads on a 6-core / 12-thread chip is slower and noisier than 8; pinning (`OMP_PROC_BIND=close OMP_PLACES=threads`) reduced the median from 0.73 to 0.61 s.
- Hub contention is real: on a star with 10^6 leaves B1 does not scale at all (0.046 s at 1 and 8 threads), C1 and B2 are 1.6 to 1.9x faster at 8 to 12 threads. On SNAP / R-MAT graphs at laptop thread counts C1 matches B1 and B2 is slower.
- Paper #36's code samples only vertices with degree >= 20000 and uses ~32 * ceil(log2(d - k))^2 / 2 samples before a recount; our B2 samples above 16x the average degree with mu = 12 ln n.
- C1 now flushes per-thread hub counts with at most one atomic per (thread, hub, round); some notes still say it removes hub atomics entirely.

## Goals
1. Driver prints the spread of its repeats; `run.sh` interleaves variants and pins threads.
2. Documents state the current, evidence-based claims; the headline claim is marked "to confirm in T9".
3. T9 includes the star graph, B2 with #36's degree threshold, and thread counts up to each machine's hardware threads (12 where available), pinned.
4. A group message the lead can send.

## Non-goals
The shared round loop; new experiments; any change to the variants; error bars in plots.

## Anti-goals
Breaking old CSVs or `plot.py`; changing an interface without updating Interfaces.md and the Decision Log; documents that claim more than the evidence shows.

## Approaches (decided by Raffay)
- **A, chosen:** small harness change before final T9: `min_s,max_s` appended to the CSV, variant as `run.sh`'s innermost loop with the order reversed on every other configuration, pinning exported by `run.sh`.
- B, not chosen: no code change; run each sweep twice with the variant order reversed and compare by hand. Manual and fragile.
- C, not chosen: medians only, with a stated noise threshold. The report could not show spread.
- Headline claim: rewrite now and mark "to confirm in T9" (chosen) rather than wait for T9 (everyone would work towards a claim already contradicted).

## Design
**Harness (Raffay edits Hadeed's files with his permission):**
- `src/main.cpp`: append `min_s,max_s` (min and max of the repeat times, `%.6f`) after `valid`. Usage text updated.
- `scripts/run.sh`: header gets `,min_s,max_s`; the variant loop becomes the innermost loop; on every other configuration the variant list is reversed; `OMP_PROC_BIND=spread` and `OMP_PLACES=threads` are exported unless already set, and printed; thread counts above `nproc` are skipped with a message.
- `scripts/plot.py`: `min_s` and `max_s` are parsed as numbers; nothing else changes.
- `vault/03 Design/Interfaces.md`: CSV line updated; note on spread. `Decision Log`: one row.

**Vault:**
- `Overview.md`: new claim (text approved in conversation), marked "to confirm in T9".
- `Paper 36 - Liu et al 2025.md`, `Variants.md`: C1 = per-thread private counts flushed with at most one atomic per (thread, hub, round).
- `Experiment Plan.md`: E2 adds the star; E3 adds B2 with #36's degree threshold (`th = 20000 / (2m/n)` from each graph's n, m; mu still ours); method: threads 1, 2, 4, 8, 12 up to each machine's hardware threads, pinned, variants interleaved, report median with min-max, only claim differences that exceed the ranges.
- `Datasets.md`: star with 10^6 leaves and its generation command, file `data/star-1m.txt`.
- `Machines.md`: try 12 threads pinned and with other apps closed before dropping it.
- `Results Log.md`: the 2026-11-29 experiments (thread stability, contention regimes, B2 threshold) and #36's code defaults.

**Group message:** drafted in the conversation, replacing earlier drafts.

## Left to the builder
Exact wording of notes; how `run.sh` reverses the list; where the star command lives (a line in Datasets.md is enough).
