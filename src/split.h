// Work decomposition for the parallel edge loop (tasks T2a and T6).
//
// Every peeling round has the same inner step: for each vertex u peeled
// this round and each neighbour v of u, tell v it lost a neighbour.
// B1, B2 and C1 all run that step through for_edges, so the scheduling
// study (S) changes the schedule and the decomposition for every variant
// in one place, and the comparison between variants stays fair.
//
// T2a version: vertex decomposition with a runtime schedule. Edge
// decomposition (o.d == EDG) and the imbalance counter come in T6; until
// then EDG falls back to the vertex split, which gives the same calls to
// f, only a different split between threads.

#pragma once

#include "graph.h"
#include "opts.h"

#include <omp.h>

#include <vector>

// Maps our schedule enum to OpenMP's. Chunk 0 means OpenMP's default.
inline omp_sched_t omp_kind(Sch s) {
    return s == DY ? omp_sched_dynamic : s == GU ? omp_sched_guided : omp_sched_static;
}

// Calls f(u, v, tid) once for every edge u→v with u in fr, where tid is the
// calling thread's id in 0..o.t-1. Calls run in parallel and in no fixed
// order, so f must make its own shared writes safe (an atomic, or a slot
// private to tid). for_edges itself writes nothing shared.
template <class F>
void for_edges(const G& g, const std::vector<int>& fr, const Opts& o, F f) {
    // schedule(runtime) below reads this setting, so o.s and o.ch decide
    // the schedule without one copy of the loop per schedule.
    omp_set_schedule(omp_kind(o.s), o.ch);
    long long nf = (long long)fr.size();

    // Vertex decomposition: each iteration is one frontier vertex and all
    // its edges. The loop index i is private to each thread by OpenMP rules.
    #pragma omp parallel for schedule(runtime) num_threads(o.t)
    for (long long i = 0; i < nf; i++) {
        int u = fr[i];
        int tid = omp_get_thread_num();
        for (long long j = g.off[u]; j < g.off[u + 1]; j++) f(u, g.adj[j], tid);
    }
}
