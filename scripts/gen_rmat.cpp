// Writes an R-MAT graph as a SNAP edge list, so bin/kcore and run.sh treat
// it exactly like a downloaded graph (task T8). Built by `make` as
// bin/gen_rmat.
//
//   bin/gen_rmat -s 20 -o data/rmat-20-skew.txt                     (skewed defaults)
//   bin/gen_rmat -s 20 -a 0.25 -b 0.25 -c 0.25 -o data/rmat-20-flat.txt
//
// Flags: -s scale (n = 2^scale), -e edge factor (m = e * n, default 16,
// as in Datasets.md), -a -b -c quadrant probabilities (default 0.57, 0.19,
// 0.19), -seed (default 1), -o output file (required).
//
// Edges are written as they are generated, never stored, so memory stays
// small even for scale 23 (134 M edges). The first line is a '#' comment
// with every parameter, so a file always says how it was made; load()
// skips it. Vertices that get no edge simply don't appear in the file.

#include "rmat.h"

#include <cstdio>
#include <stdexcept>
#include <string>

static int usage() {
    std::fprintf(stderr, "usage: bin/gen_rmat -s scale [-e 16] [-a 0.57] [-b 0.19] [-c 0.19] "
                         "[-seed 1] -o out.txt\n");
    return 2;
}

int main(int argc, char** argv) {
    int scale = 0;
    long long e = 16;
    double a = 0.57, b = 0.19, c = 0.19;
    unsigned long long seed = 1;
    std::string out;
    for (int i = 1; i + 1 < argc; i += 2) {
        std::string f = argv[i], v = argv[i + 1];
        try {
            if      (f == "-s")    scale = std::stoi(v);
            else if (f == "-e")    e = std::stoll(v);
            else if (f == "-a")    a = std::stod(v);
            else if (f == "-b")    b = std::stod(v);
            else if (f == "-c")    c = std::stod(v);
            else if (f == "-seed") seed = std::stoull(v);
            else if (f == "-o")    out = v;
            else return usage();
        } catch (const std::exception&) {
            return usage();
        }
    }
    if (argc % 2 == 0 || out.empty()) return usage();       // a flag without a value, or no -o
    // Scale <= 30 keeps ids in int; the probabilities must form a distribution.
    if (scale < 1 || scale > 30 || e < 1 || a < 0 || b < 0 || c < 0 || a + b + c > 1) {
        std::fprintf(stderr, "gen_rmat: need 1 <= scale <= 30, e >= 1, a, b, c >= 0, a + b + c <= 1\n");
        return 2;
    }

    std::FILE* f = std::fopen(out.c_str(), "w");
    if (!f) {
        std::fprintf(stderr, "gen_rmat: cannot write %s\n", out.c_str());
        return 2;
    }
    long long m = e << scale;
    std::fprintf(f, "# R-MAT scale=%d edges=%lld a=%g b=%g c=%g d=%g seed=%llu (bin/gen_rmat)\n",
                 scale, m, a, b, c, 1 - a - b - c, seed);
    rmat(scale, m, a, b, c, seed, [&](int u, int v) { std::fprintf(f, "%d\t%d\n", u, v); });
    if (std::fclose(f) != 0) {                                // e.g. the disk filled up
        std::fprintf(stderr, "gen_rmat: error writing %s\n", out.c_str());
        return 2;
    }
    std::fprintf(stderr, "gen_rmat: wrote %lld edges (n = 2^%d) to %s\n", m, scale, out.c_str());
    return 0;
}
