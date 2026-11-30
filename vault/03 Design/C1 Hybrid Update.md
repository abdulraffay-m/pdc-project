# C1: Degree-Aware Hybrid Update (our main contribution)

Owner: **Hadeed**. File: `src/hybrid.cpp`.

## The problem
In B1 each removed edge does an atomic increment on its target's counter. If thousands of removed vertices share one hub, all threads queue on that single counter, and its cache line bounces between cores.

## The idea in one line
Hubs get thread-private counters, everyone else keeps the shared atomic counter.

## Picture
One scoreboard with one pen (atomics, people queue) versus everyone keeping a sticky note and adding the notes up once at the end.

## Design
1. **Before peeling:** threshold `τ = o.th × (2m / n)`. Every vertex with `deg(v) > τ` is a hub and gets an index `hid[v]` in `0..H-1`. There are at most 2m/τ hubs, so this stays small.
2. **Per-thread arrays:** `loc[t]` of size H for each thread. Pad each thread's array to a cache-line boundary to avoid false sharing between threads.
3. **Edge loop** (through `for_edges` from [[Interfaces]]):
   - `deg(v) ≤ τ`: atomic `cnt[v]++`, as in B1.
   - hub: `loc[tid][hid[v]]++`, no atomic.
4. **Flush** (each thread its own list): every thread walks the hubs it touched this round and adds its count into the shared `cnt[v]` with **one atomic per (thread, hub)**, then zeroes it. The first add (old value 0) records the hub as moved, like a first touch in B1. Each thread keeps a list of touched hubs so the flush doesn't scan all H every round. *(Changed from a per-hub merge on 2026-11-29; see below and [[Decision Log]].)*
5. **Clamp and re-bucket**, exactly as B1: `D[v] = max(D[v] - cnt[v], k)`.

`o.st.atom` counts the non-hub increments **plus** the flushes, so it compares directly with B1's atomics.

### Why a flush and not a merge
The first version merged in parallel over hubs: `cnt[v] = Σ_t loc[t][hid[v]]`. Profiling on R-MAT 20 skewed (8 threads) put that merge at ~30% of C1's edge time:
- each hub's sum reads **every** thread's counter line, so the cross-core cache traffic the atomics caused moved into the merge instead of disappearing;
- a hub touched by several threads must be summed once, which needed a sequential pass with a `seen[]` flag;
- ~2,170 hubs were touched per round, under the `o.M = 2048` cut-off for going parallel, so the sum mostly ran on one thread.

The flush reads only the thread's own counters. A hub still gets atomics, but at most one per thread per round instead of one per edge, so at most `t` threads contend on it. It is also simpler: the gather and clamp are B1's code again.

## Why it's exact
- Addition is commutative and associative, so the sum of the flushed counts equals the number of atomic increments B1 would have done.
- Nobody reads a hub's degree mid-round. The round's peel set is fixed at the start, and new degrees are only used after the flush, which ends before the clamp.

So C1's output is identical to B1's by construction. Tests confirm it against B0.

## What we measure
- Time vs B1 and B2 on skewed graphs (SNAP social, R-MAT with rising skew) and flat graphs (roadNet-CA).
- **Atomics per round** (instrumented build) to show the reduction directly.
- τ sweep: `th ∈ {4, 8, 16, 32, 64}`.

## Expected result
Matches B1 on flat graphs, beats B1 on power-law graphs, competitive with B2 without B2's recount cost or probability parameter. If not, we report that and explain it from the counters.

## First result (2026-11-29, Hadeed's laptop, R-MAT 20 skewed; see [[Results Log]])
- Exact on every run. Atomics 15.1 M (B1) → 6.1–8.7 M (flush), 4.7 M (merge).
- Time: flush **level with B1** at 1–8 threads with `vtx` (1.00–1.03×), mixed with `edge`; faster than B2. Not faster than B1.
- Why: C1's edge loop pays an extra `hid[v]` read and branch per edge (~10–20%), and on 8 laptop threads B1's hub atomics aren't contended enough for removing them to pay that back (#36 measured on 96 cores). T9 on real SNAP graphs and the τ sweep decide the final claim.
- **Update 2026-11-30 (Raffay, Hadeed's OK):** the `hid[v]` cost was measured and removed. With no hubs at all (`-th 1e9`) C1 was 1.10–1.21× B1 on com-LiveJournal (ranges disjoint), because `hid` is a 16 MB array there and every edge read it. Now one `state` byte per vertex (live / peeled / live hub) replaces `gone`, so the edge loop reads one byte per edge like B1, and `hid[v]` only for hubs. After: 0.96–1.05× B1 with no hubs, ranges overlapping. Same answers and atomics (all tests, mutation-checked). See [[Results Log]].

## Viva questions to be ready for
- Why not use private counters for every vertex? (Memory n × threads, and the merge would cost O(n) per round.)
- Why is it exact? (Above.)
- How is it different from #36's sampling? (See the table in [[Paper 36 - Liu et al 2025]].)
- What happens with edge decomposition? (A hub's edges spread over all threads, which worsens contention in B1 and is exactly where C1 helps most.)
- Why does a hub still get atomics? (The flush: one per thread that touched it per round, at most `t` contending, instead of one per edge. A merge without atomics was tried first and was slower, because it read every thread's counters for every hub.)
- Why isn't C1 faster on your laptop? (Above: few threads means little contention, and the hub test costs a memory read per edge. The atomics counter shows the reduction is real.)
