// Bucket structure for parallel peeling (tasks T2a and T2), following the
// bucketing interface of Julienne (Dhulipala, Blelloch, Shun, SPAA 2017,
// Sec. 3 and 4). Signatures are fixed by vault/03 Design/Interfaces.md.
//
// Vertices sit in buckets by their current degree D[v]. A peeling variant
// repeatedly opens the lowest non-empty bucket k (next), peels it, lowers
// the degrees of the neighbours and hands the changed vertices back
// (update). Julienne's three tricks keep the total work O(n + m):
//   1. Lazy updates: a moved vertex gets a new entry and its old one is
//      left behind. next() throws away stale entries when it opens a bucket.
//   2. Only nb buckets are live at a time. Higher degrees wait in a single
//      overflow bucket that is redistributed when the window runs out.
//   3. update() inserts without locks: per-block bucket counts, a prefix
//      sum over them, then each block writes into its own slots.
//
// T2a publishes the declarations only. The implementation is bkt.cpp (T2).

#pragma once

#include <utility>
#include <vector>

class Bkt {
public:
    // Builds the buckets from the starting degrees D (size n). nb is the
    // live window size and M the block size of the histograms (Opts::nb,
    // Opts::M). Vertices with degree 0 go in bucket 0.
    // Bkt keeps a reference to D: next() reads the current degrees to spot
    // stale entries. So D must outlive the Bkt, and the variant lowers
    // degrees in that same vector.
    Bkt(int n, const std::vector<int>& D, int nb, int M);

    // Opens the lowest non-empty bucket. Returns (k, ids): k is the bucket's
    // level and ids the vertices in it whose entry is still valid. Stale
    // entries (D[v] != k now, or v already peeled) are skipped. Every vertex
    // returned is marked peeled, so it is never returned again.
    // Returns k = -1 once every vertex has been peeled.
    std::pair<int, std::vector<int>> next();

    // Re-inserts the vertices in ids, reading each one's new degree from D.
    // The caller has already clamped it (D[v] = max(D[v] - c, k)), so no
    // vertex goes into a bucket below the current level k. ids must not
    // contain peeled vertices. Duplicates are allowed and only cost a stale
    // entry. Lock-free inside: block histograms plus a prefix sum.
    void update(const std::vector<int>& ids, const std::vector<int>& D, int k);
};
