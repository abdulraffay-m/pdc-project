# Datasets

All undirected after symmetrising. Sizes approximate. Downloaded by `scripts/get_data.sh` into `data/` (git-ignored). Source: SNAP, https://snap.stanford.edu/data/

| Graph | n | m | Type | Why | Machines |
|---|---|---|---|---|---|
| roadNet-CA | 2.0 M | 2.8 M | Road, flat degrees | No hubs; C1 should not help | all |
| com-Youtube | 1.1 M | 3.0 M | Social, skewed | Small skewed graph | all |
| web-Google | 0.9 M | 4.3 M | Web, hubs | Hubs, τ sweep | all |
| com-LiveJournal | 4.0 M | 34.7 M | Social | Large skewed graph | all |
| **com-Orkut** | 3.1 M | 117 M | Social, many rounds | **Anchor: used in both papers** | Ibrahim, Hadeed only |
| R-MAT, scales 20, 21, 22 | 2²⁰–2²² | 16n | Synthetic, skewed and flat | Controlled skew for C1; same graphs on every machine | all |
| R-MAT, scale 23 | 2²³ | 16n | Synthetic, skewed and flat | Largest synthetic point | Ibrahim, Hadeed only |
| **star-1m** | 1 M + 1 | 1 M | Synthetic: one hub joined to 10⁶ leaves | Maximum contention: every peeled leaf hits the same hub, so it shows the hub problem exists (B1 doesn't scale on it at all) | all |

## Notes
- **star-1m:** generate with `awk 'BEGIN{for(i=1;i<=1000000;i++) print 0, i}' > data/star-1m.txt` (9 MB, a second to make). The file name becomes the `graph` column, so use exactly `data/star-1m.txt`.
- com-Orkut needs roughly 1–2 GB in CSR plus loading overhead. Not on the 7.3 GB machine.
- R-MAT skew parameters (a, b, c, d): start from (0.57, 0.19, 0.19, 0.05) for strong skew and move toward (0.25, 0.25, 0.25, 0.25) for flat. Fix seeds.
- **R-MAT convention (so results compare across machines):** everyone runs the same scales, so "does C1 help on all three chips?" compares like with like. Everyone: scales 20, 21, 22, skewed and flat. Ibrahim and Hadeed also scale 23 (est. ~6.5 GB peak; needs `memory=12GB` in `.wslconfig`). Raffay's WSL sees 4.8 GB, so **21 is his limit** (measured 2026-11-29: rmat-21 peaks at 1.8 GB, rmat-22 at 3.6 GB, and next to Windows that swaps: identical rmat-21/22 runs varied up to 15×). Scale 22 comes from Ibrahim and Hadeed. `scripts/t9.sh` applies this automatically: peak memory is ~4× the file size, so it skips a graph when 4× its file is more than 60% of the machine's memory.
- **Don't share R-MAT files, regenerate them:** `bin/gen_rmat` is deterministic (seed 1 by default), so the same command gives a byte-identical file on every machine. Name files by scale and skew:
  ```
  bin/gen_rmat -s 22 -o data/rmat-22-skew.txt
  bin/gen_rmat -s 22 -a 0.25 -b 0.25 -c 0.25 -o data/rmat-22-flat.txt
  ```
  The file name becomes the `graph` column in the CSV, so everyone must use these exact names.
- Every dataset goes in [[Acknowledgements]] with its citation.
