// B1: Julienne-style parallel k-core peeling (task T3). The algorithm is
// from Julienne (Dhulipala, Blelloch, Shun, SPAA 2017, Sec. 5, k-core);
// this OpenMP code is ours. It is the baseline that B2 and C1 improve on.
//
// One round:
//   1. next() hands out every vertex whose current degree is the lowest
//      level k. They are peeled together: core[u] = k.
//   2. Edge loop (for_edges): for every peeled u and live neighbour v,
//      count one lost neighbour in cnt[v] with an atomic increment. The
//      first thread to touch v also records it as "moved".
//   3. For each moved v: D[v] = max(D[v] - cnt[v], k) (the clamp), cnt = 0.
//   4. update() re-files the moved vertices.
// Rounds repeat at the same k until no vertex is left at level k, then k
// rises. Work O(n + m), depth O(ρ log n) (Julienne, Theorem 5.1).
//
// The atomic in step 2 is the hub problem C1 attacks: when thousands of
// peeled vertices share one neighbour, every thread increments the same
// counter and they queue on it.
//
// Difference from Julienne: Julienne's k-core collects each round's
// decrements in a list and counts them with a histogram, so it needs no
// atomics at all. B1 keeps Julienne's bucket structure but counts with
// one atomic per edge, the simpler and common OpenMP way (Decision Log,
// 2026-11-28). So B1 is "Julienne-style", not a copy of Julienne.

#include "bkt.h"
#include "split.h"
#include "variants.h"

#include <omp.h>

#include <algorithm>

// A per-thread list padded to its own cache line. Plain vector<vector<int>>
// would put the size fields of neighbouring threads' lists in one cache
// line, and every push_back would bounce it between cores (false sharing).
struct alignas(64) Buf {
    std::vector<int> v;
};

std::vector<int> jul(const G& g, Opts& o) {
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
