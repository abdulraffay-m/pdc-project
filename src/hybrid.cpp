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
//   - Flush, after the edge loop: each thread walks the list of hubs it
//     touched and adds each private count into the shared cnt[v] with one
//     atomic, then zeroes it. So a hub costs one atomic per thread that
//     touched it per round, not one per edge, and only the thread's own
//     counters are read. The list keeps the flush O(hubs touched), not O(H).
//   - Then the gather, clamp and re-bucket exactly as in B1.
//
// Why it is exact: addition is commutative and associative, so the sum of
// the flushed counts equals the number of atomic increments B1 would have
// done on that hub. And nobody reads a degree mid-round: the round's peel
// set is fixed by next() before the edge loop, and the new degrees are
// only used after the flush. So C1 gives B1's answer by construction.
//
// o.st.atom counts every atomic on a degree counter: the non-hub
// increments plus one per flush, so it compares directly with B1's.
//
// Why only hubs: private counters for every vertex would cost n * threads
// memory and an O(n) merge every round. Hubs are few, and they are where
// the contention is.
//
// Structure: the round loop is a copy of B1's (julienne.cpp) and must stay
// structurally identical, so B1, B2 and C1 differ only in how they count
// (a shared loop was deferred, Decision Log, 2026-11-29; a control run of
// C1 with no hubs, th = 1e9, must match B1's speed instead). Lines that
// differ from B1 are marked "C1:".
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

// C1: one status byte per vertex, read by the edge loop for every edge (B1
// reads its gone byte there). It also says "live hub", so the edge loop
// reads hid[v] only for hubs. Reading hid[v] for every edge was measured
// 1.10-1.21x slower than B1 on com-LiveJournal even with no hubs at all
// (th = 1e9; Results Log, 2026-11-30): hid is a 16 MB array there, so each
// read is a cache miss. B2 keeps all its flags in one byte for the same
// reason. A peeled hub becomes PEELED: it is never counted again.
enum : unsigned char { LIVE = 0, PEELED = 1, HUB = 2 };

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
// round (each listed once: it is added on the counter's first increment).
// The counters live in whole cache lines (Line is 64-byte aligned,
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
    std::vector<unsigned char> state(n, LIVE);        // C1: B1's gone, plus HUB
    for (int v = 0; v < n; v++) D[v] = g.deg(v);

    // C1: pick the hubs once, by original degree. tau is a multiple of the
    // average degree 2m/n, so "hub" means "o.th times busier than average"
    // on every graph. state[v] = HUB marks it; hid[v] = its hub index (read
    // only for hubs), hub[h] maps back to the vertex. Sequential: O(n),
    // once, before peeling.
    double tau = n ? o.th * (2.0 * (double)g.m / n) : 0;
    std::vector<int> hid(n, -1), hub;
    for (int v = 0; v < n; v++)
        if (g.deg(v) > tau) { hid[v] = (int)hub.size(); hub.push_back(v); state[v] = HUB; }
    int H = (int)hub.size();
    std::vector<HubLocal> hl(o.t);
    for (HubLocal& x : hl) x.line.resize((H + 15) / 16);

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
        // state[] complete before any thread reads it in the edge loop.
        #pragma omp parallel for schedule(static) if(nf > o.M)
        for (long long i = 0; i < nf; i++) {
            core[fr[i]] = k;
            state[fr[i]] = PEELED;
        }

        // Step 2. D, state and hid are only read here (written before / after
        // the loop). Normal vertices: cnt[v] is shared between threads, so
        // atomic capture, as in B1. C1: hubs: hl[tid] is private to the
        // thread, so a plain increment, no atomic. loc[tid] is private too.
        t0 = omp_get_wtime();
        imb_sum += for_edges(g, fr, o, [&](int u, int v, int tid) {
            (void)u;
            unsigned char s = state[v];
            if (s == PEELED || D[v] <= k) return;     // peeled, or already at the floor k
            if (s == HUB) {                           // C1: hub, private counter
                int h = hid[v];
                HubLocal& me = hl[tid];
                if (me.at(h)++ == 0) me.touched.push_back(h);   // first touch by this thread
                return;
            }
            int old;
            #pragma omp atomic capture
            old = cnt[v]++;
            if (old == 0) loc[tid].v.push_back(v);    // exactly one thread sees 0
        });

        // C1: flush the private hub counts into the shared counters. The edge
        // loop has ended (its implicit barrier), so every thread's counts are
        // final. Iteration t walks only thread t's touched list and adds each
        // count into cnt[v] with ONE atomic per (thread, hub), instead of one
        // per edge. Several threads can have touched the same hub, so the add
        // must be atomic; but at most o.t of them contend per hub per round,
        // where B1 has every edge into the hub contend. The first add (old ==
        // 0) records the hub as moved, exactly like a first touch in the edge
        // loop, so from here on hubs are handled like everyone else.
        // hl[t] and loc[t] are written by iteration t only (private).
        //
        // Why a flush and not a sum over threads per hub (the first version):
        // that sum read every thread's counter line for every touched hub,
        // which moved the cross-core cache traffic of the atomics into the
        // merge instead of removing it, and it needed a sequential pass to
        // list each hub once. The flush only reads a thread's own counters.
        long long nt = 0;                             // touched entries this round
        for (HubLocal& x : hl) nt += (long long)x.touched.size();
        long long flushes = 0;
        #pragma omp parallel for schedule(static) reduction(+:flushes) if(nt > o.M)
        for (int t = 0; t < o.t; t++) {
            HubLocal& me = hl[t];
            for (int h : me.touched) {
                int v = hub[h], c = me.at(h), old;
                me.at(h) = 0;                         // ready for the next round
                #pragma omp atomic capture
                { old = cnt[v]; cnt[v] += c; }
                if (old == 0) loc[t].v.push_back(v);  // exactly one flush sees 0
            }
            flushes += (long long)me.touched.size();  // one atomic each
            me.touched.clear();
        }
        o.st.atom += flushes;
        // Counted in t_edge: it is C1's cost of counting, the work that B1
        // does inside the edge loop, so t_edge stays comparable with B1.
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
        // round's decrements are in cnt[v], the hubs' included: this runs
        // after the flush, which is what makes the clamp correct
        // (Correctness.md, trap 2).
        long long nm = (long long)moved.size(), atoms = 0;
        #pragma omp parallel for schedule(static) reduction(+:atoms) if(nm > o.M)
        for (long long i = 0; i < nm; i++) {
            int v = moved[i];
            if (state[v] != HUB) atoms += cnt[v];     // C1: a hub's atomics were counted as flushes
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
