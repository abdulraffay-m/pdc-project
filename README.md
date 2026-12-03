# Parallel k-Core Decomposition with Work-Efficient Bucketing

CS-3006 Parallel and Distributed Computing, Fall 2026, FAST-NUCES Islamabad.
Group **Race Condition** (BCS-7D): Abdul Raffay Moazzam (23i-0587), Muhammad Ibrahim Azad (23i-3049), Muhammed Hadeed (23i-0764).

The **k-core** of a graph is its largest subgraph in which every vertex has at least k neighbours; a vertex's **core number** is the largest such k. This project computes core numbers in parallel with C++17 and OpenMP. It reimplements the method of *Julienne* (Dhulipala, Blelloch, Shun, SPAA 2017), adapts the hub-sampling idea of *Parallel k-Core Decomposition: Theory and Practice* (Liu, Dong, Gu, Sun, SIGMOD 2025) as a second baseline, and adds our own degree-aware hub update (C1) and a scheduling study (S). Every variant gives exactly the same answer as the sequential algorithm, and that is checked on every run.

## Variants

| Id | What | File | `-a` |
|---|---|---|---|
| B0 | Sequential Batagelj–Zaversnik, O(n + m). The correctness reference | `src/bz.cpp` | `bz` |
| B1 | Julienne-style parallel peeling: lazy buckets, a window of `nb` buckets plus overflow, block histograms of size `M`; one atomic per removed edge | `src/julienne.cpp`, `src/bkt.cpp` | `jul` |
| B2 | B1 plus the hub sampling of Liu et al. (simplified, always exact) | `src/sample.cpp` | `smp` |
| **C1** | **Ours.** B1, but hubs (degree > `th` × average) count in per-thread private counters, flushed with at most one atomic per thread per round | `src/hybrid.cpp` | `hyb` |
| **S** | **Ours.** Work split by vertex or by edge, OpenMP schedule and chunk size, for every parallel variant | `src/split.h` | `-d`, `-s`, `-ch` |

## Requirements

- Linux, or Windows with WSL2 (we used Ubuntu 22.04 and 24.04).
- `g++` with C++17 and OpenMP. Tested with **g++ 11.4.0** and **g++ 13.3.0**.
- GNU `make`.
- Python 3 with `matplotlib`, for the figures only.
- `wget` (or `aria2c`, faster if installed) and `gunzip`, to download the SNAP graphs.

On Ubuntu: `sudo apt install build-essential python3-matplotlib wget` (optionally `aria2`).

On WSL2, clone the repository inside the Linux file system (e.g. `~/pdc-project`), not under `/mnt/c`: graphs load about 3× faster.

## Build and test

```bash
make          # builds bin/kcore (g++ -std=c++17 -O3 -march=native -fopenmp) and bin/gen_rmat
make test     # builds bin/tests with AddressSanitizer + UBSan and runs them
make clean    # removes bin/
```

`make test` should end with `tests: 3388 run, 0 failed`. The tests cover hand-computed graphs, the bucket structure, a full grid of settings for each variant, and a fuzz harness of 200 random graphs per variant at 1, 2, 4 and 8 threads.

## Input format

A plain-text edge list, as distributed by SNAP: one edge per line, two integer vertex ids separated by spaces or tabs. Lines starting with `#` and blank lines are skipped.

```
# FromNodeId	ToNodeId
10	20
20	30
```

Ids can be any non-negative integers (they are relabelled to 0..n−1). The graph is treated as undirected: both directions are added, and self-loops and duplicate edges are removed. The file name without its extension becomes the `graph` column of the output.

## Running

```bash
bin/kcore -g <graph> [-a bz|jul|smp|hyb] [-t threads] [-s static|dynamic|guided] [-ch chunk]
          [-d vtx|edge] [-nb N] [-M N] [-th X] [-r repeats] [-nocheck]
```

