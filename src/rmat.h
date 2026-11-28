// R-MAT edge generator (task T8). The model is from Chakrabarti, Zhan and
// Faloutsos, "R-MAT: A Recursive Model for Graph Mining", SDM 2004; this
// code is ours. Used by bin/gen_rmat (scripts/gen_rmat.cpp) to write
// benchmark graphs and by the fuzz tests to build graphs in memory.
//
// Picture the n x n adjacency matrix, n = 2^scale. To place one edge,
// split the matrix into four quadrants and pick one with probabilities
// a (top-left), b (top-right), c (bottom-left), d = 1-a-b-c (bottom-right),
// then repeat inside that quadrant, scale times. Each step fixes one bit
// of the row u and one bit of the column v.
// With a large a, edges pile up near vertex 0, which gives the few big
// hubs C1 is about (a = 0.57, b = c = 0.19 in Datasets.md). With
// a = b = c = d = 0.25 every cell is equally likely: a flat graph.
//
// Edges may repeat and may be self-loops. from_edges() / load() remove
// those, so the cleaned graph has somewhat fewer than m edges.

#pragma once

#include <cstdint>
#include <random>

// Calls emit(u, v) m times, with 0 <= u, v < 2^scale. The same arguments
// always give the same edges, on any machine and compiler: the uniform
// number is built from the raw 64-bit output of mt19937_64 (whose sequence
// the C++ standard fixes), not from std::uniform_real_distribution (whose
// algorithm differs between standard libraries).
template <class F>
void rmat(int scale, long long m, double a, double b, double c, std::uint64_t seed, F emit) {
    std::mt19937_64 rng(seed);
    for (long long i = 0; i < m; i++) {
        int u = 0, v = 0;
        for (int bit = 0; bit < scale; bit++) {
            double r = (double)(rng() >> 11) * 0x1.0p-53;   // top 53 bits -> uniform in [0, 1)
            u <<= 1;
            v <<= 1;
            if (r < a) {
                // top-left: both bits stay 0
            } else if (r < a + b) {
                v |= 1;                                     // top-right
            } else if (r < a + b + c) {
                u |= 1;                                     // bottom-left
            } else {
                u |= 1;                                     // bottom-right
                v |= 1;
            }
        }
        emit(u, v);
    }
}
