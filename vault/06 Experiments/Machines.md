# Machines

| Owner | CPU | Cores / threads | RAM | OS | Compiler | Max threads in runs |
|---|---|---|---|---|---|---|
| Raffay | AMD Ryzen 5 5625U | 6 / 12 | ~7.3 GB (4.8 GB visible to WSL) | Win 11 + WSL2 Ubuntu 22.04.3 | gcc 11.4.0 | 12 |
| Ibrahim | Intel i5-8350U | 4 / 8 | 16 GB | Win 10 + WSL2 Ubuntu 24.04 | gcc 13.3 | 8 |
| Hadeed | Intel i5-13420H (4P + 4E) | 8 / 12 | 16 GB | Win 11 + WSL2 Ubuntu 24.04 | gcc 13.3 | 12 |

## Notes
- Machine names in the CSV: `raffay`, `ibrahim`, `hadeed`.
- Three different chips (AMD; old Intel; Intel hybrid with P and E cores) is useful for the report: does C1 help on all of them?
- Hadeed's i5-13420H has performance and efficiency cores. Scaling past 8 threads may flatten because E-cores are slower; mention this if it shows up.
- WSL2: give it enough memory in `.wslconfig` for com-Orkut (e.g. `memory=12GB`).
- WSL2: for benchmark runs (T9), keep the repo and `data/` inside the Linux filesystem (e.g. `git clone` into `~/pdc-project` from the Ubuntu terminal), not under `/mnt/c`. Reading files from the Windows drive is about 3x slower: loading roadNet-CA took ~9.6 s from `/mnt/c` vs ~3.4 s from `~` (Raffay, 2026-11-28). Kernel times are unaffected (only the kernel is timed), but `run.sh` reloads the graph for every configuration, so a sweep takes much longer.
- Raffay builds under WSL2 (kernel 6.18.58.1-microsoft-standard-WSL2). The gcc 11.2.0 in the proposal was the native Windows MinGW compiler, which we don't use.
