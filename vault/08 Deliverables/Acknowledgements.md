# Acknowledgements (keep this current)

Add things **as you use them**. This list goes straight into the README and the report.

## Papers
- L. Dhulipala, G. E. Blelloch, J. Shun. Julienne: A Framework for Parallel Graph Algorithms using Work-efficient Bucketing. SPAA 2017.
- Y. Liu, X. Dong, Y. Gu, Y. Sun. Parallel k-Core Decomposition: Theory and Practice. SIGMOD 2025.
- V. Batagelj, M. Zaversnik. An O(m) Algorithm for Cores Decomposition of Networks. 2003.

## Code and repositories
- GBBS (https://github.com/ParAlg/gbbs): read for reference, used as a git submodule for the reference run. No code copied into `src/`.

## Libraries and tools
- OpenMP, g++, Python + matplotlib (plots only).
- aria2 (optional): used by `scripts/get_data.sh` to download SNAP graphs over several connections; plain wget otherwise.

## Datasets
- SNAP (J. Leskovec, A. Krevl, SNAP Datasets, 2014): roadNet-CA, com-Youtube, web-Google, com-LiveJournal, com-Orkut.
- R-MAT generator: written by us (`src/rmat.h`), following D. Chakrabarti, Y. Zhan, C. Faloutsos. R-MAT: A Recursive Model for Graph Mining. SDM 2004.

## AI tools
| Who | Tool | What for |
|---|---|---|
| Group | Claude (Anthropic) | Paper explanations, proposal and slide drafting, project planning, this vault |
| Raffay | Claude Code (Anthropic) | T0 repo setup: Makefile, CI workflow, `.gitattributes`, submodule |
| Raffay | Claude Code (Anthropic) | T1: drafting the loader, B0, `same`/`is_core` and tests, and explaining BZ; reviewed and walked through by Raffay |
| Raffay | Claude Code (Anthropic) | T8: drafting `get_data.sh`, the R-MAT generator (`rmat.h`, `gen_rmat`) and the fuzz harness, and diagnosing the slow SNAP downloads; walked through by Raffay |
| Raffay | Claude Code (Anthropic) | T4: B2 design (adapting #36's sampling to Julienne-style buckets), implementation plan, drafting `sample.cpp` and its tests, speed measurements, and an independent AI code review of the branch; design choices discussed and approved by Raffay |
| Hadeed | Claude Code (Anthropic) | Reading Paper #36 Sec. 4.1 (and the rest of the paper) for per-thread counters; drafting the answer in the Paper 36 note; checked by Hadeed |
| Hadeed | Claude Code (Anthropic) | T7a: drafting the driver (`src/main.cpp`: CLI, timing, CSV row) and its manual tests; walked through by Hadeed |
| Ibrahim | Claude Code (Anthropic) | T2a: drafting `opts.h`, `bkt.h`, `split.h`, `variants.h` and the `for_edges` test; walked through by Ibrahim |
| Ibrahim | Claude Code (Anthropic) | T2: drafting `bkt.cpp` (lazy entries, window plus overflow, block histograms) and its tests; walked through by Ibrahim |
| Ibrahim | Claude Code (Anthropic) | T3: drafting B1 (`julienne.cpp`) and its tests; walked through by Ibrahim |
| Ibrahim | Claude Code (Anthropic) | T6: drafting edge decomposition and the imbalance counter in `split.h` and their tests; walked through by Ibrahim |
| Hadeed | Claude Code (Anthropic) | T7: drafting `scripts/run.sh` (sweep) and `scripts/plot.py` (report figures); walked through by Hadeed |
| Hadeed | Claude Code (Anthropic) | T5: drafting C1 (`hybrid.cpp`) from B1's loop and Hadeed's design, `test_hyb.cpp` and the fuzz additions, the timing runs and the profile that led to replacing the merge with a per-thread flush; design decision and review by Hadeed |
| Hadeed | Claude Code (Anthropic) | T7b: hooking `Opts`/`Stats` and the `jul`/`smp` dispatch into the driver, the `-ch` flag and `ch`/`M` columns in `main.cpp`, `run.sh` and `plot.py`, and the driver-vs-B0 check; reviewed step by step by Hadeed |
| Hadeed | Claude Code (Anthropic) | T9: machine setup (WSL clone, downloads, graph generation, memory and power-setting checks), checking the overnight run's output and drafting its Results Log entry; numbers checked and run started by Hadeed |
| Raffay | Claude Code (Anthropic) | T9 readiness: independent review of C1 and B2 results, the thread-count, contention and B2-threshold experiments, reading #36's published code for its sampling defaults (via a web-fetch agent), the `min_s`/`max_s` columns and variant interleaving in the harness, and the vault updates; decisions taken by Raffay |
