// Tests for split.h. for_edges must call f exactly once for every edge u→v
// with u in the frontier, whatever the thread count, schedule or
// decomposition, and must pass a thread id in 0..t-1. It also returns
// the round's imbalance (max / mean edges per thread). If it skipped or
// repeated an edge, every variant built on it would get wrong degrees.

#include "tests.h"
#include "split.h"

#include <atomic>
#include <string>

// Runs for_edges on frontier fr and checks the visit counts. hits[v] counts
// how often v was reached as a target; it must equal the number of
// frontier neighbours v has. Atomic because threads hit the same v at once.
static void expect_all_once(const G& g, const std::vector<int>& fr, Opts o,
                            const std::string& name) {
    std::vector<std::atomic<int>> hits(g.n);
    for (auto& h : hits) h = 0;
    std::atomic<long long> calls{0};
    std::atomic<bool> bad_tid{false};

    for_edges(g, fr, o, [&](int u, int v, int tid) {
        (void)u;
        hits[v]++;
        calls++;
        if (tid < 0 || tid >= o.t) bad_tid = true;
    });

    std::vector<int> in_fr(g.n, 0);
    for (int u : fr) in_fr[u] = 1;
    long long want_calls = 0;
    bool counts_ok = true;
    for (int v = 0; v < g.n; v++) {
        int want = 0;
        for (long long j = g.off[v]; j < g.off[v + 1]; j++) want += in_fr[g.adj[j]];
        want_calls += want;
        if (hits[v] != want) counts_ok = false;
    }
    std::string tag = "for_edges: " + name + " t=" + std::to_string(o.t) +
                      " s=" + std::to_string(o.s) + " d=" + std::to_string(o.d);
    check(counts_ok, tag + " reaches every target the right number of times");
    check(calls == want_calls, tag + " makes one call per edge");
    check(!bad_tid, tag + " passes a thread id in 0..t-1");
}

void test_split() {
    // Star: hub 0 with 1000 leaves. Frontier = all leaves, so the hub is
    // hit 1000 times from many threads at once.
    std::vector<std::pair<int,int>> star;
    for (int v = 1; v <= 1000; v++) star.push_back({0, v});
    G s = from_edges(1001, star);
    std::vector<int> leaves;
    for (int v = 1; v <= 1000; v++) leaves.push_back(v);

    // Slide example, frontier = the six leaves plus A.
    std::vector<std::pair<int,int>> slide = {{6, 7}, {7, 8}, {8, 9}, {9, 7}};
    for (int leaf = 0; leaf < 6; leaf++) slide.push_back({leaf, 6});
    G sl = from_edges(10, slide);

    // Frontier with zero-degree vertices between the real ones: the edge
    // split must step over them without losing or repeating an edge.
    G iso = from_edges(8, {{1, 2}, {1, 3}, {1, 4}, {5, 6}});
    std::vector<int> iso_fr = {0, 1, 7, 5, 0, 7};    // 0 and 7 are isolated

    for (int t : {1, 2, 4, 8})
        for (Sch sc : {ST, DY, GU})
            for (Dec d : {VTX, EDG}) {
                Opts o;
                o.t = t; o.s = sc; o.d = d;
                expect_all_once(s, leaves, o, "star leaves");
                expect_all_once(s, {0}, o, "star hub only");
                expect_all_once(sl, {0, 1, 2, 3, 4, 5, 7}, o, "slide");
                expect_all_once(sl, {}, o, "empty frontier");
                expect_all_once(iso, iso_fr, o, "isolated in frontier");
            }

    // Imbalance, the example from the S study page: the hub alone in the
    // frontier. By vertex one thread walks all 1000 edges, so max/mean = t.
    // By edge with a static schedule the 1000 edges are split evenly.
    for (int t : {2, 4, 8}) {
        Opts o;
        o.t = t;
        o.d = VTX;
        double iv = for_edges(s, {0}, o, [](int, int, int) {});
        check(iv == t, "for_edges: hub by vertex has imbalance t=" + std::to_string(t));
        o.d = EDG;
        double ie = for_edges(s, {0}, o, [](int, int, int) {});
        check(ie < 1.05, "for_edges: hub by edge is balanced t=" + std::to_string(t));
    }
    {
        Opts o;
        o.t = 4;
        check(for_edges(s, {}, o, [](int, int, int) {}) == 1.0,
              "for_edges: empty frontier reports imbalance 1");
    }
}
