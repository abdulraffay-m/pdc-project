// Run options and per-run counters shared by every parallel variant
// (task T2a). The driver fills Opts from the command line, a variant reads
// it and writes its counters into o.st. Field names and defaults are fixed
// by vault/03 Design/Interfaces.md, "Options and stats".

#pragma once

// OpenMP loop schedule for the S study. Loops use schedule(runtime), and
// for_edges (split.h) maps this enum to omp_set_schedule(), so one binary
// covers all three schedules.
enum Sch { ST, DY, GU };            // static, dynamic, guided

// How the parallel edge loop splits its work between threads (S study).
// VTX: each thread gets whole frontier vertices, so a hub's edges all land
// on one thread. EDG: the frontier's edges are cut into equal ranges, so a
// hub's edges are shared out (better balance, more contention on targets).
enum Dec { VTX, EDG };              // split by vertex or by edge

// Counters a variant fills while it runs. They explain the timings in the
// report: rounds for depth, atomics for C1 vs B1, imb for the S study.
struct Stats {
    int rounds = 0;                 // ρ, the number of peeling rounds
    long long atom = 0;             // atomic ops on degree counters (instrumented builds)
    double imb = 0;                 // mean over rounds of max/mean edges per thread
    double t_edge = 0, t_bkt = 0;   // time in edge loop vs re-bucketing
};

// Everything that can change how a variant runs. Each variant ignores the
// fields it has no use for (only B2 reads r, c and seed, for example).
struct Opts {
    int t = 1;                      // threads
    Sch s = ST; int ch = 0;         // schedule and chunk (0 = OpenMP's default)
    Dec d = VTX;
    int nb = 128;                   // live bucket window (Julienne's n_B)
    int M = 2048;                   // histogram block size (Julienne's M)
    double th = 16;                 // hub threshold as a multiple of average degree (B2, C1)
    double r = 0.1, c = 3;          // B2: resample factor, μ = 4·c·ln n
    int q = 128;                    // C2 queue size
    unsigned seed = 1;              // B2 random seed
    Stats st;                       // filled by the variant
};
