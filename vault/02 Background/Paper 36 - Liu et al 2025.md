# Paper 36: Liu, Dong, Gu, Sun (SIGMOD 2025)

*Parallel k-Core Decomposition: Theory and Practice.* PDF in `09 Sources/`.

## Why it matters to us
It's the newer paper attacking the same problem. The project guide says it becomes our baseline, so its sampling idea is **B2**, and its VGC idea is our stretch goal **C2** (credited). Their headline: up to 52.5× faster than Julienne on 96 cores.

## Its three techniques
### 1. Sampling (reduces contention on high-degree vertices) → our B2
- Each vertex has a sampler: `mode` (sampling on or off), `rate`, `cnt` (samples taken).
- A vertex enters sample mode when its degree is above a `threshold` and is still far from k (`d̃[v]·r > k`).
- In sample mode, a decrement becomes `atomic_inc(cnt)` **with probability `rate`**, instead of an atomic decrement on the degree. Far fewer writes hit the hub.
- `rate = μ / ((1 − r) · d̃[v])`, with μ = Θ(log n) (they use μ = 4c·ln n, c > 2) and r = 10%.
- When `cnt` reaches μ, the vertex is **resampled**: its true degree is recounted from live neighbours, and it either leaves sample mode or gets a new rate.
- Errors are detected and corrected, so the output stays exact (Las Vegas, not Monte Carlo). Sampling doesn't break work-efficiency.

### 2. VGC: vertical granularity control (reduces round overhead on sparse graphs) → our C2
- When peeling a low-degree vertex, put neighbours that drop to k into a **local FIFO queue** and peel them in the same subround, instead of waiting for the next one.
- Queue size fixed at 128 in their code. When full, fall back to the normal next frontier.
- Cuts the number of subrounds by 5–40× on their graphs, and improves sparse graphs by 1.72–31.2×.

### 3. HBS: hierarchical bucketing structure (helps graphs with high coreness)
- Out of our scope. We keep Julienne's bucket structure.

## How C1 differs from their sampling
| | #36 sampling | Our C1 |
|---|---|---|
| Trick | Random subset of decrements on hubs | Per-thread private counts on hubs, flushed into the shared counter with at most one atomic per (thread, hub, round) |
| Concurrent updates on one hub per round | O(log n / (1 − r)) (Sec. 4.1.5) | at most the number of threads, whatever the hub's degree (B1: one per peeled neighbour) |
| Randomness | Yes (rate, μ, r) | None |
| Recount | Yes, on resample | Never needed |
| Parameters | threshold, μ, r | threshold τ only |
| Exact | Yes, after error correction | Yes, by construction |

Use this table in the viva. Don't claim C1 found the problem; claim it's a simpler, exact alternative, measured head to head.

## Open question to check
- [x] Read their Section 4.1 fully and confirm they don't already use per-thread counters anywhere. (Owner: Hadeed, since C1 is his.)

### Answer (checked 2026-11-28, Hadeed)
**No. Paper #36 never uses per-thread or private counters for high-degree vertices.** Page numbers below are the printed ones, which match the PDF pages.

What Section 4.1 actually does (pp. 5–7):
- A sampled hub has **one shared counter**, `σ[u].cnt`. A decrement becomes `atomic_inc(σ[u].cnt)` with probability `rate` (Alg. 5, line 6, p. 6). The text says outright that this increment "is also performed atomically, as multiple threads may be accessing u concurrently" (p. 7).
- A vertex that isn't sampled gets a plain `atomic_dec(d̃[u])` (Alg. 5, line 9, p. 6).
- The exact degree comes back through `Resample`, which recounts live neighbours (Alg. 5, line 19, p. 6). Errors are detected and fixed in Sec. 4.1.4 (p. 7).
- Their contention claim (Sec. 4.1.5, p. 7) is that a hub's shared counter now sees O(log n / (1 − r)) concurrent updates instead of O(d(v)). They reduce the number of atomics on the shared location. They don't make the counter private.

The rest of the paper, checked too:
- **PKC's "thread-local buffer"** (p. 8, Sec. 4.2; p. 10, Sec. 6.2.1) is a per-processor buffer of *frontier vertices*, used to skip subrounds. It holds no degree counters.
- **HBS** (Sec. 5, pp. 8–9) is a bucket structure. It has nothing to do with counters.

**One thing to be careful about in the report.** Paper #36 describes **Julienne's offline peel** (Sec. 3.2, Alg. 2, pp. 4–5; also p. 2) as collecting every decrement of a subround in a list and counting them with a **Histogram / semisort**. That makes it "race-free" (pp. 2, 10). So *exact batched counting without atomics* is not new; Julienne does it for **every** vertex. What C1 adds is:
1. it is **degree-aware**: shared atomics for ordinary vertices, private counts only for hubs above τ;
2. it counts with **per-thread arrays**, each thread flushing its hub counts into the shared counter with one atomic per (thread, hub, round), not a global histogram or semisort (the first version summed every hub over all threads; Hadeed measured it at ~30% of C1's edge time and replaced it, Decision Log 2026-11-29);
3. compared with #36 it is exact by construction, with no sampling, no recount and no error path.

How to word it: "#36 reduces hub contention by sampling, so fewer atomics hit a shared counter. C1 gives each thread a private count for hubs and flushes it with one atomic per thread per round, so a hub sees at most as many concurrent updates as there are threads, whatever its degree; everything else keeps cheap atomics." Don't write "removes hub atomics entirely": the flush still uses atomics. Don't write "first to avoid atomics on hubs", because Julienne's histogram already avoids atomics.

Not checked: PKC [38] and ParK [18] themselves, beyond #36's description of them.
