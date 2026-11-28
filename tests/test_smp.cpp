// Tests for B2 (sample.cpp). B2 must give exactly B0's core numbers on
// every graph, at every thread count, schedule and decomposition
// (Correctness.md), the same grid test_jul uses for B1.

#include "tests.h"
#include "rmat.h"
#include "variants.h"

#include <random>
#include <string>

// Test hook in sample.cpp (not part of Interfaces.md): how many times smp()
// detected a sampling error and returned B1's answer instead.
int smp_fallbacks();

static G rmat_graph(int scale, std::uint64_t seed) {
    std::vector<std::pair<int,int>> e;
    rmat(scale, 16LL << scale, 0.57, 0.19, 0.19, seed, [&](int u, int v) { e.push_back({u, v}); });
    return from_edges(1 << scale, e);
}

// Tests of the sampling itself. th = 2 makes many vertices hubs, so the
// sampling path really runs (at the default th = 16 the small test graphs
// have almost no hubs). Static schedule, so every run is reproducible.
static void test_smp_sampling() {
    // A hub loses all its neighbours in one round: its recount finds 0 live
    // neighbours at level 1. That is the clamp (core 1), not an error.
    {
        std::vector<std::pair<int,int>> star;
        for (int v = 1; v <= 100000; v++) star.push_back({0, v});
        G g = from_edges(100001, star);
        Opts o;
        o.th = 2;
        int before = smp_fallbacks();
        check(same(smp(g, o), bz(g)), "smp sampling: star = B0");
        check(o.st.atom < 10000, "smp sampling: star needs far fewer than B1's 100000 atomics");
        check(smp_fallbacks() == before, "smp sampling: star needs no fallback");
    }

    // Sampling saves atomics on a skewed graph, and stays exact.
    {
        G g = rmat_graph(14, 1);
        Opts os, oj;
        os.th = oj.th = 2;
        os.t = oj.t = 4;
        int before = smp_fallbacks();
        check(same(smp(g, os), bz(g)), "smp sampling: R-MAT 14 = B0");
        jul(g, oj);
        check(os.st.atom < oj.st.atom, "smp sampling: R-MAT 14 uses fewer atomics than B1");
        check(smp_fallbacks() == before, "smp sampling: R-MAT 14 needs no fallback");
    }

    // A level jump lands exactly on sampled hubs: the path (vertices 200..9999)
    // is peeled at level 1, then next() jumps straight to level 199, where the
    // K_200 vertices (sampled, degree frozen at 199) are the frontier.
    {
        std::vector<std::pair<int,int>> e;
        for (int u = 0; u < 200; u++)
            for (int v = u + 1; v < 200; v++) e.push_back({u, v});
        for (int v = 200; v + 1 < 10000; v++) e.push_back({v, v + 1});
        G g = from_edges(10000, e);
        std::vector<int> ref = bz(g);
        for (int t : {1, 4}) {
            Opts o;
            o.th = 2;
            o.t = t;
            int before = smp_fallbacks();
            check(same(smp(g, o), ref), "smp sampling: K200 + path = B0, t=" + std::to_string(t));
            check(smp_fallbacks() == before, "smp sampling: K200 + path needs no fallback, t=" + std::to_string(t));
        }
    }

    // A level jump lands exactly on a sampled hub's frozen degree while its
    // true degree is lower, so the hub is in the frontier. Check 2 detects
    // it before the round; without check 2, check 1 would recount the
    // already-peeled hub at the end of the round and detect it there, so
    // this test checks the outcome (exact, one fallback), not which check.
    // Hub h (vertex 0) is joined to 350 vertices of a K_401 (1..401) and to
    // 50 leaves (402..451), so D(h) = 400; at th = 1 it is sampled (mu = 74,
    // rate ~ 0.21). At level 1 the leaves go: h gets ~10 samples, below
    // check 1's bar of ~20, so its degree stays frozen at 400. next() then
    // jumps to level 400: the 51 clique vertices not adjacent to h, and h
    // itself (true degree 350). Check 2 must detect it (one fallback), and
    // the answer must still be exact.
    {
        std::vector<std::pair<int,int>> e;
        for (int u = 1; u <= 401; u++)
            for (int v = u + 1; v <= 401; v++) e.push_back({u, v});
        for (int v = 1; v <= 350; v++) e.push_back({0, v});
        for (int v = 402; v <= 451; v++) e.push_back({0, v});
        G g = from_edges(452, e);
        Opts o;
        o.th = 1;
        int before = smp_fallbacks();
        check(same(smp(g, o), bz(g)), "smp sampling: jump onto a hub's frozen degree = B0");
        check(smp_fallbacks() == before + 1, "smp sampling: check 2 detects the hub in the frontier (one fallback)");
    }

    // 100 seeds: always exact, and the checks keep fallbacks away.
    {
        G g = rmat_graph(12, 1);
        std::vector<int> ref = bz(g);
        int before = smp_fallbacks();
        bool ok = true;
        for (unsigned seed = 1; seed <= 100; seed++) {
            Opts o;
            o.th = 2;
            o.t = 4;
            o.seed = seed;
            ok &= same(smp(g, o), ref);
        }
        check(ok, "smp sampling: 100 seeds on R-MAT 12 = B0");
        check(smp_fallbacks() == before, "smp sampling: 100 seeds need no fallback");

        // Extreme parameters: tiny mu, large r, every vertex a hub candidate.
        // Recounts and maybe fallbacks happen all the time; still exact.
        Opts o;
        o.th = 1;
        o.c = 0.05;
        o.r = 0.5;
        check(same(smp(g, o), ref), "smp sampling: extreme parameters = B0");
    }

    // Nothing qualifies at the default threshold: B2 must be B1 exactly.
    {
        G g = from_edges(5, {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {3, 4}});
        Opts os, oj;
        smp(g, os);
        jul(g, oj);
        check(os.st.atom == oj.st.atom, "smp sampling: nothing sampled, same atomics as B1");
    }
}

void test_smp() {
    test_smp_sampling();

    // Slide example: no vertex is a hub at the default threshold, so B2
    // does exactly what B1 does (3 rounds, 7 atomics; see test_jul).
    std::vector<std::pair<int,int>> slide = {{6, 7}, {7, 8}, {8, 9}, {9, 7}};
    for (int leaf = 0; leaf < 6; leaf++) slide.push_back({leaf, 6});
    G sl = from_edges(10, slide);
    {
        Opts o;
        std::vector<int> c = smp(sl, o);
        check(same(c, {1, 1, 1, 1, 1, 1, 1, 2, 2, 2}), "smp: slide example cores");
        check(o.st.rounds == 3, "smp: slide example takes 3 rounds");
        check(o.st.atom == 7, "smp: slide example does 7 atomics");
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
    int fallbacks_before_grid = smp_fallbacks();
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
                        std::vector<int> c = smp(g, o);
                        if (!same(c, ref)) ok = false;
                        if (t == 8 && s == DY && d == VTX && !is_core(g, c)) ok_core = false;
                    }
        check(ok, "smp = B0 at all settings: " + name);
        check(ok_core, "smp passes is_core: " + name);
    }
    // Default parameters on every schedule (dynamic and guided included):
    // the checks should keep sampling from ever needing the fallback.
    check(smp_fallbacks() == fallbacks_before_grid, "smp: no fallback anywhere in the 48-setting grid");
}
