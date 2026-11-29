// Tests for C1 (hybrid.cpp). C1 must give exactly B0's core numbers on
// every graph, at every thread count, schedule and decomposition
// (Correctness.md), the same grid test_jul uses for B1. On top of that it
// is run at three hub thresholds, because th decides which path a vertex
// takes:
//   th = 16    the default: few hubs on the small test graphs
//   th = 1     every vertex above average degree is a hub
//   th = 0.01  almost every vertex is a hub, so nearly every count goes
//              through the private counters and the merge
// The counter tests check the point of C1 directly: a hub costs one atomic
// per thread that touched it per round (the flush) instead of one per edge,
// so C1 never does more atomics than B1, and exactly as many when there are
// no hubs.

#include "tests.h"
#include "rmat.h"
#include "variants.h"

#include <random>
#include <string>

static G rmat_graph(int scale, std::uint64_t seed) {
    std::vector<std::pair<int,int>> e;
    rmat(scale, 16LL << scale, 0.57, 0.19, 0.19, seed, [&](int u, int v) { e.push_back({u, v}); });
    return from_edges(1 << scale, e);
}

// Atomics counted by hand on the slide example: leaves L1..L6 = 0..5 hang
// off H = 6, and H joins the triangle A, B, C = 7, 8, 9. n = 10, m = 10, so
// the average degree is 2 and tau = 2 * th. Degrees: H 7, A 3, B and C 2,
// leaves 1. B1's rounds (test_jul): H loses 6, then A loses 1, then 0.
static void test_hyb_counts() {
    std::vector<std::pair<int,int>> slide = {{6, 7}, {7, 8}, {8, 9}, {9, 7}};
    for (int leaf = 0; leaf < 6; leaf++) slide.push_back({leaf, 6});
    G sl = from_edges(10, slide);
    const std::vector<int> want = {1, 1, 1, 1, 1, 1, 1, 2, 2, 2};

    // On one thread each hub is flushed once per round it is hit.
    struct Case { double th; long long atom; const char* why; };
    const Case cases[] = {
        {16, 7, "tau 32, no hubs: same 7 atomics as B1"},
        {2,  2, "tau 4, H is a hub: H's 6 become 1 flush, plus A's 1 atomic"},
        {1,  2, "tau 2, H and A are hubs: 1 flush each"},
    };
    for (const Case& c : cases) {
        Opts o;
        o.th = c.th;
        std::vector<int> core = hyb(sl, o);
        std::string at = " (th=" + std::to_string(c.th) + ")";
        check(same(core, want), "hyb: slide example cores" + at);
        check(o.st.rounds == 3, "hyb: slide example takes 3 rounds" + at);
        check(o.st.atom == c.atom, std::string("hyb: slide ") + c.why + at);

        // On 4 threads a hub hit by several threads gets one flush from
        // each, so the count can only grow, never past B1's 7.
        Opts o4;
        o4.t = 4; o4.th = c.th;
        check(same(hyb(sl, o4), want), "hyb: slide example cores, 4 threads" + at);
        check(o4.st.atom >= c.atom && o4.st.atom <= 7,
              "hyb: slide atomics on 4 threads between 1-thread count and B1's 7" + at);
    }

    // Star: every leaf's edge hits the centre, the hub case C1 is for. At
    // the default th the centre (degree 1e5, average ~2) is a hub, so the
    // round's 1e5 decrements become one flush per thread that touched it:
    // 1 to 8 atomics, where B1 does 1e5. Edge decomposition spreads the
    // leaves over all threads, so several flushes hit the same counter and
    // must add up.
    {
        std::vector<std::pair<int,int>> star;
        for (int v = 1; v <= 100000; v++) star.push_back({0, v});
        G st = from_edges(100001, star);
        for (Dec d : {VTX, EDG}) {
            Opts o;
            o.t = 8; o.d = d;
            std::vector<int> core = hyb(st, o);
            check(same(core, std::vector<int>(100001, 1)), "hyb: star cores all 1");
            check(o.st.atom >= 1 && o.st.atom <= 8, "hyb: star centre is a hub, 1 to 8 flushes");
        }
    }

    // Against B1 on a skewed R-MAT graph: the same rounds (the peel order
    // by level is fixed), never more atomics, and exactly B1's atomics when
    // th is so high that nothing is a hub. Imbalance is not compared
    // exactly: with several threads it depends on the order of vertices in
    // each frontier, which depends on thread timing, so even B1 run twice
    // differs in the third decimal. It must be 1 on one thread and within
    // [1, t] otherwise.
    G rm = rmat_graph(12, 7);
    for (int t : {1, 4}) {
        Opts oj;
        oj.t = t;
        std::vector<int> cj = jul(rm, oj);
        for (double th : {1e9, 16.0, 1.0}) {
            Opts oh;
            oh.t = t; oh.th = th;
            std::vector<int> ch = hyb(rm, oh);
            std::string at = " (th=" + std::to_string(th) + " t=" + std::to_string(t) + ")";
            check(same(ch, cj), "hyb = jul on R-MAT 12" + at);
            check(oh.st.rounds == oj.st.rounds, "hyb: same rounds as jul" + at);
            check(t == 1 ? oh.st.imb == 1.0 : oh.st.imb >= 1.0 && oh.st.imb <= t,
                  "hyb: imbalance is 1 on one thread, in [1, t] otherwise" + at);
            if (th == 1e9) check(oh.st.atom == oj.st.atom, "hyb: no hubs, same atomics as jul" + at);
            else           check(oh.st.atom < oj.st.atom, "hyb: hubs cut atomics below jul" + at);
        }
    }
}

