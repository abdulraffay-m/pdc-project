// B2: simplified sampling baseline (task T4). The sampling idea is from
// Liu, Dong, Gu and Sun, "Parallel k-Core Decomposition: Theory and
// Practice", SIGMOD 2025, Sec. 4.1 (Alg. 4 and 5); this OpenMP code and its
// adaptation to Julienne-style buckets are ours. Design and exactness
// argument: vault/03 Design/B2 Sampling Baseline.md.
//
// The round loop is a copy of B1's (julienne.cpp) and is kept structurally
// identical, so B1 and B2 differ only in how a hub's lost neighbours are
// counted, which keeps the B1 / B2 / C1 comparison fair. A shared loop for
// the three was considered and deferred; a control experiment (B2 with
// sampling switched off must run at B1's speed) checks the fairness instead
// (Decision Log, 2026-11-29; vault/03 Design/Shared Loop (deferred).md).
//
// One round (as B1, with B2's additions marked):
//   0. [B2] If k is a new level: check 2 on every sampled hub, against k + 1.
//   1. next() hands out every vertex whose current degree is the lowest
//      level k. They are peeled together: core[u] = k.
//   2. Edge loop (for_edges): for every peeled u and live neighbour v,
//      count one lost neighbour in cnt[v] with an atomic increment. The
//      first thread to touch v also records it as "moved".
//      [B2] If v is a sampled hub, count the loss only with probability
//      rate[v], in smp_cnt[v]; at mu samples, v is queued for a recount.
//   3. For each moved v: D[v] = max(D[v] - cnt[v], k) (the clamp), cnt = 0.
//      [B2] Recount the queued hubs exactly.
//   4. update() re-files the moved (and recounted) vertices.
//   5. [B2] Check 1 against level k + 1, on the hubs sampled this round.
//
// Why the two checks: #36 raises the level one step at a time and checks
// every sampled vertex at each level. Bkt::next() jumps to the next
// non-empty level, which could skip past a sampled hub's true degree.
// Check 1 recounts hubs that could be close before the level can move;
// check 2 catches the rest when a new level starts. Every recount applies
// the detection rule (see recount); on a sampling error B2 returns B1's
// answer, so the output is always exact.

#include "bkt.h"
#include "split.h"
#include "variants.h"

#include <omp.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>

namespace {   // local to this file: julienne.cpp has its own Buf

// A per-thread list padded to its own cache line. Plain vector<vector<int>>
// would put the size fields of neighbouring threads' lists in one cache
// line, and every push_back would bounce it between cores (false sharing).
struct alignas(64) Buf {
    std::vector<int> v;
};

// Per-thread random generator and per-thread counter, each on its own cache
// line for the same reason.
struct alignas(64) Rng {
    std::mt19937_64 g;
};
struct alignas(64) Count {
    long long n = 0;
};

// Uniform in [0, 1) from the raw 64-bit output, the same on every compiler
// (as in rmat.h).
double uniform(std::mt19937_64& g) {
    return (double)(g() >> 11) * 0x1.0p-53;
}

// Appends every per-thread list to out and empties the lists.
void gather(std::vector<Buf>& bufs, std::vector<int>& out) {
    for (Buf& b : bufs) {
        out.insert(out.end(), b.v.begin(), b.v.end());
        b.v.clear();
    }
}

// How many times smp() fell back to B1. Only written by the thread that
// called smp(), outside any parallel region.
int fallbacks = 0;

}   // namespace

// Test hook (not part of Interfaces.md): see tests/test_smp.cpp.
int smp_fallbacks() { return fallbacks; }

