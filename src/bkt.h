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

private:
    const std::vector<int>& D;        // the variant's live degrees (read only here)
    int nb, M;
    int lo = 0;                       // the live window covers levels lo .. lo+nb-1
    int cur = 0;                      // lowest live bucket that may still hold entries
    std::vector<std::vector<int>> b;  // b[i] holds level lo+i; b[nb] is the overflow
    std::vector<unsigned char> done;  // done[v] = 1 once next() has returned v

    // Index of the bucket v belongs in now: D[v]-lo inside the window,
    // nb (overflow) above it.
    int slot(int v) const { return D[v] - lo < nb ? D[v] - lo : nb; }

    // Appends ids to their buckets (trick 3). Shared by the constructor,
    // update() and the window slide.
    void insert(const std::vector<int>& ids);

    // Keeps the entries of list that are still valid at level k, claims
    // them (done = 1) and returns them (trick 1).
    std::vector<int> take(const std::vector<int>& list, int k);
};
