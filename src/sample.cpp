// B2: simplified sampling baseline (task T4). The sampling idea is from
// Liu, Dong, Gu and Sun, "Parallel k-Core Decomposition: Theory and
// Practice", SIGMOD 2025, Sec. 4.1 (Alg. 4 and 5); this OpenMP code and its
// adaptation to Julienne-style buckets are ours. Design and exactness
// argument: vault/03 Design/B2 Sampling Baseline.md.
//
// The round loop is a copy of B1's (julienne.cpp) and is kept structurally
// identical, so B1 and B2 differ only in how a hub's lost neighbours are
// counted. That keeps the B1 / B2 / C1 comparison fair until the three share
// one loop (Decision Log, 2026-11-28).
//
// One round (as B1):
//   1. next() hands out every vertex whose current degree is the lowest
//      level k. They are peeled together: core[u] = k.
//   2. Edge loop (for_edges): for every peeled u and live neighbour v,
//      count one lost neighbour in cnt[v] with an atomic increment. The
//      first thread to touch v also records it as "moved".
//   3. For each moved v: D[v] = max(D[v] - cnt[v], k) (the clamp), cnt = 0.
//   4. update() re-files the moved vertices.

#include "bkt.h"
#include "split.h"
#include "variants.h"

#include <omp.h>

#include <algorithm>

namespace {   // local to this file: julienne.cpp has its own Buf

// A per-thread list padded to its own cache line. Plain vector<vector<int>>
// would put the size fields of neighbouring threads' lists in one cache
// line, and every push_back would bounce it between cores (false sharing).
struct alignas(64) Buf {
    std::vector<int> v;
};

}   // namespace
std::vector<int> smp(const G& g, Opts& o) {
    omp_set_num_threads(o.t);                         // Bkt's loops use the default team
    o.st = Stats();
    int n = g.n;

    std::vector<int> D(n), core(n, 0), cnt(n, 0);
    std::vector<unsigned char> gone(n, 0);
    for (int v = 0; v < n; v++) D[v] = g.deg(v);

    double t0 = omp_get_wtime();
    Bkt bk(n, D, o.nb, o.M);
    o.st.t_bkt += omp_get_wtime() - t0;

    std::vector<Buf> loc(o.t);
    std::vector<int> moved;
    double imb_sum = 0;                               // per-round imbalance, averaged at the end

    while (true) {
        t0 = omp_get_wtime();
        auto [k, fr] = bk.next();
        o.st.t_bkt += omp_get_wtime() - t0;
        if (k < 0) break;
        o.st.rounds++;
        long long nf = (long long)fr.size();

        // Peel the frontier. Each u is written by one iteration only
        // (private), and the implicit barrier at the end of the loop makes
        // gone[] complete before any thread reads it in the edge loop.
        #pragma omp parallel for schedule(static) if(nf > o.M)
        for (long long i = 0; i < nf; i++) {
            core[fr[i]] = k;
            gone[fr[i]] = 1;
        }

        // Step 2. D and gone are only read here (written before / after the
        // loop). cnt[v] is shared between threads: atomic capture. loc[tid]
        // is private to the thread.
        t0 = omp_get_wtime();
        imb_sum += for_edges(g, fr, o, [&](int u, int v, int tid) {
            (void)u;
            if (gone[v] || D[v] <= k) return;         // peeled, or already at the floor k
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

        // Step 4.
        bk.update(moved, D, k);
        o.st.t_bkt += omp_get_wtime() - t0;
    }
    o.st.imb = o.st.rounds ? imb_sum / o.st.rounds : 0;
    return core;
}
