// Bucket structure for parallel peeling (task T2). The three tricks come
// from Julienne (Dhulipala, Blelloch, Shun, SPAA 2017, Sec. 4); the code
// is ours. See bkt.h for the interface and understanding of each trick.
//
// Layout: b[0..nb-1] are the live buckets for levels lo .. lo+nb-1 and
// b[nb] is the overflow bucket for everything higher. Buckets are plain
// vectors that only grow until they are opened; nothing is ever removed
// from the middle of one (trick 1).
//
// Threads: the parallel loops use the current OpenMP default team size,
// which the driver (or the variant) sets from Opts::t. Every loop has an
// if() clause, so a small list runs on one thread and a round with five
// vertices doesn't pay for starting a parallel region.

#include "bkt.h"

#include <omp.h>

#include <algorithm>
#include <climits>

Bkt::Bkt(int n, const std::vector<int>& D, int nb, int M)
    : D(D), nb(nb), M(M), b(nb + 1), done(n, 0) {
    // Start the window at level 0 and put every vertex in its bucket.
    // This is the same insert that update() uses, so the starting state
    // goes through exactly the code the tests exercise.
    std::vector<int> all(n);
    for (int v = 0; v < n; v++) all[v] = v;
    insert(all);
}

// Trick 3: lock-free insert with block histograms and a prefix sum.
// Pass 1: each block of M ids counts how many go to each bucket.
// Pass 2: a prefix sum over those counts gives each block its own start
//         offset inside each bucket, after the entries already there.
// Pass 3: each block writes its ids into its own slots.
// No two blocks ever write the same slot, so no locks and no atomics.
void Bkt::insert(const std::vector<int>& ids) {
    long long sz = (long long)ids.size();
    if (sz == 0) return;
    int nblk = (int)((sz + M - 1) / M);
    int w = nb + 1;                                   // buckets incl. overflow

    // hist[blk*w + d]: ids of block blk that go to bucket d.
    // Each block writes only its own row: thread-private, no race.
    std::vector<long long> hist((size_t)nblk * w, 0);
    #pragma omp parallel for schedule(static) if(nblk > 1)
    for (int blk = 0; blk < nblk; blk++) {
        long long s = (long long)blk * M, e = std::min(sz, s + M);
        for (long long i = s; i < e; i++) {
            int v = ids[i];
            if (!done[v]) hist[(size_t)blk * w + slot(v)]++;
        }
    }

    // Exclusive prefix sum per bucket, across blocks, starting from the
    // bucket's current size. After this, hist[blk*w + d] is where block blk
    // starts writing in bucket d. Sequential: only nblk*(nb+1) numbers, far
    // fewer than the ids themselves.
    for (int d = 0; d < w; d++) {
        long long at = (long long)b[d].size();
        for (int blk = 0; blk < nblk; blk++) {
            long long c = hist[(size_t)blk * w + d];
            hist[(size_t)blk * w + d] = at;
            at += c;
        }
        b[d].resize(at);                              // before the parallel writes
    }

    // Each block fills its own reserved slots: disjoint ranges, no race.
    #pragma omp parallel for schedule(static) if(nblk > 1)
    for (int blk = 0; blk < nblk; blk++) {
        long long s = (long long)blk * M, e = std::min(sz, s + M);
        long long* pos = &hist[(size_t)blk * w];      // this block's cursors
        for (long long i = s; i < e; i++) {
            int v = ids[i];
            if (done[v]) continue;                    // already peeled: drop it
            int d = slot(v);
            b[d][pos[d]++] = v;
        }
    }
}

// Trick 1: keep only valid entries. An entry is stale if v's degree has
// moved on (D[v] != k) or v was already returned. The same v can sit in
// one list twice (it was re-inserted at the same level by two rounds), so
// claiming v is an atomic capture on done[v]: exactly one copy wins.
// The survivors are packed with the same count / prefix sum / write idea
// as insert(), with one counter per block.
std::vector<int> Bkt::take(const std::vector<int>& list, int k) {
    long long sz = (long long)list.size();
    int nblk = (int)((sz + M - 1) / M);
    std::vector<unsigned char> keep(sz);
    std::vector<long long> cnt(nblk + 1, 0);

    // keep[i] is written only by the thread handling i (private).
    // done[v] can be hit by two threads for duplicate entries: atomic.
    #pragma omp parallel for schedule(static) if(nblk > 1)
    for (int blk = 0; blk < nblk; blk++) {
        long long s = (long long)blk * M, e = std::min(sz, s + M);
        for (long long i = s; i < e; i++) {
            int v = list[i];
            unsigned char was = 1;
            if (D[v] == k) {
                #pragma omp atomic capture
                { was = done[v]; done[v] = 1; }
            }
            keep[i] = !was;
            cnt[blk + 1] += keep[i];                  // cnt[blk+1] belongs to this block
        }
    }
    for (int blk = 0; blk < nblk; blk++) cnt[blk + 1] += cnt[blk];

    std::vector<int> out(cnt[nblk]);
    #pragma omp parallel for schedule(static) if(nblk > 1)
    for (int blk = 0; blk < nblk; blk++) {
        long long s = (long long)blk * M, e = std::min(sz, s + M);
        long long at = cnt[blk];                      // this block's own range
        for (long long i = s; i < e; i++)
            if (keep[i]) out[at++] = list[i];
    }
    return out;
}

std::pair<int, std::vector<int>> Bkt::next() {
    while (true) {
        // Scan the live window from the lowest bucket that can be non-empty.
        // cur never moves past a bucket that update() may still refill:
        // update() only inserts at levels >= the current k, and k = lo+cur.
        for (; cur < nb; cur++) {
            if (b[cur].empty()) continue;
            std::vector<int> list;
            list.swap(b[cur]);                        // open the bucket: it is now empty
            std::vector<int> out = take(list, lo + cur);
            if (!out.empty()) return {lo + cur, out};
            // Only stale entries at this level: move on to the next bucket.
            // Nothing can arrive here later, because update() only inserts
            // at or above the level next() last returned, which is below this.
        }

        // Trick 2: the window is used up. Slide it to the lowest degree
        // still waiting in overflow and redistribute.
        std::vector<int> ov;
        ov.swap(b[nb]);
        int mn = INT_MAX;
        for (int v : ov)
            if (!done[v]) mn = std::min(mn, D[v]);
        if (mn == INT_MAX) return {-1, {}};           // nothing left anywhere

        lo = mn;
        cur = 0;
        // insert() drops peeled entries; a vertex in overflow twice gets two
        // entries, and take() keeps only one of them.
        insert(ov);
    }
}

// update() re-files the vertices whose degree changed this round. k is the
// level being peeled; the caller has clamped D[v] >= k, so every vertex
// lands at or above the current bucket and never in one already passed.
// D is the same vector the constructor got (Interfaces.md keeps it in the
// signature); slot() reads it through the stored reference.
void Bkt::update(const std::vector<int>& ids, const std::vector<int>& D, int k) {
    (void)D;
    (void)k;
    insert(ids);
}
