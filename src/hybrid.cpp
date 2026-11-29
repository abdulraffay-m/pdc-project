// C1: degree-aware hybrid hub update (task T5). Our contribution; design
// in vault/03 Design/C1 Hybrid Update.md.
//
// The problem it attacks: in B1 every removed edge does one atomic
// increment on its target's counter. When thousands of peeled vertices
// share one neighbour (a hub), every thread increments that same counter,
// so they queue on it and its cache line bounces between cores.
//
// The idea: hubs get thread-private counters, everyone else keeps B1's
// shared atomic counter.
//   - Before peeling, every vertex with deg(v) > tau = o.th * (2m / n) is
//     a hub and gets an index hid[v] in 0..H-1. At most 2m / tau of them.
//   - Edge loop: a non-hub target does B1's atomic increment. A hub target
//     does loc[tid].at(hid) += 1, a plain write to this thread's own
//     counter, so there is no atomic and no shared cache line.
//   - Merge, after the edge loop: for every hub any thread touched,
//     cnt[v] = sum of the threads' private counts, which are then zeroed.
//     Each thread keeps a list of the hubs it touched, so the merge costs
//     O(hubs touched) per round, not O(H).
//   - Then the clamp and re-bucket exactly as in B1.
//
// Why it is exact: addition is commutative and associative, so the sum of
// the private counts equals the number of atomic increments B1 would have
// done on that hub. And nobody reads a degree mid-round: the round's peel
// set is fixed by next() before the edge loop, and the new degrees are
// only used after the merge. So C1 gives B1's answer by construction.
//
// Why only hubs: private counters for every vertex would cost n * threads
// memory and an O(n) merge every round. Hubs are few, and they are where
// the contention is.
//
// Structure: the round loop is a copy of B1's (julienne.cpp) and must stay
// structurally identical, so B1, B2 and C1 differ only in how they count
// (Decision Log, 2026-11-28: the shared loop gets extracted later). Lines
// that differ from B1 are marked "C1:".
//
// Related work: Julienne's own k-core already counts without atomics, for
// every vertex, with a histogram; paper #36 reduces hub contention by
// sampling. C1 is the exact, degree-aware middle ground: private counts
// for hubs only, plain atomics for the rest (see Paper 36 - Liu et al 2025).

#include "bkt.h"
#include "split.h"
#include "variants.h"

#include <omp.h>

#include <algorithm>

namespace {   // local to this file: julienne.cpp and sample.cpp have their own Buf

// A per-thread list padded to its own cache line (as in B1). Plain
// vector<vector<int>> would put the size fields of neighbouring threads'
// lists in one cache line, and every push_back would bounce it between
// cores (false sharing).
struct alignas(64) Buf {
    std::vector<int> v;
};

// C1: 16 hub counters, exactly one 64-byte cache line.
struct alignas(64) Line {
    int c[16] = {};
};

// C1: one thread's private hub counters, plus the hubs it touched this
// round. The counters live in whole cache lines (Line is 64-byte aligned,
// and C++17's vector allocates over-aligned types on their alignment), so
// a thread's array starts and ends on a line boundary and never shares a
// line with another thread's array: no false sharing between threads.
struct alignas(64) HubLocal {
    std::vector<Line> line;               // counter for hub h is at(h)
    std::vector<int> touched;             // hub ids with a non-zero counter
    int& at(int h) { return line[h >> 4].c[h & 15]; }
};

}   // namespace

