// Driver for every k-core variant (task T7a). The CLI and the CSV row are
// fixed by vault/03 Design/Interfaces.md, "Driver CLI".
//
//   bin/kcore -g data/web-Google.txt -a bz -t 8 -r 5
//
// What one run does:
//   1. Parse the flags. Bad flags print usage and exit 2.
//   2. Load the graph. Loading is never timed.
//   3. Unless -nocheck, compute B0's answer once as the reference (untimed).
//   4. Run the chosen variant r times, timing only the variant call with
//      omp_get_wtime(), and check every repeat against the reference.
//      Every repeat is checked because a race may only show up sometimes.
//   5. Print one CSV row with the median time to stdout.
//      Messages go to stderr, so stdout stays a clean CSV that run.sh can
//      append to a results file.
//
// Exit status: 0 = valid (or check skipped), 1 = wrong answer, 2 = bad
// flags or unreadable graph. run.sh can stop a sweep on a non-zero status.
//
// For now only B0 (-a bz) runs. The other variants need Ibrahim's headers
// opts.h and variants.h (T2a). Every place that changes when they land is
// marked "WHEN T2a LANDS".

#include "graph.h"
// WHEN T2a LANDS: #include "opts.h" and #include "variants.h" here.

#include <omp.h>
#include <unistd.h>      // gethostname

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

// Everything the command line can set. Field names and defaults copy Opts
// in Interfaces.md, so that once opts.h exists, to_opts() below is a plain
// field-by-field copy. We can't include opts.h yet, and defining our own
// Opts here would clash with Ibrahim's when it lands.
struct Cli {
    std::string graph;              // -g (required)
    std::string algo = "jul";       // -a, default from Interfaces.md
    int t = 1;                      // -t threads
    std::string sched = "static";   // -s static | dynamic | guided
    std::string dec = "vtx";        // -d vtx | edge
    int nb = 128;                   // -nb live bucket window
    int M = 2048;                   // -M histogram block size
    double th = 16;                 // -th hub threshold (multiple of average degree)
    int q = 128;                    // -q C2 queue size
    int r = 5;                      // -r repeats; the median is reported
    bool check = true;              // -nocheck turns the B0 comparison off
};

// Per-run counters the variants fill in (Stats in Interfaces.md). B0 has no
// Stats, so for -a bz these stay 0 in the CSV.
// WHEN T2a LANDS: drop this struct and print o.st (an Opts::Stats) instead.
struct RunStats {
    int rounds = 0;
    long long atom = 0;
    double imb = 0, t_edge = 0, t_bkt = 0;
};

static void usage() {
    std::fprintf(stderr,
        "usage: bin/kcore -g <graph> [-a bz|jul|smp|hyb|lq] [-t threads]\n"
        "                 [-s static|dynamic|guided] [-d vtx|edge]\n"
        "                 [-nb N] [-M N] [-th X] [-q N] [-r repeats] [-nocheck]\n"
        "prints one CSV row:\n"
        "  graph,n,m,machine,variant,threads,sched,dec,nb,th,rounds,atomics,imb,"
        "t_edge,t_bkt,median_s,valid\n"
        "the machine column is $KCORE_MACHINE if set, otherwise the hostname\n");
}

// Parses argv into cli. Returns false (after printing why) on any bad flag,
// so main() can print usage and stop before loading a graph.
static bool parse(int argc, char** argv, Cli& cli) {
    for (int i = 1; i < argc; i++) {
        std::string f = argv[i];
        if (f == "-nocheck") { cli.check = false; continue; }

        // Every other flag takes exactly one value.
        if (i + 1 >= argc) {
            std::fprintf(stderr, "kcore: %s needs a value\n", f.c_str());
            return false;
        }
        std::string v = argv[++i];
        try {
            // std::stoi/stod throw on non-numbers, caught below.
            if      (f == "-g")  cli.graph = v;
            else if (f == "-a")  cli.algo = v;
            else if (f == "-t")  cli.t = std::stoi(v);
            else if (f == "-s")  cli.sched = v;
            else if (f == "-d")  cli.dec = v;
            else if (f == "-nb") cli.nb = std::stoi(v);
            else if (f == "-M")  cli.M = std::stoi(v);
            else if (f == "-th") cli.th = std::stod(v);
            else if (f == "-q")  cli.q = std::stoi(v);
            else if (f == "-r")  cli.r = std::stoi(v);
            else {
                std::fprintf(stderr, "kcore: unknown flag %s\n", f.c_str());
                return false;
            }
        } catch (const std::exception&) {
            std::fprintf(stderr, "kcore: %s %s is not a number\n", f.c_str(), v.c_str());
            return false;
        }
    }

    // Catch bad values now rather than halfway through a long sweep.
    if (cli.graph.empty()) { std::fprintf(stderr, "kcore: -g is required\n"); return false; }
    if (cli.t < 1 || cli.r < 1 || cli.nb < 1 || cli.M < 1 || cli.q < 1 || cli.th <= 0) {
        std::fprintf(stderr, "kcore: -t, -r, -nb, -M, -q and -th must be positive\n");
        return false;
    }
    if (cli.sched != "static" && cli.sched != "dynamic" && cli.sched != "guided") {
        std::fprintf(stderr, "kcore: -s must be static, dynamic or guided\n");
        return false;
    }
    if (cli.dec != "vtx" && cli.dec != "edge") {
        std::fprintf(stderr, "kcore: -d must be vtx or edge\n");
        return false;
    }
    const std::vector<std::string> algos = {"bz", "jul", "smp", "hyb", "lq"};
    if (std::find(algos.begin(), algos.end(), cli.algo) == algos.end()) {
        std::fprintf(stderr, "kcore: -a must be bz, jul, smp, hyb or lq\n");
        return false;
    }
    return true;
}

