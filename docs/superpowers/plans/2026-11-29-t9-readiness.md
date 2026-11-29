# T9 Readiness Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Trustworthy T9 comparisons (spread in the CSV, interleaved variants, pinned threads) and project documents that match the 2026-11-29 evidence, plus a group message.

**Architecture:** The driver reports min and max of its repeats as two new trailing CSV columns; `run.sh` makes the variant its innermost loop, reverses the variant order on every other configuration, and exports thread pinning; `plot.py` only parses the new columns. Vault notes are corrected and extended. No variant code changes.

**Tech Stack:** C++17 driver (`src/main.cpp`), bash (`scripts/run.sh`), Python 3 + matplotlib (`scripts/plot.py`), Obsidian markdown vault.

**Spec:** `docs/superpowers/specs/2026-11-29-t9-readiness-design.md`

> **Superseded in three places by the final review fixes** (see the spec's correction note): pinning is `spread`, not `close`; thread counts go up to each machine's hardware threads (not "12 on every machine"), and `run.sh` skips higher counts; E3 uses "#36's degree threshold". This plan is kept as executed.

## Global Constraints

- New CSV row: `graph,n,m,machine,variant,threads,sched,ch,dec,nb,M,th,rounds,atomics,imb,t_edge,t_bkt,median_s,valid,min_s,max_s` (two columns appended after `valid`; nothing before them changes).
- `min_s`, `max_s` printed with `%.6f`, like `median_s`.
- Pinning in `run.sh`: `OMP_PROC_BIND=close`, `OMP_PLACES=threads`, only when the user has not set them.
- Interface changes need `vault/03 Design/Interfaces.md` updated and a Decision Log row (CLAUDE.md).
- Raffay edits Hadeed's files with his permission; commits `T9:` / `vault:` with trailer `Co-Authored-By: Claude <noreply@anthropic.com>`.
- `make test` must stay green (3388 checks); no variant files change.

## Review Focus

1. **An existing results CSV with the old 19-column header** gets new 21-column rows appended by `run.sh`, which silently misaligns every column: `run.sh` must refuse with a clear message and exit 2. Test in Task 1.
2. **`plot.py` reading an old CSV** (no `min_s`/`max_s`): must still produce its figures. Test in Task 1.
3. **The user already set `OMP_PROC_BIND`** (e.g. `false` for an experiment): `run.sh` must keep the user's value. Test in Task 1.
4. **A single variant** (`-a jul`) or a variant that is skipped (driver exit 2): interleaving must not break or duplicate rows. Test in Task 1.
5. **`-nocheck` runs** (`valid=skip`): `min_s`/`max_s` still printed. Test in Task 1.

---

### Task 1: Harness: spread columns, interleaved variants, pinning

**Files:**
- Modify: `src/main.cpp` (CSV printf and usage text), `scripts/run.sh` (header, loop order, pinning, header check), `scripts/plot.py` (`NUM`)
- Modify: `vault/03 Design/Interfaces.md` (CSV line + one sentence on spread), `vault/01 Project/Decision Log.md` (one row, newest first)
- Test: a scratch script outside the repo (bash checks below); `make test`

**Interfaces:**
- Produces: the 21-column CSV row above; `run.sh` options unchanged.

- [ ] **Step 1: Write the failing checks** (scratch `check_harness.sh`, run in WSL from the repo root, with `KCORE_MACHINE=test`):
  - `bin/kcore -g tests/graphs/tiny.txt -a bz -r 3` prints 21 comma-separated fields, and fields 20 and 21 satisfy `min_s <= median_s <= max_s`.
  - Same with `-nocheck`: 21 fields.
  - `run.sh -o $T/new.csv -g tests/graphs/tiny.txt -a "bz jul smp hyb" -t "1 2" -r 3`: the header equals the 21-column line; rows go config by config, each config holding all 4 variants; the variant order of config 2 is the reverse of config 1.
  - Pinning: `run.sh` with a stub `bin/kcore`-like check is not possible, so instead `grep` that `run.sh` exports `OMP_PROC_BIND` only via `${OMP_PROC_BIND:-close}` (and same for `OMP_PLACES`), and run `OMP_PROC_BIND=false run.sh ...` once to see it still works.
  - Old header: a file whose first line is the old 19-column header → `run.sh -o thatfile ...` exits 2 and prints a message naming the header mismatch; the file is unchanged.
  - `python3 scripts/plot.py -o $T/p $T/new.csv` and the same on an old-format 19-column CSV both exit 0.
- [ ] **Step 2: Run and verify they fail.** Expected: field count 19 (not 21); variants not interleaved; old header accepted (exit 0).
- [ ] **Step 3: Implement.**
  - `main.cpp`: compute min and max of `times`; append `,%.6f,%.6f` after `valid`; usage line gets `,min_s,max_s`.
  - `run.sh`: header string gets `,min_s,max_s`; if the output file exists and is non-empty and its first line differs from the header, print `run.sh: <file> has a different header (older run.sh?); use a new -o file` to stderr and exit 2; `export OMP_PROC_BIND=${OMP_PROC_BIND:-close} OMP_PLACES=${OMP_PLACES:-threads}`; move the variant loop innermost and reverse the variant list on every other configuration (keep the per-run status handling and messages as they are).
  - `plot.py`: add `"min_s", "max_s"` to `NUM`, read with a default when the column is missing (old CSVs).
  - `Interfaces.md`: update the CSV line; add that `min_s`/`max_s` are the fastest and slowest of the `-r` repeats and that comparisons should only claim differences larger than these ranges. Decision Log row: date 2026-11-29, decision, why (noise up to ±30% in single runs; order bias), decided by Raffay (with Hadeed's OK for his files).
- [ ] **Step 4: Run and verify they pass**, then `make && make test` → no warnings, `tests: 3388 run, 0 failed`.
- [ ] **Step 5: Commit** `T9: report run spread, interleave variants and pin threads in run.sh`.

### Task 2: Vault: claim, C1 wording, experiment plan, data, machines, results

**Files:**
- Modify: `vault/01 Project/Overview.md` ("Our claim" section), `vault/02 Background/Paper 36 - Liu et al 2025.md` (C1 table row and the "How to word it" sentence), `vault/03 Design/Variants.md` (C1 row), `vault/06 Experiments/Experiment Plan.md` (Method + E2 + E3), `vault/06 Experiments/Datasets.md` (star row + command), `vault/06 Experiments/Machines.md` (12-thread note), `vault/06 Experiments/Results Log.md` (new entry on top)

**Interfaces:**
- Consumes: Task 1's column names `min_s`, `max_s`.

- [ ] **Step 1: Find every stale statement.** `grep -rn "entirely\|merged by reduction\|summed once per round\|runs faster than B1\|up to each machine's limit" vault` → lists the lines to change (expected: Overview claim, Paper 36 table + wording, Variants C1 row, Experiment Plan threads line).
- [ ] **Step 2: Edit.**
  - Overview: the claim approved in conversation (C1 bounds hub contention to one atomic per thread per round; contention is real on the star; on SNAP / R-MAT at laptop thread counts it is not the bottleneck, so C1 matches B1 with 40-60% fewer atomics; #36's sampling costs extra unless restricted to extreme hubs as in #36's code), followed by "**To confirm in T9.**".
  - Paper 36 note and Variants: C1 = per-thread private hub counts, flushed with at most one atomic per (thread, hub, round); contention per hub bounded by the thread count, not the degree.
  - Experiment Plan method: threads 1, 2, 4, 8, 12 on every machine with pinning (set by `run.sh`); variants interleaved (`run.sh`); report median with min-max; only claim differences larger than the ranges; `-r 5` minimum. E2 graphs: add `star-1m`. E3: add B2 "as #36's code does it": `th = 20000 / (2m/n)` from the graph's n and m columns (com-LiveJournal: no vertex qualifies, so B2 = B1 there, as in #36's Table 3).
  - Datasets: star with 10^6 leaves, `data/star-1m.txt`, command `awk 'BEGIN{for(i=1;i<=1000000;i++) print 0, i}' > data/star-1m.txt`, why: one hub of degree 10^6, the maximum-contention case.
  - Machines: 12 threads: slower and noisier than 8 on a 6-core / 12-thread chip, pinning helps (0.73 → 0.61 s median); Hadeed tries pinned with other apps closed before dropping 12, and if stalls remain, report 12 with that caveat.
  - Results Log entry (newest on top): the three experiments with their numbers (thread stability table; star / R-MAT skew / R-MAT extreme results; LJ threshold), #36's code defaults (degree >= 20000 via `0.1 * degree >= 2000`, samples `32 * ceil(log2(d-k))^2 / 2`, r = 0.1, queue 128), meaning, and "goes in report".
- [ ] **Step 3: Verify.** Re-run the Step 1 grep → no stale hits. `make` still builds.
- [ ] **Step 4: Commit** `vault: update claims, T9 method and results from 29 Nov experiments`.

### Task 3: Group message and PR

- [ ] **Step 1:** Write the group message (replaces earlier drafts): merged since last time (#14-#18), the findings in plain words, what changed in `run.sh` / CSV (and "start a new results file"), T9 instructions (data, star, R-MAT convention, 12 threads pinned, `-r 5`, ranges), the shared loop next and its Tuesday-evening cut-off, Ibrahim's own PRs.
- [ ] **Step 2:** Task Board: nothing to mark (T9 stays open); Acknowledgements: one AI-use row for this work. Commit `vault: record AI use for T9 readiness`.
- [ ] **Step 3:** `make && make test` green; push `raffay/T9-readiness`; give Raffay the PR text (template filled in).