std::vector<int> hyb(const G& g, Opts& o) {
    omp_set_num_threads(o.t);                         // Bkt's loops use the default team
    o.st = Stats();
    int n = g.n;

    std::vector<int> D(n), core(n, 0), cnt(n, 0);
    std::vector<unsigned char> gone(n, 0);
    for (int v = 0; v < n; v++) D[v] = g.deg(v);

    // C1: pick the hubs once, by original degree. tau is a multiple of the
    // average degree 2m/n, so "hub" means "o.th times busier than average"
    // on every graph. hid[v] = hub index, or -1 for a normal vertex; hub[h]
    // maps back to the vertex. Sequential: O(n), once, before peeling.
    double tau = n ? o.th * (2.0 * (double)g.m / n) : 0;
    std::vector<int> hid(n, -1), hub;
    for (int v = 0; v < n; v++)
        if (g.deg(v) > tau) { hid[v] = (int)hub.size(); hub.push_back(v); }
    int H = (int)hub.size();
    std::vector<HubLocal> hl(o.t);
    for (HubLocal& x : hl) x.line.resize((H + 15) / 16);
    std::vector<unsigned char> seen(H, 0);            // merge: hub already listed this round
    std::vector<int> hubs_hit;                        // merge: distinct hubs touched this round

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

        // Step 2. D, gone and hid are only read here (written before / after
        // the loop). Normal vertices: cnt[v] is shared between threads, so
        // atomic capture, as in B1. C1: hubs: hl[tid] is private to the
        // thread, so a plain increment, no atomic. loc[tid] is private too.
        t0 = omp_get_wtime();
        imb_sum += for_edges(g, fr, o, [&](int u, int v, int tid) {
            (void)u;
            if (gone[v] || D[v] <= k) return;         // peeled, or already at the floor k
            int h = hid[v];
            if (h >= 0) {                             // C1: hub, private counter
                HubLocal& me = hl[tid];
                if (me.at(h)++ == 0) me.touched.push_back(h);   // first touch by this thread
                return;
            }
            int old;
            #pragma omp atomic capture
            old = cnt[v]++;
            if (old == 0) loc[tid].v.push_back(v);    // exactly one thread sees 0
        });

        // C1: merge the private hub counts. The edge loop has ended (its
        // implicit barrier), so every thread's counters are final and may be
        // read by any thread.
        //   a) Distinct hubs touched by any thread. Sequential: a hub touched
        //      by several threads must be listed once, and seen[] dedupes
        //      it without atomics. O(sum of touched lists) <= threads * H.
        hubs_hit.clear();
        for (HubLocal& x : hl) {
            for (int h : x.touched)
                if (!seen[h]) { seen[h] = 1; hubs_hit.push_back(h); }
            x.touched.clear();
        }
        //   b) Parallel over those hubs: cnt[v] = sum over threads, then zero
        //      the counters for the next round. Each hub is one iteration,
        //      so cnt[v], seen[h] and every thread's slot h are written by
        //      that iteration only (private). cnt[v] of a hub was never
        //      touched by an atomic, so it is 0 before this.
        long long nh = (long long)hubs_hit.size();
        #pragma omp parallel for schedule(static) if(nh > o.M)
        for (long long i = 0; i < nh; i++) {
            int h = hubs_hit[i], s = 0;
            for (HubLocal& x : hl) { s += x.at(h); x.at(h) = 0; }
            cnt[hub[h]] = s;
            seen[h] = 0;
        }
        // Counted in t_edge: it is C1's cost of counting, the work that B1
        // does inside the edge loop, so t_edge stays comparable with B1.
        o.st.t_edge += omp_get_wtime() - t0;

        // Gather the per-thread lists into one. Offsets by a prefix sum over
        // threads, then each thread copies its own list into its own range.
        // C1: the touched hubs go after them (they were never in loc).
        t0 = omp_get_wtime();
        std::vector<long long> at(o.t + 1, 0);
        for (int t = 0; t < o.t; t++) at[t + 1] = at[t] + (long long)loc[t].v.size();
        moved.resize(at[o.t] + nh);
        #pragma omp parallel for schedule(static) if(at[o.t] > o.M)
        for (int t = 0; t < o.t; t++) {
            std::copy(loc[t].v.begin(), loc[t].v.end(), moved.begin() + at[t]);
            loc[t].v.clear();
        }
        for (long long i = 0; i < nh; i++) moved[at[o.t] + i] = hub[hubs_hit[i]];

        // Step 3, the clamp. Each v appears once in moved (a hub is never in
        // loc, and hubs_hit is deduped), so D[v] and cnt[v] are written by
        // one iteration only (private). All of the round's decrements are in
        // cnt[v], the hubs' included: this runs after the merge, which is
        // what makes the clamp correct (Correctness.md, trap 2).
        long long nm = (long long)moved.size(), atoms = 0;
        #pragma omp parallel for schedule(static) reduction(+:atoms) if(nm > o.M)
        for (long long i = 0; i < nm; i++) {
            int v = moved[i];
            if (hid[v] < 0) atoms += cnt[v];          // C1: only non-hubs did atomics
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