// WHEN T2a LANDS: add
//   static Opts to_opts(const Cli& c) {
//       Opts o;
//       o.t = c.t; o.nb = c.nb; o.M = c.M; o.th = c.th; o.q = c.q;
//       o.s = c.sched == "dynamic" ? DY : c.sched == "guided" ? GU : ST;
//       o.d = c.dec == "edge" ? EDG : VTX;
//       return o;
//   }

// Runs the chosen variant once and returns its core numbers. Only this call
// is timed. Variants that aren't written yet stop the program with a clear
// message instead of printing a fake CSV row.
static std::vector<int> run_variant(const G& g, const Cli& cli, RunStats& st) {
    if (cli.algo == "bz") return bz(g);   // B0 has no Stats; st stays 0

    // WHEN T2a LANDS (and each variant's own task): replace the error below with
    //   Opts o = to_opts(cli);
    //   std::vector<int> core;
    //   if      (cli.algo == "jul") core = jul(g, o);   // B1, T3 (Ibrahim)
    //   else if (cli.algo == "smp") core = smp(g, o);   // B2, T4 (Raffay)
    //   else if (cli.algo == "hyb") core = hyb(g, o);   // C1, T5 (Hadeed)
    //   else if (cli.algo == "lq")  core = lq(g, o);    // C2, T11 (Ibrahim)
    //   st = {o.st.rounds, o.st.atom, o.st.imb, o.st.t_edge, o.st.t_bkt};
    //   return core;
    (void)st;
    std::fprintf(stderr, "kcore: variant %s is not implemented yet (only -a bz runs)\n",
                 cli.algo.c_str());
    std::exit(2);
}

// Median of the repeat times. The median, not the mean, so one slow run
// (another process waking up, a page-fault burst) doesn't skew the result.
static double median(std::vector<double> x) {
    std::sort(x.begin(), x.end());
    size_t h = x.size() / 2;
    return x.size() % 2 ? x[h] : (x[h - 1] + x[h]) / 2;
}

// "data/web-Google.txt" -> "web-Google", so the CSV doesn't depend on
// where the data folder is.
static std::string graph_name(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
    size_t dot = base.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? base : base.substr(0, dot);
}

// Machine label for the CSV. The Experiment Plan wants every row to say
// which laptop it ran on (raffay, ibrahim, hadeed), so run.sh sets
// KCORE_MACHINE. The hostname is only a fallback for runs by hand.
// Commas would break the CSV, so they become '_'.
static std::string machine_name() {
    std::string s;
    if (const char* e = std::getenv("KCORE_MACHINE"); e && *e) {
        s = e;
    } else {
        char buf[256] = {0};
        s = gethostname(buf, sizeof buf - 1) == 0 ? buf : "unknown";
    }
    std::replace(s.begin(), s.end(), ',', '_');
    return s;
}

int main(int argc, char** argv) {
    Cli cli;
    if (!parse(argc, argv, cli)) {
        usage();
        return 2;
    }

    // Thread count and loop schedule are set once, globally. The variants'
    // loops use schedule(runtime) (Interfaces.md), so this one call sets the
    // schedule for every variant. Chunk 0 means "OpenMP's default chunk".
    omp_set_num_threads(cli.t);
    omp_sched_t kind = cli.sched == "dynamic" ? omp_sched_dynamic
                     : cli.sched == "guided"  ? omp_sched_guided
                                              : omp_sched_static;
    omp_set_schedule(kind, 0);

    G g;
    try {
        g = load(cli.graph);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "kcore: %s\n", e.what());
        return 2;
    }

    // B0 computed once, outside the timing, as the answer every repeat must
    // match (Correctness.md, rule 1).
    std::vector<int> ref;
    if (cli.check) ref = bz(g);

    std::vector<double> times;
    std::vector<int> core;
    RunStats st;
    bool ok = true;
    for (int rep = 0; rep < cli.r; rep++) {
        double t0 = omp_get_wtime();
        core = run_variant(g, cli, st);
        double t1 = omp_get_wtime();
        times.push_back(t1 - t0);
        if (cli.check && !same(core, ref)) {   // same() prints the first mismatch
            std::fprintf(stderr, "kcore: repeat %d differs from B0\n", rep + 1);
            ok = false;
        }
    }
    // is_core() checks the answer from the definition, without trusting B0.
    // For -a bz the same() test above compares B0 with itself, so this is
    // the check that actually means something there (CLAUDE.md: B0 is
    // checked against is_core, not against itself).
    if (cli.check && !is_core(g, core)) ok = false;

    // Stats (rounds .. t_bkt) are from the last repeat.
    std::printf("%s,%d,%lld,%s,%s,%d,%s,%s,%d,%g,%d,%lld,%.4f,%.6f,%.6f,%.6f,%s\n",
                graph_name(cli.graph).c_str(), g.n, g.m, machine_name().c_str(),
                cli.algo.c_str(), cli.t, cli.sched.c_str(), cli.dec.c_str(),
                cli.nb, cli.th, st.rounds, st.atom, st.imb, st.t_edge, st.t_bkt,
                median(times), !cli.check ? "skip" : ok ? "1" : "0");
    return ok ? 0 : 1;
}