| Flag | Meaning | Default |
|---|---|---|
| `-g` | graph file (required) | |
| `-a` | variant | `bz` |
| `-t` | OpenMP threads | 1 |
| `-s` | OpenMP schedule of the edge loops | `static` |
| `-ch` | chunk size, 0 = OpenMP's default | 0 |
| `-d` | work split: `vtx` (per peeled vertex) or `edge` (equal edges per thread) | `vtx` |
| `-nb` | live bucket window (Julienne's n_B) | 128 |
| `-M` | histogram block size (Julienne's M) | 2048 |
| `-th` | hub threshold for B2 and C1, as a multiple of the average degree 2m/n | 16 |
| `-r` | repeats; the median, fastest and slowest are reported | 5 |
| `-nocheck` | skip the check against B0 | off |

Examples:

```bash
bin/kcore -g data/web-Google.txt -a bz                        # sequential reference
bin/kcore -g data/web-Google.txt -a jul -t 8 -r 5             # B1, 8 threads, 5 repeats
bin/kcore -g data/web-Google.txt -a smp -t 8 -r 5             # B2
bin/kcore -g data/web-Google.txt -a hyb -t 8 -r 5             # C1
bin/kcore -g data/web-Google.txt -a hyb -t 8 -d edge -s guided -th 32
```

## Output

One CSV row on stdout (messages go to stderr):

```
graph,n,m,machine,variant,threads,sched,ch,dec,nb,M,th,rounds,atomics,imb,t_edge,t_bkt,median_s,valid,min_s,max_s
```

| Column | Meaning |
|---|---|
| `graph`, `n`, `m` | graph name, vertices, undirected edges |
| `machine` | `$KCORE_MACHINE` if set, otherwise the host name |
| `variant` … `th` | the settings used |
| `rounds` | peeling rounds (ρ) |
| `atomics` | atomic updates on degree counters |
| `imb` | load imbalance, mean over rounds of (max / mean edges per thread) |
| `t_edge`, `t_bkt` | seconds in the edge loops and in the bucket structure (one run) |
| `median_s`, `min_s`, `max_s` | kernel time over the repeats (loading is never timed) |
| `valid` | 1 if the core numbers equal B0's and pass an independent check, 0 if not |

Exit status: 0 = valid, 1 = wrong answer, 2 = bad flags or unreadable graph.

Example (C1 on the star graph below, 8 threads, on a Ryzen 5 5625U):

```
star-1m,1000001,1000000,demo,hyb,8,static,0,vtx,128,2048,16,2,8,...,0.022216,1,0.017561,0.043262
```

## Datasets

```bash
scripts/get_data.sh               # SNAP: roadNet-CA, com-Youtube, web-Google, com-LiveJournal -> data/
scripts/get_data.sh com-Orkut     # optional, ~1.8 GB unpacked; needs ~7 GB of memory to run
awk 'BEGIN{for(i=1;i<=1000000;i++) print 0, i}' > data/star-1m.txt   # one hub, 10^6 leaves
bin/gen_rmat -s 21 -o data/rmat-21-skew.txt                          # R-MAT, skewed (a=0.57, b=c=0.19)
bin/gen_rmat -s 21 -a 0.25 -b 0.25 -c 0.25 -o data/rmat-21-flat.txt  # R-MAT, flat
```

`gen_rmat` is deterministic (fixed seed), so the same command gives the same graph on every machine. `data/` is not committed.

## Experiments and figures

```bash
KCORE_MACHINE=<name> scripts/run.sh -o out.csv -g "data/web-Google.txt" -a "jul smp hyb" -t "1 8" -r 5
KCORE_MACHINE=<name> scripts/t9.sh            # the full experiment set (E1–E5), ~2–4 h
python3 scripts/plot.py -o results/plots/E2 results/t9/*/E2.csv
```

`run.sh` runs the cross product of its lists, puts the variants of one setting back to back in alternating order, pins threads (`OMP_PROC_BIND=spread`) and never uses more threads than the machine has. `t9.sh` defines the final experiments so every machine runs the same grid, writing `results/t9/<machine>/E*.csv`. `plot.py` compares variants at 1 and 8 threads by default (`-t`) and draws the fastest–slowest range. Run it once per experiment.

Our final results from three laptops are in `results/t9/`, the figures in `results/plots/`, and what they mean in `vault/06 Experiments/Results Log.md`. Run benchmarks on mains power with other programs closed; on a laptop, a draining battery or using every logical CPU makes timings unreliable.

## Demo (about 5 minutes)

Shows that every variant is exact and that C1 removes the contention on a hub.

1. Build and test:
   ```bash
   make && make test
   ```
   Expected: `tests: 3388 run, 0 failed`.
2. Make the star graph (one hub joined to a million leaves, a second to generate):
   ```bash
   awk 'BEGIN{for(i=1;i<=1000000;i++) print 0, i}' > data/star-1m.txt
   ```
3. Run each variant at 8 threads and show the variant, rounds, atomics, median time and `valid` columns:
   ```bash
   for a in bz jul smp hyb; do
     bin/kcore -g data/star-1m.txt -a $a -t 8 -r 5 | cut -d, -f5,13,14,18,19
   done
   ```
   What we got on a 6-core laptop:
   ```
   bz,0,0,0.016081,1
   jul,2,1000000,0.044331,1
   smp,2,191,0.020239,1
   hyb,2,8,0.022216,1
   ```
   Points to make: all four are `valid = 1`. B1 does one atomic per leaf, a million updates on the hub's counter, and gets no faster with more threads. C1 does **8**, one per thread, and is about 2× faster. B2 samples the hub's updates (191 atomics). Exact times vary from run to run.
4. Optional, a real graph (after `scripts/get_data.sh`): run the same loop on `data/web-Google.txt`. All variants are valid; C1 does about 20% fewer atomics than B1 but takes about the same time, because on real graphs at laptop core counts the hub atomics are not the bottleneck.

## Repository layout

```
src/        variants, bucket structure, work split, loader, checks, driver
tests/      unit tests, hand-checked graphs, fuzz harness (make test)
scripts/    get_data.sh, gen_rmat.cpp, run.sh, t9.sh, plot.py
results/    t9/<machine>/ final CSVs, plots/ figures
vault/      project notes (Obsidian): design, decisions, experiments, results log
external/   GBBS as a git submodule, for reference only
```

## Acknowledgements

- **Papers.** L. Dhulipala, G. E. Blelloch, J. Shun, *Julienne: A Framework for Parallel Graph Algorithms using Work-efficient Bucketing*, SPAA 2017 (B1). Y. Liu, X. Dong, Y. Gu, Y. Sun, *Parallel k-Core Decomposition: Theory and Practice*, SIGMOD 2025 (B2). V. Batagelj, M. Zaveršnik, *An O(m) Algorithm for Cores Decomposition of Networks*, 2003 (B0).
- **Code.** GBBS (https://github.com/ParAlg/gbbs) and the published code of Liu et al. were read for reference only. No code was copied; everything in `src/` is our own.
- **Datasets.** J. Leskovec, A. Krevl, SNAP Datasets, 2014 (http://snap.stanford.edu/data). R-MAT: D. Chakrabarti, Y. Zhan, C. Faloutsos, SDM 2004; generator written by us (`src/rmat.h`).
- **Tools.** g++, OpenMP, GNU make, Python and matplotlib, aria2 (optional).
- **AI tools.** Claude and Claude Code (Anthropic) were used to explain the papers, plan the work, draft code, tests and scripts, review branches and draft documentation. Each member reviewed and can explain the parts they own. Details per member are in `vault/08 Deliverables/Acknowledgements.md`.

**Who did what.** Raffay: repository and build, loader, B0 and the checks, datasets and R-MAT generator, fuzz harness, B2, measurement harness, report. Ibrahim: bucket structure, B1, the work-split and scheduling hooks (S). Hadeed: C1, driver, sweep and plotting scripts. Everyone ran the benchmarks on their own laptop.