void test_hyb() {
    test_hyb_counts();

    // The hand-checked graphs from Correctness.md plus random skewed graphs
    // (the same list test_jul uses).
    std::vector<std::pair<std::string, G>> gs;
    {
        std::vector<std::pair<int,int>> slide = {{6, 7}, {7, 8}, {8, 9}, {9, 7}};
        for (int leaf = 0; leaf < 6; leaf++) slide.push_back({leaf, 6});
        gs.push_back({"slide", from_edges(10, slide)});
    }
    gs.push_back({"proposal", from_edges(5, {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {3, 4}})});
    gs.push_back({"4-cycle+pendant", from_edges(5, {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 0}})});
    {
        std::vector<std::pair<int,int>> k5, path, star;
        for (int u = 0; u < 5; u++)
            for (int v = u + 1; v < 5; v++) k5.push_back({u, v});
        for (int v = 0; v + 1 < 10; v++) path.push_back({v, v + 1});
        for (int v = 1; v <= 100000; v++) star.push_back({0, v});
        gs.push_back({"K5", from_edges(5, k5)});
        gs.push_back({"path 10", from_edges(10, path)});
        gs.push_back({"star 1e5", from_edges(100001, star)});
    }
    gs.push_back({"isolated", from_edges(1, {})});
    gs.push_back({"triangle+isolated", from_edges(4, {{0, 1}, {1, 2}, {2, 0}})});
    gs.push_back({"empty", from_edges(0, {})});
    std::mt19937 rng(23);
    for (int t = 0; t < 15; t++) {
        int n = 100 + (int)(rng() % 3000);
        int m = (int)(rng() % (10 * n));
        std::vector<std::pair<int,int>> e;
        for (int i = 0; i < m; i++) {
            double a = (double)rng() / rng.max(), c = (double)rng() / rng.max();
            e.push_back({(int)(a * a * a * n) % n, (int)(c * n) % n});   // a few big hubs
        }
        gs.push_back({"random " + std::to_string(t), from_edges(n, e)});
    }
    gs.push_back({"R-MAT 12", rmat_graph(12, 3)});

    // Every graph at 1, 2, 4, 8 threads with each schedule, both
    // decompositions, the default and a tiny bucket window (so the overflow
    // and multi-block paths run every round), and the three thresholds.
    for (auto& [name, g] : gs) {
        std::vector<int> ref = bz(g);
        bool ok = true, ok_core = true;
        for (double th : {16.0, 1.0, 0.01})
            for (int t : {1, 2, 4, 8})
                for (Sch s : {ST, DY, GU})
                    for (Dec d : {VTX, EDG})
                        for (int small : {0, 1}) {
                            Opts o;
                            o.t = t; o.s = s; o.d = d; o.th = th;
                            if (small) { o.nb = 2; o.M = 3; }
                            std::vector<int> c = hyb(g, o);
                            if (!same(c, ref)) ok = false;
                            if (t == 8 && s == DY && d == EDG && !is_core(g, c)) ok_core = false;
                        }
        check(ok, "hyb = B0 at all settings and thresholds: " + name);
        check(ok_core, "hyb passes is_core: " + name);
    }
}
