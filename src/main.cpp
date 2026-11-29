// Driver for every k-core variant (tasks T7a, T7b). The CLI and the CSV row
// are fixed by vault/03 Design/Interfaces.md, "Driver CLI".
//
//   bin/kcore -g data/web-Google.txt -a jul -t 8 -s dynamic -d edge -r 5
//
// What one run does:
//   1. Parse the flags. Bad flags print usage and exit 2.
//   2. Load the graph. Loading is never timed.
//   3. Unless -nocheck, compute B0's answer once as the reference (untimed).
//   4. Run the chosen variant r times, timing only the variant call with
//      omp_get_wtime(), and check every repeat against the reference.
//      Every repeat is checked because a race may only show up sometimes.
//   5. Print one CSV row to stdout: the median time, and the fastest and
//      slowest repeat (min_s, max_s) at the end.
//      Messages go to stderr, so stdout stays a clean CSV that run.sh can
//      append to a results file.
//
// Exit status: 0 = valid (or check skipped), 1 = wrong answer, 2 = bad
// flags or unreadable graph. run.sh can stop a sweep on a non-zero status.
//
// B0 (bz), B1 (jul), B2 (smp) and C1 (hyb) run. C2 (lq, T11) is accepted
// by the parser but stops with exit 2 until lq.cpp exists; calling it
// before that would fail to link.

#include "graph.h"
#include "opts.h"
#include "split.h"       // omp_kind(): our Sch enum -> OpenMP's schedule kind
#include "variants.h"

#include <omp.h>
#include <unistd.h>      // gethostname

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

// Everything the command line can set. The variant settings are parsed
// straight into an Opts (opts.h), so its defaults are the single source of
// truth and the driver can't drift from what the variants expect. The rest
// is driver-only. sched and dec are also kept as the strings the user typed,
// because those strings are what the CSV prints.
struct Cli {
    std::string graph;              // -g (required)
    std::string algo = "jul";       // -a, default from Interfaces.md
    std::string sched = "static";   // -s static | dynamic | guided (sets o.s)
    std::string dec = "vtx";        // -d vtx | edge (sets o.d)
    int r = 5;                      // -r repeats; the median is reported
    bool check = true;              // -nocheck turns the B0 comparison off
    Opts o;                         // -t -nb -M -th -q go straight in here
};