std::vector<int> smp(const G& g, Opts& o) {
    omp_set_num_threads(o.t);                         // Bkt's loops use the default team
    o.st = Stats();
    int n = g.n;

    std::vector<int> D(n), core(n, 0), cnt(n, 0);
    // [B2] B1's gone[] and the sampler's on/off flag in one byte, so the
    // edge loop reads one small array per edge, as in B1. (A separate flag
    // array cost an extra random memory access per edge: ~18% of B1's edge
    // loop on com-LiveJournal.)
    enum : unsigned char { LIVE = 0, PEELED = 1, SAMPLED = 2 };
    std::vector<unsigned char> state(n, LIVE);
    for (int v = 0; v < n; v++) D[v] = g.deg(v);

    // [B2] Sampling parameters (#36 Alg. 5). mu: samples to collect before
    // trusting the estimate, Theta(log n). r: recount when the degree has
    // probably fallen to r times its last exact value. tau: the hub
    // threshold, the same as C1's so the comparison is fair.
    const double r = o.r;
    const int mu = n > 1 ? std::max(1, (int)std::ceil(4 * o.c * std::log((double)n))) : 1;
    const double tau = n > 0 ? o.th * (2.0 * (double)g.m / n) : 0;

    // [B2] Per-vertex sampler. While state[v] == SAMPLED, D[v] stays frozen
    // at v's last exact degree and smp_cnt[v] counts the sampled losses.
    std::vector<double> rate(n, 0);
    std::vector<int> smp_cnt(n, 0);
    std::vector<int> sampled;                         // the vertices in state SAMPLED

    // Sample v iff it is a hub, far from the current level, and the rate
    // would be below 1 (otherwise sampling saves nothing). "Far" uses the
    // same bar as check 1 (k + 1): with plain k, a hub with
    // k < D*r <= k + 1 would be sampled and then recounted again every round.
    // Called inside parallel recounts, where another iteration may be
    // recounting a neighbour of v and reading state[v] at the same time:
    // atomic write (a plain byte store on x86, so it costs nothing).
    auto set_sampler = [&](int v, int k) {
        bool on = D[v] > tau && D[v] * r > k + 1 && (1 - r) * D[v] > mu;
        unsigned char s = on ? SAMPLED : LIVE;
        #pragma omp atomic write
        state[v] = s;
        if (on) {
            rate[v] = mu / ((1 - r) * D[v]);
            smp_cnt[v] = 0;
        }
    };
    for (int v = 0; v < n; v++) {
        set_sampler(v, 0);
        if (state[v] == SAMPLED) sampled.push_back(v);
    }

    // [B2] Exact recount of v at level k (#36's Resample) with the detection
    // rule. s counts v's neighbours that were alive when level k started
    // (not peeled, or peeled at level k). A sampled hub's frozen D is never
    // below its true degree, and its true degree only goes down. So if v
    // missed an earlier level k0 < k (its true degree fell to k0 or less
    // while its frozen D kept it in a higher bucket), then s <= k0 < k now:
    // the error is caught however long ago it happened, and however many
    // hubs erred. s >= k means v really belongs at level k or above.
    // Otherwise D[v] = max(live, k), the usual clamp.
    // Runs in parallel over a list without duplicates: writes only v's own
    // entries; core is not written while recounts run; state[u] of a
    // neighbour may be written by u's own recount at the same moment
    // (only SAMPLED <-> LIVE, never PEELED), so it is read atomically.
    auto recount = [&](int v, int k) -> bool {
        int live = 0, at_level = 0;
        for (long long j = g.off[v]; j < g.off[v + 1]; j++) {
            int u = g.adj[j];
            unsigned char su;
            #pragma omp atomic read
            su = state[u];
            if (su != PEELED) live++;
            else if (core[u] == k) at_level++;
        }
        if (live + at_level < k) return false;
        D[v] = std::max(live, k);
        set_sampler(v, k);
        return true;
    };

    double t0 = omp_get_wtime();
    Bkt bk(n, D, o.nb, o.M);
    o.st.t_bkt += omp_get_wtime() - t0;

    std::vector<Buf> loc(o.t), redo(o.t), refile(o.t), touched(o.t);
    std::vector<Rng> rng(o.t);
    for (int t = 0; t < o.t; t++) rng[t].g.seed(o.seed + t);
    std::vector<Count> sampled_atoms(o.t);
    std::vector<int> moved, fix, recent;
    // [B2] stamp[v] = the last round in which sampled hub v got a sample.
    // Lets each hub enter this round's "recent" list once.
    std::vector<int> stamp(n, 0);
    double imb_sum = 0;                               // per-round imbalance, averaged at the end

    // [B2] #36's Validate against level K, for the sampled hubs in list:
    // recount the ones whose estimate may be near K, or whose samples say
    // they lost more than expected. Recounted hubs whose degree changed land
    // in fix, for the caller to re-file. A hub in this level's frontier
    // (check 2 after a jump onto its frozen degree, so D[v] == k) is already
    // marked peeled by Bkt: its recount must confirm degree k, and it is not
    // re-filed. Each listed v is handled by one iteration (private; lists
    // hold no duplicates); refile[tid] is private; ok is a reduction.
    auto check = [&](const std::vector<int>& list, int K, int k, bool new_level) -> bool {
        bool ok = true;
        long long ns = (long long)list.size();
        #pragma omp parallel for schedule(dynamic, 16) reduction(&&:ok) if(ns > 64)
        for (long long i = 0; i < ns; i++) {
            int v = list[i];
            if (state[v] != SAMPLED) continue;
            if (D[v] * r > K && smp_cnt[v] < rate[v] * (D[v] - K) / 4) continue;
            bool in_frontier = new_level && D[v] == k;
            if (!recount(v, k)) { ok = false; continue; }
            if (!in_frontier) refile[omp_get_thread_num()].v.push_back(v);
        }
        fix.clear();
        gather(refile, fix);
        return ok;
    };

    // Drops hubs that left sampling from the sampled list. Only needed after
    // recounts, the only place a hub stops being sampled.
    auto compact = [&]() {
        sampled.erase(std::remove_if(sampled.begin(), sampled.end(),
                                     [&](int v) { return state[v] != SAMPLED; }), sampled.end());
    };

    auto fall_back = [&](int k) {
        fallbacks++;
        std::fprintf(stderr, "smp: sampling error detected at level %d, returning B1's answer\n", k);
        return jul(g, o);
    };

    int prev_k = -1;
    while (true) {
        t0 = omp_get_wtime();
        auto [k, fr] = bk.next();
        o.st.t_bkt += omp_get_wtime() - t0;
        if (k < 0) break;
        o.st.rounds++;
        long long nf = (long long)fr.size();

        // [B2] Step 0, check 2: a new level, before its frontier is peeled.
        // It uses check 1's bar (k + 1), so afterwards every sampled hub is
        // known to be fine for the rest of the level unless it gets new
        // samples. That is what lets check 1 look only at those hubs.
        if (k > prev_k) {
            prev_k = k;
            t0 = omp_get_wtime();
            bool ok = check(sampled, k + 1, k, true);
            compact();
            o.st.t_edge += omp_get_wtime() - t0;
            if (!ok) return fall_back(k);
            bk.update(fix, D, k);
        }

        // Peel the frontier. Each u is written by one iteration only
        // (private), and the implicit barrier at the end of the loop makes
        // state[] complete before any thread reads it in the edge loop.
        #pragma omp parallel for schedule(static) if(nf > o.M)
        for (long long i = 0; i < nf; i++) {
            core[fr[i]] = k;
            state[fr[i]] = PEELED;
        }

        // Step 2. D, state and rate are only read here (written before
        // / after the loop). cnt[v] and smp_cnt[v] are shared between
        // threads: atomic capture, and so is stamp[v]. loc[tid], redo[tid],
        // touched[tid], rng[tid] and sampled_atoms[tid] are private.
        int round = o.st.rounds;
        t0 = omp_get_wtime();
        imb_sum += for_edges(g, fr, o, [&](int u, int v, int tid) {
            (void)u;
            unsigned char s = state[v];
            if (s == PEELED || D[v] <= k) return;     // peeled, or already at the floor k
            if (s == SAMPLED) {
                // [B2] Sampled hub (#36 Alg. 5, line 6): count this loss
                // only with probability rate[v].
                if (uniform(rng[tid].g) >= rate[v]) return;
                int old;
                #pragma omp atomic capture
                old = smp_cnt[v]++;
                sampled_atoms[tid].n++;
                if (old + 1 == mu) redo[tid].v.push_back(v);   // exactly one thread reaches mu
                // Only hubs with new samples can fail check 1 later in the
                // same level; the first thread to stamp v this round lists it.
                // A plain atomic read first, so the contended read-modify-
                // write happens at most once per thread, hub and round. It
                // sits on the same hot hub as smp_cnt, so it is counted in
                // the atomics too (fair comparison with C1).
                int seen;
                #pragma omp atomic read
                seen = stamp[v];
                if (seen != round) {
                    int last;
                    #pragma omp atomic capture
                    { last = stamp[v]; stamp[v] = round; }
                    sampled_atoms[tid].n++;
                    if (last != round) touched[tid].v.push_back(v);
                }
                return;
            }
            int old;
            #pragma omp atomic capture
            old = cnt[v]++;
            if (old == 0) loc[tid].v.push_back(v);    // exactly one thread sees 0
        });
        o.st.t_edge += omp_get_wtime() - t0;

        // Gather the per-thread lists into one. Offsets by a prefix sum over
        // threads, then each thread copies its own list into its own range.
        t0 = omp_get_wtime();
        std::vector<long long> at(o.t + 1, 0);
        for (int t = 0; t < o.t; t++) at[t + 1] = at[t] + (long long)loc[t].v.size();
        moved.resize(at[o.t]);
        #pragma omp parallel for schedule(static) if(at[o.t] > o.M)
        for (int t = 0; t < o.t; t++) {
            std::copy(loc[t].v.begin(), loc[t].v.end(), moved.begin() + at[t]);
            loc[t].v.clear();
        }

        // Step 3, the clamp. Each v appears once in moved, so D[v] and
        // cnt[v] are written by one iteration only (private). All of the
        // round's decrements are already in cnt[v] (the edge loop ended
        // with a barrier), which is what makes the clamp correct.
        long long nm = (long long)moved.size(), atoms = 0;
        #pragma omp parallel for schedule(static) reduction(+:atoms) if(nm > o.M)
        for (long long i = 0; i < nm; i++) {
            int v = moved[i];
            atoms += cnt[v];                          // one atomic per counted edge
            D[v] = std::max(D[v] - cnt[v], k);
            cnt[v] = 0;
        }
        o.st.atom += atoms;
        o.st.t_bkt += omp_get_wtime() - t0;

        // [B2] Recount the hubs whose sample count reached mu this round.
        // A sampled hub never got cnt, so it is not in moved; after its
        // recount it is re-filed with the moved vertices. Each queued v is
        // in exactly one redo list (private iteration).
        t0 = omp_get_wtime();
        fix.clear();
        gather(redo, fix);
        bool ok = true;
        long long nr = (long long)fix.size();
        #pragma omp parallel for schedule(dynamic, 4) reduction(&&:ok) if(nr > 1)
        for (long long i = 0; i < nr; i++) ok = recount(fix[i], k) && ok;
        o.st.t_edge += omp_get_wtime() - t0;
        if (!ok) return fall_back(k);
        moved.insert(moved.end(), fix.begin(), fix.end());
        if (nr > 0) compact();

        // Step 4.
        t0 = omp_get_wtime();
        bk.update(moved, D, k);
        o.st.t_bkt += omp_get_wtime() - t0;

        // [B2] Step 5, check 1: against k + 1, the lowest level the next
        // round can have, so hubs that could be close are recounted before
        // next() can jump past them. Check 2 left every sampled hub fine for
        // k + 1 at the start of this level, and a hub's verdict can only
        // change through new samples, so checking the hubs sampled this
        // round is exactly as strict as checking them all.
        t0 = omp_get_wtime();
        recent.clear();
        gather(touched, recent);
        ok = check(recent, k + 1, k, false);
        if (!fix.empty()) compact();
        o.st.t_edge += omp_get_wtime() - t0;
        if (!ok) return fall_back(k);
        bk.update(fix, D, k);
    }
    for (const Count& c : sampled_atoms) o.st.atom += c.n;
    o.st.imb = o.st.rounds ? imb_sum / o.st.rounds : 0;
    return core;
}
