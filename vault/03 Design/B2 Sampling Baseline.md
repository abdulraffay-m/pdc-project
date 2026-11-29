# B2: Simplified Sampling Baseline (from paper #36)

Owner: **Raffay**. File: `src/sample.cpp`. Credit: Liu, Dong, Gu, Sun, SIGMOD 2025, Section 4.1 (Alg. 4 and 5). The idea is theirs; the code and the adaptation to Julienne-style buckets are ours.

Design agreed 2026-11-28 (T4). Status: **implemented** (`src/sample.cpp`, PR #16).

## Why it exists
The project guide says a newer paper on the same idea becomes the baseline. #36 attacks hub contention in atomic-counting peels with sampling, so B2 is the rival to our C1: same hub threshold τ, same bucket structure, same `for_edges`, so only the way a hub's lost neighbours are counted differs.

## Goals, non-goals, anti-goals
- **Goal:** fewer atomics on hub counters than B1, and **exactly B0's answer on every run**.
- **Non-goals:** #36's online peel, VGC, HBS, and their restart with a larger μ. Tuning B2 to win.
- **Anti-goals:** a wrong answer ever. Changing B1, `bkt`, `split.h` or any signature in [[Interfaces]]. Tests that pass without ever exercising the sampling path.

## How sampling works (worked example)
For a hub, don't count every lost neighbour: count a random sample, and recount exactly when the sample says the degree has dropped a lot.

Each vertex has a sampler: whether it is sampled now (stored in the same byte as B1's "peeled" flag, `state` = live / peeled / sampled, so the edge loop reads one byte per edge as B1 does), `rate`, `smp` (samples so far). While v is sampled, `D[v]` stays frozen at its last exact count D̃.
- μ = 4·c·ln n (c = `o.c` = 3), rounded up, at least 1. r = `o.r` = 0.1.
- `rate = μ / ((1 − r) · D̃)`: μ samples are expected exactly when v has lost (1 − r)·D̃ neighbours, i.e. when its degree should be near r·D̃.

Example with μ = 20 for readability: hub h, D̃ = 1000, rate ≈ 0.022.

| Round | h's neighbours peeled | B1: atomics on h | B2: atomics on h | `smp` |
|---|---|---|---|---|
| 1 | 300 | 300 | ≈ 7 | 7 |
| 2 | 400 | 400 | ≈ 9 | 16 |
| 3 | 250 | 250 | ≈ 6 | 22 ≥ μ → **resample** |

Resample = count h's live neighbours exactly: 50. Set D = 50, then either sample again with a new rate or leave sample mode (from then on, normal atomics). Cost: ~22 atomics + one uncontended read of 1000 neighbours, versus 950 atomics on one counter.

## Adapting #36 to Julienne's buckets (the important part)
#36 raises the level k one step at a time and checks every sampled vertex at each level (`Validate`). Our `Bkt::next()` **jumps** to the next non-empty level. So a sampled hub's true degree can lie inside a skipped range of levels, and it would miss its level. The design handles this with two checks and one detection rule:

1. **Check at the end of every round, against k + 1** (the lowest level the next round can have). v is invalid if `D̃·r ≤ k+1` or `smp ≥ rate·(D̃ − (k+1))/4` (#36's two `Validate` conditions). Invalid → resample now, while still at level k, so its exact degree goes back into the buckets before the level can move. Only the hubs that got samples this round are checked: check 2 (below) left every hub valid for k + 1, and a hub's verdict can only change through new samples, so this is exactly as strict as checking them all, at a fraction of the cost.
2. **Check every sampled hub when `next()` returns a new level** k, against the same bar k + 1, before the frontier is peeled.
3. **Detection rule at every resample**, at level k: count `s` = neighbours that were alive when level k started (not peeled, or peeled at level k).
   - `s < k`: v should have been peeled at an earlier level. **Sampling error.**
   - otherwise: `D[v] = max(live neighbours, k)` (the usual clamp), and v is re-filed in the buckets.
   - If v was itself returned in this level's frontier (a jump landed exactly on its frozen D̃), it is fine only if its exact degree is k; otherwise it is an error.

Why the rule is exact: a sampled hub's frozen D is never below its true degree, and its true degree only goes down. If v missed an earlier level k0 < k (its true degree fell to k0 or less while its frozen D kept it in a higher bucket), then at any later recount it has at most k0 < k neighbours alive at level k: the error is caught, however long ago it happened and however many hubs erred. If v has ≥ k such neighbours, it really belongs at level k or above.

**What guarantees exactness, and what each check is for** (confirmed by the final review, with 28,800 adversarial runs and no wrong answer):
- **Exactness = check 2 + the detection rule.** A sampled hub can only reach a frontier in the first round of a new level (while sampled, its frozen D is above k + 1, and it is never re-filed at k), and check 2 always recounts such a hub before the frontier is peeled. So no hub is ever peeled with a stale degree, and every missed level is caught by the rule.
- **Check 1 keeps fallbacks rare.** It recounts hubs whose samples say they dropped fast, before `next()` can jump past their true degree. Without it the answer is still exact, but B2 falls back to B1 much more often (deleting check 1 makes the "no fallback in the 48-setting grid" test fail; deleting check 2 or the rule makes exactness tests fail).

**On a sampling error, B2 discards its work and returns B1's answer** (`jul(g, o)`), printing a line to stderr. So the output is always exact ("Las Vegas"). This differs from #36's recovery (restart with stronger parameters) and is reported as our simplification. Errors should be rare: checks 1 and 2 recount a hub well before its estimate approaches the level, except when a level jump skips over it. We will count fallbacks in the benchmarks and report them if any appear.

## Which vertices are sampled
`set_sampler(v, k)`: sample v iff
- `D[v] > τ`, with τ = `o.th` × average degree (2m/n), **the same τ as C1**;
- `D[v]·r > k + 1` (far from the current level). The bar is k + 1, the same as the checks: with plain k, a hub with k < D·r ≤ k + 1 would be sampled and then recounted again every round. It is also what lets check 1 look only at the hubs sampled this round;
- `(1 − r)·D[v] > μ` (otherwise rate ≥ 1 and sampling saves nothing).

Evaluated at the start (k = 0) and after every resample. #36 uses the current degree here too.

## The round, compared with B1 (`julienne.cpp`)
Approach, in two stages (agreed by the group, see [[Decision Log]]):
1. **Now: B2 has its own copy of B1's round loop** in `sample.cpp`, kept structurally identical to `julienne.cpp` apart from the sampling parts. B1, `bkt` and `split.h` are untouched. Writing B2 first pins down exactly where a variant needs to hook into the loop.
2. ~~Once C1 exists as code: extract one shared round loop~~ **Deferred on 2026-11-29**: not worth the time and risk before the freeze; a control experiment (each variant with its counting switched off must match B1) gives measured evidence instead. Options, triggers for coming back, and pitfalls: [[Shared Loop (deferred)]].

Considered and not taken: extracting the shared loop before B2 and C1 exist (the hooks would be guessed from design notes, not from code), and hooks inside `jul()` (an interface change that blurs "B1 is the paper's method").

| Step | B1 | B2 adds or changes |
|---|---|---|
| `next()` → (k, fr) | same | if k is a new level: check 2 |
| peel fr | same | |
| edge loop (`for_edges`) | atomic `cnt[v]++` | if v is sampled: with probability `rate[v]`, atomic `smp[v]++`; the thread that takes it to μ queues v for resampling |
| after the loop | clamp moved vertices | resample the queued hubs (detection rule) |
| `update()` | moved vertices | moved + resampled vertices |
| end of round | | check 1 for the hubs sampled this round |

Race safety (CLAUDE.md): `state`, `rate` and `D` of sampled vertices are only read during the edge loop and only written in the resample/check phases outside it; `smp` and `stamp` are atomic; random generators and resample queues are per thread. Inside the parallel recounts a hub's `state` can be written by its own recount while a neighbour's recount reads it, so those accesses are atomic too.

## Randomness
One `mt19937_64` per thread, seeded `o.seed + tid`, padded to its own cache line, uniform numbers from the raw bits (as in `rmat.h`). Runs are identical with `static` scheduling. With `dynamic`/`guided` the samples, not the answer, can differ between runs.

## Counters (fair comparison with C1)
`o.st.atom` = B1-style atomics on `cnt` + every atomic read-modify-write on a sampled hub: the `smp` increments and the `stamp` updates that list a hub for check 1 (at most one per thread, hub and round). Both hit the same hot hub, so both count. `rounds`, `imb` (from `for_edges`), `t_edge` (edge loop + recounts, since both read edges), `t_bkt` as in B1. After a fallback, the counters are B1's.

## Tests (`tests/test_smp.cpp`, and the fuzz table)
- Every hand graph of [[Correctness]] = B0 at 1/2/4/8 threads × 3 schedules × 2 decompositions.
- **Sampling really happens:** with a low τ (e.g. `th = 2`) on the star with 10⁵ leaves and on skewed R-MAT, B2's atomics must be well below B1's. A run that fell back to B1 would report B1's count, so this also catches frequent fallbacks.
- 100 seeds on skewed R-MAT with low τ: always = B0.
- Extreme parameters (tiny μ, large r): still = B0.
- `{"smp", smp}` added to the fuzz table in `tests/test_fuzz.cpp`.

## Left to the builder
Array layout, how the sampled list is kept compact, and loop scheduling inside the resample/check phases.

## Known limitations (decided 2026-11-29 not to fix)
- **No test catches a frontier hub being re-filed.** Today's code never does it, and if a future edit did, `Bkt::insert` silently drops peeled ids, so the answer stays correct and only a little work is wasted. A guard would need test plumbing in Ibrahim's `Bkt` for no change in any result.
- **Check 2 scans every sampled hub at every new level.** Measured at 1–3% of B2's time (0.01–0.03 s on com-LiveJournal, 0.02–0.09 s on R-MAT 20). It mirrors #36's own per-level `Validate`, so optimising it would make B2 less faithful to the paper. It could grow in the E3 sweep at very low `th`; if it does, note it in the report.

## Viva questions to be ready for
- **Why is sampling still exact?** A sampled hub's frozen degree is never below its true degree, and degrees only go down. So a hub that missed its level has fewer than k neighbours alive at level k at any later recount, and the detection rule catches it; then B2 returns B1's answer. Check 2 makes sure a hub is always recounted before it can be peeled. Checked by the final review: 28,800 adversarial runs, no wrong answer.
- **What does μ control?** How many samples before trusting the estimate; Θ(log n) gives #36's high-probability guarantee (Lemma 4.1, Thm 4.2).
- **Why the extra check at the end of each round?** Our buckets jump levels; #36's don't. The k + 1 check recounts a hub before a jump can skip its true degree, so B2 rarely needs the fallback. Exactness itself comes from the new-level check (a hub is recounted before it can be peeled) plus the detection rule. (Deleting the end-of-round check makes B2 fall back far more often; deleting the new-level check gives wrong answers.)
- **Why is B2 slower than B1 on our laptops?** At 8 threads hub contention is mild, so the atomics sampling saves cost little, while its recounts (#36's validity rule recounts a hub after ~25% loss) and per-vertex samplers cost something. #36 measured on 96 cores, where contention is far heavier. See [[Results Log]], 2026-11-29.
- **Why fall back to B1 instead of #36's restart?** Less code, always exact, and the cost only appears in the rare error case. Fallbacks are counted and reported.
- **How is B2 different from C1?** See the table in [[Paper 36 - Liu et al 2025]]: B2 reduces hub atomics randomly and needs recounts; C1 removes them with private counters and needs no recount.
