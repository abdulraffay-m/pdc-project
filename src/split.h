// Work decomposition for the parallel edge loop (tasks T2a and T6), the
// code side of our scheduling study S (vault/03 Design/S Scheduling Study.md).
//
// Every peeling round has the same inner step: for each vertex u peeled
// this round and each neighbour v of u, tell v it lost a neighbour.
// B1, B2 and C1 all run that step through for_edges, so the study changes
// the schedule and the decomposition for every variant in one place, and
// the comparison between variants stays fair.
//
// Two decompositions (o.d):
//   VTX  one loop iteration = one frontier vertex and all its edges.
//        Cheap to set up, but a thread that gets a hub does all its edges.
//   EDG  the frontier's edges are numbered 0..E-1 with a prefix sum over
//        the frontier degrees and cut into equal pieces, so every thread
//        gets about E/t edges even when one vertex owns most of them.
// Three schedules (o.s, o.ch): static, dynamic, guided, through
// omp_set_schedule() and schedule(runtime).

#pragma once

#include "graph.h"
#include "opts.h"

#include <omp.h>

#include <algorithm>
#include <vector>

// Maps our schedule enum to OpenMP's. Chunk 0 means OpenMP's default.
inline omp_sched_t omp_kind(Sch s) {
    return s == DY ? omp_sched_dynamic : s == GU ? omp_sched_guided : omp_sched_static;
}

// One thread's edge count, padded to a cache line so threads writing their
// own counts never share a line (no false sharing).
struct alignas(64) EdgeCount {
    long long e = 0;
};

// Calls f(u, v, tid) once for every edge u→v with u in fr, where tid is the
// calling thread's id in 0..o.t-1. Calls run in parallel and in no fixed
// order, so f must make its own shared writes safe (an atomic, or a slot
// private to tid).
//
// Returns this call's load imbalance: max / mean edges handled per thread
// (1 = perfectly even, o.t = one thread did everything; 1 for an empty
// frontier). Variants average it over rounds into o.st.imb.
template <class F>
double for_edges(const G& g, const std::vector<int>& fr, const Opts& o, F f) {
    // schedule(runtime) below reads this setting.
    omp_set_schedule(omp_kind(o.s), o.ch);
    long long nf = (long long)fr.size();
    std::vector<EdgeCount> cnt(o.t);                  // cnt[tid]: private to tid

    if (o.d == VTX) {
        #pragma omp parallel num_threads(o.t)
        {
            int tid = omp_get_thread_num();
            long long mine = 0;                       // private, written to cnt once
            #pragma omp for schedule(runtime)
            for (long long i = 0; i < nf; i++) {
                int u = fr[i];
                for (long long j = g.off[u]; j < g.off[u + 1]; j++) f(u, g.adj[j], tid);
                mine += g.off[u + 1] - g.off[u];
            }
            cnt[tid].e = mine;
        }
    } else {
        // pre[i] = global index of fr[i]'s first edge (exclusive prefix sum
        // of the frontier degrees). Sequential: O(|fr|), less than the
        // O(E) edge loop that follows.
        std::vector<long long> pre(nf + 1, 0);
        for (long long i = 0; i < nf; i++) pre[i + 1] = pre[i] + g.deg(fr[i]);
        long long E = pre[nf];

        // 8 pieces per thread: static gives each thread 8 consecutive pieces
        // (equal edge counts), dynamic and guided have pieces to hand out.
        long long P = std::min(E, 8LL * o.t);
        #pragma omp parallel num_threads(o.t)
        {
            int tid = omp_get_thread_num();
            long long mine = 0;
            #pragma omp for schedule(runtime)
            for (long long p = 0; p < P; p++) {
                long long s = E * p / P, e = E * (p + 1) / P;   // edges [s, e)
                // The vertex holding edge s: the last i with pre[i] <= s.
                long long i = std::upper_bound(pre.begin(), pre.end(), s) - pre.begin() - 1;
                for (long long at = s; at < e; i++) {
                    // Walk fr[i]'s edges that fall inside [s, e). A piece can
                    // start or end in the middle of a hub's adjacency list.
                    int u = fr[i];
                    long long stop = std::min(e, pre[i + 1]);
                    for (long long j = g.off[u] + (at - pre[i]); j < g.off[u] + (stop - pre[i]); j++)
                        f(u, g.adj[j], tid);
                    at = stop;
                }
                mine += e - s;
            }
            cnt[tid].e = mine;
        }
    }

    // Imbalance = max / mean, over all o.t threads (a thread that got
    // nothing counts, it was idle). Read after the parallel region ended.
    long long tot = 0, mx = 0;
    for (auto& c : cnt) { tot += c.e; mx = std::max(mx, c.e); }
    return tot == 0 ? 1.0 : (double)mx * o.t / (double)tot;
}
