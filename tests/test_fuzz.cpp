// Fuzz harness (task T8, vault/03 Design/Correctness.md, "Fuzzing"): every
// parallel variant must give exactly B0's core numbers on 100 random
// G(n, p) graphs and 100 random R-MAT graphs, at 1, 2, 4 and 8 threads.
//
// Races often show up only sometimes, so many different graphs and
// settings matter more than any single run. Schedule and decomposition
// rotate across graphs, so every combination is covered without running
// the full grid on each graph (test_jul does the full grid on fewer
// graphs). A quarter of the graphs use a tiny bucket window (nb = 4,
// M = 16), so the overflow and multi-block paths run constantly, and the
// hub threshold th rotates over 16, 1 and 0.01 so the hub paths run too.
//
// Everything comes from one fixed seed, so a failure reproduces exactly;
// its message names the graph number, its parameters and the settings.

#include "tests.h"
#include "rmat.h"
#include "variants.h"

#include <algorithm>
#include <cstdint>
#include <random>
#include <string>

// The variants under test. C2 adds {"lq", lq} when it lands (Tier 2).
// A declared variant can only be listed once it is implemented, otherwise
// the link fails.
struct Variant {
    const char* name;
    std::vector<int> (*run)(const G&, Opts&);
};
static const Variant variants[] = {
    {"jul", jul},
    {"smp", smp},
    {"hyb", hyb},
};

// Uniform in [0, 1) from raw generator bits, the same on every compiler
// (see rmat.h).
static double uniform(std::mt19937_64& rng) {
    return (double)(rng() >> 11) * 0x1.0p-53;
}

void test_fuzz() {
    std::mt19937_64 rng(2026);
    const Sch sch[] = {ST, DY, GU};
    const Dec dec[] = {VTX, EDG};
    const char* sch_name[] = {"static", "dynamic", "guided"};
    const char* dec_name[] = {"vtx", "edge"};

    for (int i = 0; i < 200; i++) {
        std::vector<std::pair<int,int>> e;
        std::string what;
        int n;
        if (i < 100) {
            // G(n, p): every pair is an edge with probability p, chosen so
            // the average degree ranges from 0.5 (mostly isolated vertices
            // and paths) to 30 (dense, deep cores).
            n = 1 + (int)(rng() % 400);
            double avg = 0.5 + (double)(rng() % 296) / 10.0;
            double p = std::min(1.0, avg / n);
            for (int u = 0; u < n; u++)
                for (int v = u + 1; v < n; v++)
                    if (uniform(rng) < p) e.push_back({u, v});
            what = "G(n,p) n=" + std::to_string(n) + " p=" + std::to_string(p);
        } else {
            // R-MAT from flat (a = 0.25) to strongly skewed (a = 0.65), with
            // b = c = d sharing the rest, and 1 to 16 edges per vertex.
            int scale = 6 + (int)(rng() % 6);
            int ef = 1 + (int)(rng() % 16);
            double a = 0.25 + (double)(rng() % 41) / 100.0;
            double b = (1 - a) / 3;
            std::uint64_t seed = rng();
            n = 1 << scale;
            rmat(scale, (long long)ef << scale, a, b, b, seed,
                 [&](int u, int v) { e.push_back({u, v}); });
            what = "R-MAT scale=" + std::to_string(scale) + " ef=" + std::to_string(ef) +
                   " a=" + std::to_string(a) + " seed=" + std::to_string(seed);
        }
        G g = from_edges(n, e);
        std::vector<int> ref = bz(g);

        for (const Variant& var : variants) {
            for (int t : {1, 2, 4, 8}) {
                Opts o;
                o.t = t;
                int si = (i + t) % 3, di = (i / 3 + t) % 2;
                o.s = sch[si];
                o.d = dec[di];
                // Graphs come in blocks of six that cover all six schedule x
                // decomposition pairs, so switching tiny per block gives
                // every pair the tiny window too.
                bool tiny = (i / 6) % 4 == 0;
                if (tiny) { o.nb = 4; o.M = 16; }
                // The hub threshold rotates too (B2 and C1 read it, B1
                // ignores it). At the default 16 these small graphs have
                // almost no hubs; at 0.01 nearly every vertex is one, so
                // the hub paths (B2's sampling, C1's private counters) run.
                // Indexed by i and t, so each graph sees several values.
                const double ths[] = {16, 1, 0.01};
                o.th = ths[(i + t / 2) % 3];
                check(same(var.run(g, o), ref),
                      std::string("fuzz: ") + var.name + " = B0 on graph " + std::to_string(i) +
                      " (" + what + ") t=" + std::to_string(t) + " " + sch_name[si] + " " +
                      dec_name[di] + (tiny ? " nb=4 M=16" : "") + " th=" + std::to_string(o.th));
            }
        }
    }
}
