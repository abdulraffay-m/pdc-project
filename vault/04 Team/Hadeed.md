# Hadeed: C1, Driver and Experiments

Muhammad Hadeed, 23i-0764.

## Your tasks (see [[Task Board]])
- ✅ **T7a** Driver skeleton (`main.cpp`): CLI, B0 comparison, CSV output. [#5]
- ✅ **T7** `scripts/run.sh` (benchmark sweep) and `scripts/plot.py`. [#6]
- ✅ **T7b** Driver hookup: `Opts`/`Stats`, `jul`/`smp`/`hyb` dispatch, `-ch`, `ch`/`M` columns. [#17]
- ✅ **T5** C1 hybrid hub update. [#18]; Raffay's follow-up #22 (state byte, see below).
- 🟡 **T9** Your machine's run of `scripts/t9.sh`: done 2026-12-02, all graphs, 0 wrong answers (checklist below). Next: collect everyone's CSVs and make the figures.
- ⬜ **T10** (optional, with Ibrahim) GBBS reference run on com-Orkut.
- ⬜ **T12c** Demo instructions or link. **T12d** comment pass on your own code (`main.cpp`, `hybrid.cpp`, `run.sh`, `plot.py`). **T12e** your report sections (C1, driver, experiments).

## T9 checklist (status 2026-12-02)
Raffay's instructions, 2026-12-01: one script, `scripts/t9.sh`, run the same way on every machine. **Setup is light; the run itself is heavy (hours, most of the RAM), so start it before sleeping.**

**Status 2026-12-02:** A–C done. WSL clone at `~/pdc-project`, every T9 graph in its `data/`; com-Orkut fits without changing `.wslconfig` (needs ~6.9 GB, limit 7.3 GB). The run took 00:06–03:43 with nothing skipped and 0 wrong answers (Results Log, 2026-12-02). D: branch `hadeed/T9-results`. E is next.

Lessons from setup: SNAP is slow (often 10–150 KB/s even with `aria2`), so download com-Orkut alongside the other graphs, not after them. Quit Docker Desktop before a run: it shares WSL's memory.

**A. Setup (light, any time, ~30 min mostly downloading).** In an Ubuntu terminal:
1. `sudo apt install -y aria2`
2. Clone inside WSL, not `/mnt/c` or `/mnt/d` (graphs load ~3× faster):
   `cd ~ && git clone https://github.com/abdulraffay-m/pdc-project.git && cd pdc-project && make`
3. SNAP graphs: `scripts/get_data.sh`, then `scripts/get_data.sh com-Orkut` (~1.8 GB unpacked).
4. Star: `awk 'BEGIN{for(i=1;i<=1000000;i++) print 0, i}' > data/star-1m.txt`
5. R-MAT, exact names from [[Datasets]] (a few minutes, ~3 GB of disk). `~/kdata/rmat-20-skew.txt` from the T5 timing is the same file as `rmat-20-skew` (same command, seed 1), so `mv ~/kdata/rmat-20-skew.txt data/` saves one.
   ```
   for s in 20 21 22; do
     bin/gen_rmat -s $s -o data/rmat-$s-skew.txt
     bin/gen_rmat -s $s -a 0.25 -b 0.25 -c 0.25 -o data/rmat-$s-flat.txt
   done
   ```
6. **Check com-Orkut fits.** `t9.sh` skips a graph when 4× its file size is over 60% of WSL's memory, and Orkut is right at the edge for 12 GB:
   `echo need $((4 * $(stat -c %s data/com-Orkut.txt) / 1024)) kB, limit $(( $(awk '/MemTotal/{print $2}' /proc/meminfo) * 6 / 10 )) kB`
   If need > limit: set `memory=13GB` in `C:\Users\Victus\.wslconfig`, run `wsl --shutdown` in PowerShell, reopen Ubuntu, and check again.
7. Optional sanity check (light, a minute): `make test`.

**B. Before the overnight run.** Laptop plugged in; power mode Best performance; sleep Never when plugged in (if Windows sleeps, WSL stops and the run dies); close every other app, Obsidian and browsers included. Leave the Ubuntu terminal open.

**C. The run (heavy).**
```
cd ~/pdc-project && git pull && KCORE_MACHINE=hadeed scripts/t9.sh
```
- Runs E2c, E2, E1, E3, E4, E5 into `results/t9/hadeed/`; longer than Raffay's 3.5 h because we also run R-MAT 22 and Orkut. To split over two nights: `scripts/t9.sh E2c E2` first, the rest the next night.
- If it's interrupted, run the same command again: finished experiments are skipped.
- Next morning: `tail results/t9/hadeed/t9.log`. It should end with `all done. Wrong answers: 0`, and say which graphs were skipped.
- If there's time later, a second pass of the headline experiments (heavy): `T9_PASS=2 KCORE_MACHINE=hadeed scripts/t9.sh E2 E1`.

**D. Hand in.** Branch `hadeed/T9-results` with `results/t9/hadeed/` (CSVs + `t9.log`), PR titled like `T9: Hadeed's run (results/t9/hadeed)`. Results Log entry with what stood out.

**E. Then (your T9 part).** Collect all three machines' CSVs and make the figures with `plot.py`.

## Read first
[[C1 Hybrid Update]], [[Interfaces]], [[Experiment Plan]], [[Paper 36 - Liu et al 2025]] (to confirm C1 isn't already in it).

## Machine notes
i5-13420H (4 P-cores + 4 E-cores = 12 threads; WSL reports 6 cores × 2), 16 GB, WSL capped at 12 GB in `.wslconfig`: the best machine for scaling and com-Orkut. In the T5 timing, 12-thread runs stalled 1–4 s at random while other apps were open; with everything closed (T9 setup) 12 threads should be usable, but check the min–max ranges.

## Viva: be ready to explain
- The hub contention problem and why atomics serialise on a hub.
- How C1 works, why it's exact, and why only hubs get private counters.
- How C1 differs from #36's sampling.
- The results: what improved, where, and why, using the atomic and imbalance counters.
- Why the per-hub merge became a per-thread flush (Decision Log, 2026-11-29): the merge read every thread's counters for every hub.
- The `state` byte (#22, Raffay, 2026-11-30): one byte per vertex (live / peeled / live hub) replaces `gone`, so the edge loop reads the 16 MB `hid` array only for hubs. Reading `hid[v]` on every edge made C1 1.10–1.21× slower than B1 even with no hubs.
- The honest claim (Raffay, 2026-12-01): contention on a hub is **at most one atomic per thread per round, whatever its degree**. Not "no atomics", since the flush uses atomics. On the star graph (one hub, 10⁶ leaves) B1 doesn't scale and C1 is 1.3–1.9× faster; on SNAP and R-MAT the hubs carry too little of the work, so C1 roughly matches B1 at 8 threads.
- Noise: identical runs range −20% to +45% around the median, so only claim a difference bigger than the min–max range.
