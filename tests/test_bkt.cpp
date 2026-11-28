// Tests for the bucket structure (bkt.cpp). The small cases check each
// trick on its own with hand-worked answers. The last part runs a full
// peel through Bkt and compares it with B0, with a tiny window and tiny
// blocks so the overflow slide and the multi-block histograms run many
// times, at 1, 2, 4 and 8 threads.

#include "tests.h"
#include "bkt.h"

#include <omp.h>

#include <algorithm>
#include <random>
#include <string>

// Sorted copy, because next() returns a bucket's vertices in no fixed order.
static std::vector<int> srt(std::vector<int> v) {
    std::sort(v.begin(), v.end());
    return v;
}

// Checks that next() returns exactly (k, ids).
static void expect_next(Bkt& bk, int k, const std::vector<int>& ids, const std::string& what) {
    auto [gk, gids] = bk.next();
    check(gk == k && srt(gids) == srt(ids), "bkt: " + what);
}

// A sequential peel driven by Bkt: the same steps B1 does, minus the
// parallel edge loop. If Bkt is right, this gives B0's answer.
static std::vector<int> peel(const G& g, int nb, int M) {
    std::vector<int> D(g.n), core(g.n, 0);
    for (int v = 0; v < g.n; v++) D[v] = g.deg(v);
    std::vector<unsigned char> gone(g.n, 0), mark(g.n, 0);
    Bkt bk(g.n, D, nb, M);
    while (true) {
        auto [k, fr] = bk.next();
        if (k < 0) break;
        for (int u : fr) { core[u] = k; gone[u] = 1; }
        std::vector<int> moved;
        for (int u : fr)
            for (long long j = g.off[u]; j < g.off[u + 1]; j++) {
                int v = g.adj[j];
                if (gone[v] || D[v] <= k) continue;   // clamp: never below k
                D[v]--;
                if (!mark[v]) { mark[v] = 1; moved.push_back(v); }
            }
        for (int v : moved) mark[v] = 0;
        bk.update(moved, D, k);
    }
    return core;
}

void test_bkt() {
    // Basic order: buckets come out lowest level first; degree 0 is level 0.
    {
        std::vector<int> D = {2, 0, 1, 1, 3};
        Bkt bk(5, D, 128, 2048);
        expect_next(bk, 0, {1}, "level 0 first");
        expect_next(bk, 1, {2, 3}, "then level 1");
        expect_next(bk, 2, {0}, "then level 2");
        expect_next(bk, 3, {4}, "then level 3");
        expect_next(bk, -1, {}, "then empty");
        expect_next(bk, -1, {}, "stays empty");
    }

    // Trick 1, the worked example from understanding.md: v=1 starts at 5,
    // drops to 3 and then 2. Old copies in buckets 5 and 3 are stale.
    {
        std::vector<int> D = {1, 5, 5};
        Bkt bk(3, D, 128, 2048);
        expect_next(bk, 1, {0}, "lazy: level 1");
        D[1] = 3; bk.update({1}, D, 1);
        D[1] = 2; bk.update({1}, D, 1);
        expect_next(bk, 2, {1}, "lazy: newest copy is the valid one");
        expect_next(bk, 5, {2}, "lazy: stale copies at 3 and 5 skipped");
        expect_next(bk, -1, {}, "lazy: then empty");
    }

    // Duplicates in one update, and a vertex re-inserted at the current
    // level (the clamp case): returned once, at level k again.
    {
        std::vector<int> D = {2, 4, 4};
        Bkt bk(3, D, 128, 2048);
        expect_next(bk, 2, {0}, "clamp: level 2");
        D[1] = 2; bk.update({1, 1, 1}, D, 2);
        expect_next(bk, 2, {1}, "clamp: same level again, duplicate returned once");
        expect_next(bk, 4, {2}, "clamp: then level 4");
    }

    // Trick 2 with nb = 4: 6 and 9 wait in overflow until the window slides.
    // e=4 is lowered from 9 to 7 while still in overflow.
    {
        std::vector<int> D = {1, 2, 3, 6, 9};
        Bkt bk(5, D, 4, 2048);
        expect_next(bk, 1, {0}, "window: level 1");
        expect_next(bk, 2, {1}, "window: level 2");
        D[4] = 7; bk.update({4}, D, 2);
        expect_next(bk, 3, {2}, "window: level 3");
        expect_next(bk, 6, {3}, "window: slid to 6");
        expect_next(bk, 7, {4}, "window: lowered overflow vertex at 7");
        expect_next(bk, -1, {}, "window: then empty");
    }

    // Trick 3 with M = 3: 10 vertices, 4 blocks, writes into shared buckets.
    {
        std::vector<int> D = {3, 4, 3, 9, 4, 3, 3, 4, 9, 3};
        Bkt bk(10, D, 4, 3);
        expect_next(bk, 3, {0, 2, 5, 6, 9}, "blocks: level 3 from four blocks");
        expect_next(bk, 4, {1, 4, 7}, "blocks: level 4");
        expect_next(bk, 9, {3, 8}, "blocks: level 9 via overflow");
        expect_next(bk, -1, {}, "blocks: then empty");
    }

    // Empty graph and isolated vertices.
    {
        std::vector<int> D;
        Bkt bk(0, D, 128, 2048);
        expect_next(bk, -1, {}, "empty graph");
    }

    // Full peels against B0. Small nb and M force many slides and blocks;
    // the defaults are checked too. Fixed seed so a failure reproduces.
    std::vector<std::pair<std::string, G>> gs;
    {
        std::vector<std::pair<int,int>> slide = {{6, 7}, {7, 8}, {8, 9}, {9, 7}};
        for (int leaf = 0; leaf < 6; leaf++) slide.push_back({leaf, 6});
        gs.push_back({"slide", from_edges(10, slide)});

        std::vector<std::pair<int,int>> star;
        for (int v = 1; v <= 100000; v++) star.push_back({0, v});
        gs.push_back({"star 1e5", from_edges(100001, star)});

        std::vector<std::pair<int,int>> k5;
        for (int u = 0; u < 30; u++)
            for (int v = u + 1; v < 30; v++) k5.push_back({u, v});
        gs.push_back({"clique 30", from_edges(30, k5)});

        std::mt19937 rng(7);
        for (int t = 0; t < 20; t++) {
            int n = 50 + (int)(rng() % 2000);
            int m = (int)(rng() % (8 * n));
            std::vector<std::pair<int,int>> e;
            // Skewed endpoints (square of a uniform) give a few hubs.
            for (int i = 0; i < m; i++) {
                double a = (double)rng() / rng.max(), c = (double)rng() / rng.max();
                e.push_back({(int)(a * a * n) % n, (int)(c * n) % n});
            }
            gs.push_back({"random " + std::to_string(t), from_edges(n, e)});
        }
    }
    struct Cfg { int nb, M; };
    for (Cfg cf : {Cfg{1, 1}, Cfg{4, 3}, Cfg{128, 2048}})
        for (int t : {1, 2, 4, 8}) {
            omp_set_num_threads(t);
            for (auto& [name, g] : gs)
                check(same(peel(g, cf.nb, cf.M), bz(g)),
                      "bkt peel = B0: " + name + " nb=" + std::to_string(cf.nb) +
                      " M=" + std::to_string(cf.M) + " t=" + std::to_string(t));
        }
    omp_set_num_threads(1);
}
