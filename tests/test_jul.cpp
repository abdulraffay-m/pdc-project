// Tests for B1 (julienne.cpp). B1 must give exactly B0's core numbers on
// every graph, at every thread count, schedule and decomposition
// (Correctness.md). Races often show up only sometimes, so each graph is
// run under many settings. The slide example also checks the counters.

#include "tests.h"
#include "variants.h"

#include <random>
#include <string>

void test_jul() {
    // Slide example, counted by hand:
    //   round 1, k=1: the six leaves; H loses 6 (D 7 -> 1).   6 atomics
    //   round 2, k=1: H; A loses 1 (D 3 -> 2).                1 atomic
    //   round 3, k=2: A, B, C; their edges hit D == k, skipped. 0 atomics
    std::vector<std::pair<int,int>> slide = {{6, 7}, {7, 8}, {8, 9}, {9, 7}};
    for (int leaf = 0; leaf < 6; leaf++) slide.push_back({leaf, 6});
    G sl = from_edges(10, slide);
    {
        Opts o;
        std::vector<int> c = jul(sl, o);
        check(same(c, {1, 1, 1, 1, 1, 1, 1, 2, 2, 2}), "jul: slide example cores");
        check(o.st.rounds == 3, "jul: slide example takes 3 rounds");
        check(o.st.atom == 7, "jul: slide example does 7 atomics");
    }
    {
        // One thread is always perfectly balanced; four threads can't beat 1.
        Opts o1, o4;
        o4.t = 4;
        jul(sl, o1);
        jul(sl, o4);
        check(o1.st.imb == 1.0, "jul: imbalance is 1 on one thread");
        check(o4.st.imb >= 1.0 && o4.st.imb <= 4.0, "jul: imbalance in [1, t] on 4 threads");
    }

    // The hand-checked graphs from Correctness.md plus random skewed graphs.
    std::vector<std::pair<std::string, G>> gs;
    gs.push_back({"slide", sl});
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
    std::mt19937 rng(11);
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

    // Every graph at 1, 2, 4, 8 threads with each schedule and both
    // decompositions, with the defaults and with a tiny window and tiny
    // blocks (so the overflow and multi-block paths run every round).
    for (auto& [name, g] : gs) {
        std::vector<int> ref = bz(g);
        bool ok = true, ok_core = true;
        for (int t : {1, 2, 4, 8})
            for (Sch s : {ST, DY, GU})
                for (Dec d : {VTX, EDG})
                    for (int small : {0, 1}) {
                        Opts o;
                        o.t = t; o.s = s; o.d = d;
                        if (small) { o.nb = 2; o.M = 3; }
                        std::vector<int> c = jul(g, o);
                        if (!same(c, ref)) ok = false;
                        if (t == 8 && s == DY && d == VTX && !is_core(g, c)) ok_core = false;
                    }
        check(ok, "jul = B0 at all settings: " + name);
        check(ok_core, "jul passes is_core: " + name);
    }
}