static void usage() {
    std::fprintf(stderr,
        "usage: bin/kcore -g <graph> [-a bz|jul|smp|hyb|lq] [-t threads]\n"
        "                 [-s static|dynamic|guided] [-ch chunk] [-d vtx|edge]\n"
        "                 [-nb N] [-M N] [-th X] [-q N] [-r repeats] [-nocheck]\n"
        "prints one CSV row:\n"
        "  graph,n,m,machine,variant,threads,sched,ch,dec,nb,M,th,rounds,atomics,imb,"
        "t_edge,t_bkt,median_s,valid,min_s,max_s\n"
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
            else if (f == "-t")  cli.o.t = std::stoi(v);
            else if (f == "-s")  cli.sched = v;
            else if (f == "-ch") cli.o.ch = std::stoi(v);
            else if (f == "-d")  cli.dec = v;
            else if (f == "-nb") cli.o.nb = std::stoi(v);
            else if (f == "-M")  cli.o.M = std::stoi(v);
            else if (f == "-th") cli.o.th = std::stod(v);
            else if (f == "-q")  cli.o.q = std::stoi(v);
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
    const Opts& o = cli.o;
    if (o.t < 1 || cli.r < 1 || o.nb < 1 || o.M < 1 || o.q < 1 || o.th <= 0) {
        std::fprintf(stderr, "kcore: -t, -r, -nb, -M, -q and -th must be positive\n");
        return false;
    }
    // ch = 0 is allowed and means "OpenMP's default chunk" (Interfaces.md).
    if (o.ch < 0) {
        std::fprintf(stderr, "kcore: -ch must be 0 or more\n");
        return false;
    }
    // The strings stay for the CSV; the enums are what the variants read.
    if      (cli.sched == "static")  cli.o.s = ST;
    else if (cli.sched == "dynamic") cli.o.s = DY;
    else if (cli.sched == "guided")  cli.o.s = GU;
    else {
        std::fprintf(stderr, "kcore: -s must be static, dynamic or guided\n");
        return false;
    }
    if      (cli.dec == "vtx")  cli.o.d = VTX;
    else if (cli.dec == "edge") cli.o.d = EDG;
    else {
        std::fprintf(stderr, "kcore: -d must be vtx or edge\n");
        return false;
    }
    // Allowed, but worth a warning: with -d edge, for_edges cuts the edges
    // into 8 pieces per thread and a chunk counts pieces, not vertices, so
    // its rows can't be compared with a vtx chunk sweep (Decision Log,
    // 2026-11-28).
    if (o.ch > 0 && o.d == EDG)
        std::fprintf(stderr, "kcore: note: with -d edge, -ch counts edge pieces, not vertices\n");
    const std::vector<std::string> algos = {"bz", "jul", "smp", "hyb", "lq"};
    if (std::find(algos.begin(), algos.end(), cli.algo) == algos.end()) {
        std::fprintf(stderr, "kcore: -a must be bz, jul, smp, hyb or lq\n");
        return false;
    }
    return true;
}

// Runs the chosen variant once and returns its core numbers. Only this call
// is timed. o is a fresh copy of the parsed options for every repeat, so a
// variant can't carry state from one repeat into the next; the variant
// fills o.st, which the caller prints. Variants that aren't written yet
// stop the program with a clear message instead of printing a fake CSV row.
static std::vector<int> run_variant(const G& g, const std::string& algo, Opts& o) {
    if (algo == "bz")  return bz(g);       // B0 has no Stats; o.st stays 0
    if (algo == "jul") return jul(g, o);   // B1, T3 (Ibrahim)
    if (algo == "smp") return smp(g, o);   // B2, T4 (Raffay)
    if (algo == "hyb") return hyb(g, o);   // C1, T5 (Hadeed)
    // C2 (lq, T11) gets a line here when lq.cpp lands.
    std::fprintf(stderr, "kcore: variant %s is not implemented yet\n", algo.c_str());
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

    // Thread count and loop schedule, set once for the whole process. The
    // variants also pass o.t and o.s to their own loops (for_edges calls
    // omp_set_schedule itself every round), so this only covers code that
    // relies on the defaults. omp_kind() is split.h's enum mapping, reused
    // so the driver and the variants can't disagree.
    omp_set_num_threads(cli.o.t);
    omp_set_schedule(omp_kind(cli.o.s), cli.o.ch);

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
    Stats st;                                   // from the last repeat
    bool ok = true;
    for (int rep = 0; rep < cli.r; rep++) {
        Opts o = cli.o;                         // fresh copy, see run_variant
        double t0 = omp_get_wtime();
        core = run_variant(g, cli.algo, o);
        double t1 = omp_get_wtime();
        st = o.st;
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

    // Stats (rounds .. t_bkt) are from the last repeat. Every setting a
    // sweep can change has a column (ch and M too), otherwise two different
    // configurations print identical rows and plot.py keeps only the last.
    // min_s and max_s, the fastest and slowest repeat, come last so older
    // readers of the first 19 columns keep working. They show how noisy the
    // run was: on our laptops identical runs varied from about -20% to +45%
    // around the median (B1, R-MAT 20, 8 threads: 0.38-0.71 s, median
    // 0.49 s), so a difference between two variants only counts if it
    // exceeds their ranges. These repeats share one process; separate
    // processes vary more, so headline comparisons repeat the whole sweep.
    auto [fastest, slowest] = std::minmax_element(times.begin(), times.end());
    std::printf("%s,%d,%lld,%s,%s,%d,%s,%d,%s,%d,%d,%g,%d,%lld,%.4f,%.6f,%.6f,%.6f,%s,%.6f,%.6f\n",
                graph_name(cli.graph).c_str(), g.n, g.m, machine_name().c_str(),
                cli.algo.c_str(), cli.o.t, cli.sched.c_str(), cli.o.ch, cli.dec.c_str(),
                cli.o.nb, cli.o.M, cli.o.th, st.rounds, st.atom, st.imb, st.t_edge, st.t_bkt,
                median(times), !cli.check ? "skip" : ok ? "1" : "0", *fastest, *slowest);
    return ok ? 0 : 1;
}
