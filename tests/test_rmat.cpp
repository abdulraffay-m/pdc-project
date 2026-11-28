// Tests for the R-MAT generator (rmat.h): edge count and id range, the
// same seed gives the same graph, and the a, b, c parameters really
// control the skew (skewed defaults give a huge hub, 0.25 each gives a
// flat graph). Then B0 must pass is_core on an R-MAT graph.

#include "tests.h"
#include "rmat.h"

#include <algorithm>

static std::vector<std::pair<int,int>> gen(int scale, long long m, double a, double b, double c,
                                           std::uint64_t seed) {
    std::vector<std::pair<int,int>> e;
    rmat(scale, m, a, b, c, seed, [&](int u, int v) { e.push_back({u, v}); });
    return e;
}

static int max_deg(const G& g) {
    int mx = 0;
    for (int v = 0; v < g.n; v++) mx = std::max(mx, g.deg(v));
    return mx;
}

void test_rmat() {
    const int scale = 12, n = 1 << scale;
    const long long m = 16LL * n;

    auto skew = gen(scale, m, 0.57, 0.19, 0.19, 1);
    check((long long)skew.size() == m, "rmat: emits exactly m edges");
    bool in_range = true;
    for (auto [u, v] : skew) in_range &= u >= 0 && u < n && v >= 0 && v < n;
    check(in_range, "rmat: every id is in 0..2^scale-1");

    check(gen(scale, m, 0.57, 0.19, 0.19, 1) == skew, "rmat: same seed gives the same edges");
    check(gen(scale, m, 0.57, 0.19, 0.19, 2) != skew, "rmat: another seed gives other edges");

    // Pinned values from gcc 11 (Raffay's machine). CI builds with a newer
    // gcc, so this passing there shows the same seed gives the same graph
    // on every machine (Datasets.md relies on that: R-MAT files are
    // regenerated, not shared).
    auto first = gen(16, 3, 0.57, 0.19, 0.19, 1);
    check(first == std::vector<std::pair<int,int>>({{1032, 64}, {16386, 1036}, {2181, 4102}}),
          "rmat: seed 1 gives the same edges on every compiler");

    // Average degree after cleaning is about 2m/n = 32. Skewed: vertex 0
    // alone collects thousands of edges. Flat: nobody gets far above average.
    G gs = from_edges(n, skew);
    G gf = from_edges(n, gen(scale, m, 0.25, 0.25, 0.25, 1));
    double avg_s = 2.0 * gs.m / n, avg_f = 2.0 * gf.m / n;
    check(max_deg(gs) > 10 * avg_s, "rmat: skewed parameters give a hub (max degree > 10x average)");
    check(max_deg(gf) < 3 * avg_f, "rmat: flat parameters give no hub (max degree < 3x average)");

    G small = from_edges(1 << 10, gen(10, 16 << 10, 0.57, 0.19, 0.19, 7));
    check(is_core(small, bz(small)), "rmat: B0 passes is_core on an R-MAT graph");
}
