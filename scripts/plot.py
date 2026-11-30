#!/usr/bin/env python3
"""Figures for the report (task T7), from the CSV rows written by run.sh.

    python3 scripts/plot.py results/*.csv            # figures go to results/plots/
    python3 scripts/plot.py -o figs results/e1.csv   # pick the output folder
    python3 scripts/plot.py -t "1 8" ...             # thread counts to compare (default)

For the T9 results, run it once per experiment, with all machines' files
for that experiment together (each machine still gets its own figures):

    python3 scripts/plot.py -o results/plots/E2 results/t9/*/E2.csv

Experiments share some configurations (B1 at the default settings is in
E2, E4 and E5), and the "last row wins" rule below would otherwise put,
say, B1 from E5 next to C1 from E2: rows not measured back to back.

The figures follow "Figures for the report" in
vault/06 Experiments/Experiment Plan.md:
  speedup_<machine>.png   speedup vs threads per graph           (figure 1, E1)
  time_<machine>.png      time per variant per graph, bar chart  (figure 2, E2)
  atomics_<machine>.png   atomics per round, jul vs hyb          (figure 3, E2)
  sched_<machine>.png     schedule x decomposition heatmap       (figure 4, E4)
  tau_<machine>.png       time vs threshold th for hyb and smp   (E3)
A figure is skipped, with a message, when there are no rows for it yet,
so the script works from day one when only B0 has run.

Rules:
  - Only valid=1 rows are used. A wrong answer is a bug, not a data point
    (Correctness.md). valid=skip rows (-nocheck) are dropped too.
  - Speedup is absolute: T(B0) / T(variant), with B0's 1-thread time on the
    same graph and machine (Experiment Plan, "Method").
  - Figures 1-3 use the default configuration (static, ch=0, vtx, nb=128,
    M=2048, th=16), so a schedule, chunk, threshold, bucket-window or
    block-size sweep never gets mixed into them. The schedule and threshold
    figures vary only their own setting and keep the rest at the default.
  - If the same configuration was run more than once, the last row wins,
    so re-running a broken point replaces it.
  - Variants are compared at the thread counts given with -t (default 1
    and 8): the time chart gets one panel per count, and the atomics,
    schedule and threshold figures use the largest. Not simply "the most
    threads run": on the 12-thread laptops 12 threads stalls (Results
    Log, 2026-11-30), and one stalled B1 run made C1 look 2x faster. A
    machine that ran none of the counts falls back to its most threads.
  - Whiskers show the fastest and slowest repeat (min_s, max_s): only a
    difference larger than the whiskers is real (Experiment Plan,
    "Method"). For speedup they come from the variant's spread only, with
    B0's median as the base.

Only the standard library and matplotlib, as agreed in CLAUDE.md.
"""

import argparse
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")            # write files only, no window (works in WSL and CI)
import matplotlib.pyplot as plt

DEFAULT = {"sched": "static", "ch": 0.0, "dec": "vtx", "nb": 128.0, "M": 2048.0, "th": 16.0}
NUM = ["n", "m", "threads", "ch", "nb", "M", "th", "rounds", "atomics", "imb",
       "t_edge", "t_bkt", "median_s"]
# Fastest and slowest repeat (added 2026-11-29). CSVs written before that
# don't have them; there both fall back to the median.
SPREAD = ["min_s", "max_s"]
# The settings a sweep can change (Interfaces.md: each one is a CSV column).
CONFIG = ["machine", "graph", "variant", "threads", "sched", "ch", "dec", "nb", "M", "th"]


def load(paths):
    """Read every CSV, keep valid=1 rows, convert numeric columns.

    Rows are keyed by their full configuration, so a later duplicate
    replaces an earlier one (the "last row wins" rule above).
    """
    rows = {}
    for p in paths:
        with open(p, newline="") as f:
            reader = csv.DictReader(f)
            # A CSV from before the ch and M columns can't be keyed correctly.
            missing = [k for k in CONFIG if k not in (reader.fieldnames or [])]
            if missing:
                sys.exit(f"plot.py: {p} has no {', '.join(missing)} column(s); "
                         "re-run it with the current run.sh")
            for r in reader:
                if r.get("valid") != "1":
                    continue
                for k in NUM:
                    r[k] = float(r[k])
                for k in SPREAD:
                    r[k] = float(r[k]) if r.get(k) else r["median_s"]
                # Every setting is in the key, so a chunk or block-size sweep
                # keeps one row per value instead of collapsing to the last.
                key = tuple(r[k] for k in CONFIG)
                rows[key] = r
    return list(rows.values())


def is_default(r, *free):
    """True if r uses the default for every setting except those in free."""
    return all(r[k] == v for k, v in DEFAULT.items() if k not in free)


def b0_time(rows, machine, graph):
    """B0's 1-thread median on this graph and machine, or None if not run."""
    for r in rows:
        if (r["machine"], r["graph"], r["variant"], r["threads"]) == (machine, graph, "bz", 1):
            return r["median_s"]
    return None


def pick_threads(rs, wanted, what):
    """The thread counts in wanted that rs ran, or else its most threads."""
    have = {r["threads"] for r in rs}
    got = [t for t in wanted if t in have]
    if got:
        return got
    top = max(have)
    print(f"{what}: none of threads {' '.join(f'{t:g}' for t in wanted)} run, using {top:g}")
    return [top]


def whiskers(medians, mins, maxs):
    """Error-bar lengths below and above each median, for matplotlib's yerr."""
    return [[m - lo for m, lo in zip(medians, mins)], [hi - m for m, hi in zip(medians, maxs)]]


def save(fig, outdir, name):
    path = os.path.join(outdir, name)
    fig.tight_layout()
    fig.savefig(path, dpi=150)
    plt.close(fig)
    print("wrote", path)


def grid(n):
    """Subplot grid for n panels, at most 3 per row."""
    cols = min(n, 3)
    rows = (n + cols - 1) // cols
    fig, axes = plt.subplots(rows, cols, figsize=(4.5 * cols, 3.5 * rows), squeeze=False)
    for ax in axes.flat[n:]:
        ax.axis("off")           # hide the unused panels in the last row
    return fig, list(axes.flat)


def fig_speedup(rows, machine, outdir):
    """Figure 1: one panel per graph, one line per parallel variant."""
    rs = [r for r in rows if r["machine"] == machine and r["variant"] != "bz" and is_default(r)]
    graphs = sorted({r["graph"] for r in rs if b0_time(rows, machine, r["graph"])})
    if not graphs:
        print(f"skip speedup_{machine}: no parallel runs with a B0 time yet")
        return
    fig, axes = grid(len(graphs))
    for ax, g in zip(axes, graphs):
        t0 = b0_time(rows, machine, g)
        for v in sorted({r["variant"] for r in rs if r["graph"] == g}):
            pts = sorted((r["threads"], t0 / r["median_s"], t0 / r["max_s"], t0 / r["min_s"])
                         for r in rs if r["graph"] == g and r["variant"] == v)
            xs, ys, lo, hi = zip(*pts)
            ax.errorbar(xs, ys, yerr=whiskers(ys, lo, hi), marker="o", capsize=3, label=v)
        top = max(r["threads"] for r in rs if r["graph"] == g)
        ax.plot([1, top], [1, top], ":", color="grey", label="ideal")
        ax.set(title=g, xlabel="threads", ylabel="speedup over B0")
        ax.legend(fontsize=8)
    save(fig, outdir, f"speedup_{machine}.png")


def fig_time(rows, machine, outdir, threads):
    """Figure 2: time of every variant per graph, one panel per selected
    thread count (default 1 and 8), with min-max whiskers."""
    rs = [r for r in rows if r["machine"] == machine and is_default(r)]
    if not rs:
        print(f"skip time_{machine}: no rows")
        return
    ts = pick_threads([r for r in rs if r["variant"] != "bz"] or rs, threads, f"time_{machine}")
    graphs = sorted({r["graph"] for r in rs})
    # Slot and colour per variant fixed across panels, so B1 is the same
    # colour at 1 and 8 threads even when B0 only appears at 1 thread.
    variants = sorted({r["variant"] for r in rs if r["threads"] in ts})
    w = 0.8 / len(variants)
    fig, axes = plt.subplots(len(ts), 1, figsize=(max(6, 1.5 * len(graphs)), 4 * len(ts)),
                             squeeze=False)
    for ax, t in zip(axes[:, 0], ts):
        at = [r for r in rs if r["threads"] == t]
        for i, v in enumerate(variants):
            pts = [(j, r) for j, g in enumerate(graphs)
                   for r in at if r["graph"] == g and r["variant"] == v]
            if not pts:
                continue
            xs = [j + i * w for j, _ in pts]
            ys = [r["median_s"] for _, r in pts]
            err = whiskers(ys, [r["min_s"] for _, r in pts], [r["max_s"] for _, r in pts])
            bars = ax.bar(xs, ys, w, yerr=err, capsize=2, color=f"C{i}", label=v)
            # Log scale shows few tick labels, so print each bar's time on it.
            ax.bar_label(bars, fmt="%.3g", fontsize=6, padding=4)
        ax.set_xticks([j + 0.4 - w / 2 for j in range(len(graphs))])
        ax.set_xticklabels(graphs, rotation=20)
        ax.set(ylabel="median time (s)", yscale="log",
               title=f"{machine}: time per variant, {t:g} thread{'s' if t != 1 else ''} "
                     "(whiskers: fastest to slowest repeat)")
        ax.legend(fontsize=8)
    save(fig, outdir, f"time_{machine}.png")


def fig_atomics(rows, machine, outdir, threads):
    """Figure 3: atomics per round for B1 (jul) and C1 (hyb), at the
    largest of the selected thread counts.

    The atomics column is only filled by the instrumented build, so rows
    with atomics = 0 are ignored here.
    """
    rs = [r for r in rows if r["machine"] == machine and is_default(r)
          and r["variant"] in ("jul", "hyb") and r["atomics"] > 0 and r["rounds"] > 0]
    if not rs:
        print(f"skip atomics_{machine}: no instrumented jul/hyb rows yet")
        return
    t = max(pick_threads(rs, threads, f"atomics_{machine}"))
    missing = sorted({r["graph"] for r in rs} - {r["graph"] for r in rs if r["threads"] == t})
    if missing:
        print(f"atomics_{machine}: not run at {t:g} threads, left out: {' '.join(missing)}")
    rs = [r for r in rs if r["threads"] == t]
    graphs = sorted({r["graph"] for r in rs})
    fig, ax = plt.subplots(figsize=(max(6, 1.5 * len(graphs)), 4))
    for i, v in enumerate(["jul", "hyb"]):
        xs, ys = [], []
        for j, g in enumerate(graphs):
            for r in rs:
                if r["graph"] == g and r["variant"] == v:
                    xs.append(j + i * 0.4)
                    ys.append(r["atomics"] / r["rounds"])
        ax.bar(xs, ys, 0.4, label=v)
    ax.set_xticks([j + 0.2 for j in range(len(graphs))])
    ax.set_xticklabels(graphs, rotation=20)
    ax.set(ylabel="atomics per round", yscale="log", title=f"{machine}: B1 vs C1 atomics ({t:g} threads)")
    ax.legend(fontsize=8)
    save(fig, outdir, f"atomics_{machine}.png")


def fig_sched(rows, machine, outdir, threads):
    """Figure 4: for each (graph, variant), a 3x2 grid of schedule x
    decomposition coloured by time, with the imbalance ratio written in
    each cell. Uses the largest selected thread count, and every other
    setting (ch, nb, M, th) at its default, so a chunk sweep doesn't
    overwrite a cell."""
    scheds, decs = ["static", "dynamic", "guided"], ["vtx", "edge"]
    rs = [r for r in rows if r["machine"] == machine and r["variant"] != "bz"
          and is_default(r, "sched", "dec")]
    panels = sorted({(r["graph"], r["variant"]) for r in rs})
    # Only worth a heatmap if more than one schedule/decomposition was run.
    panels = [p for p in panels
              if len({(r["sched"], r["dec"]) for r in rs if (r["graph"], r["variant"]) == p}) > 1]
    if not panels:
        print(f"skip sched_{machine}: no schedule/decomposition sweep yet")
        return
    # One thread count for the whole figure, so its panels compare.
    top = max(pick_threads([r for r in rs if (r["graph"], r["variant"]) in panels],
                           threads, f"sched_{machine}"))
    left = [p for p in panels if not any(r["threads"] == top for r in rs
                                         if (r["graph"], r["variant"]) == p)]
    if left:
        print(f"sched_{machine}: not run at {top:g} threads, left out: "
              + " ".join(f"{g}/{v}" for g, v in left))
    panels = [p for p in panels if p not in left]
    fig, axes = grid(len(panels))
    for ax, (g, v) in zip(axes, panels):
        pts = [r for r in rs if r["graph"] == g and r["variant"] == v]
        cell = {(r["sched"], r["dec"]): r for r in pts if r["threads"] == top}
        data = [[cell[(s, d)]["median_s"] if (s, d) in cell else float("nan") for d in decs]
                for s in scheds]
        im = ax.imshow(data, cmap="viridis_r")      # darker = slower
        for i, s in enumerate(scheds):
            for j, d in enumerate(decs):
                if (s, d) in cell:
                    c = cell[(s, d)]
                    # Black text on a pale box stays readable on light and dark cells.
                    ax.text(j, i, f"{c['median_s']:.3g}s\nimb {c['imb']:.2f}",
                            ha="center", va="center", fontsize=7,
                            bbox=dict(facecolor="white", alpha=0.7, lw=0))
        ax.set_xticks(range(len(decs)))
        ax.set_xticklabels(decs)
        ax.set_yticks(range(len(scheds)))
        ax.set_yticklabels(scheds)
        ax.set_title(f"{g} {v} ({int(top)} threads)", fontsize=9)
        fig.colorbar(im, ax=ax, label="time (s)")
    save(fig, outdir, f"sched_{machine}.png")


def fig_tau(rows, machine, outdir, threads):
    """E3: time vs hub threshold th for C1 (hyb) and B2 (smp)."""
    rs = [r for r in rows if r["machine"] == machine and r["variant"] in ("hyb", "smp")
          and is_default(r, "th")]
    graphs = sorted({r["graph"] for r in rs if len({x["th"] for x in rs if x["graph"] == r["graph"]}) > 1})
    if not graphs:
        print(f"skip tau_{machine}: no threshold sweep yet")
        return
    # One thread count for the whole figure, so its panels compare.
    top = max(pick_threads([r for r in rs if r["graph"] in graphs], threads, f"tau_{machine}"))
    fig, axes = grid(len(graphs))
    for ax, g in zip(axes, graphs):
        for v in ("hyb", "smp"):
            line = sorted((r["th"], r["median_s"], r["min_s"], r["max_s"]) for r in rs
                          if r["graph"] == g and r["variant"] == v and r["threads"] == top)
            if not line:
                continue
            xs, ys, lo, hi = zip(*line)
            ax.errorbar(xs, ys, yerr=whiskers(ys, lo, hi), marker="o", capsize=3,
                        label=f"{v} ({int(top)} thr)")
        # th values double (4, 8, 16, ...), so a base-2 log axis spaces them
        # evenly; label the exact values that were run.
        ths = sorted({r["th"] for r in rs if r["graph"] == g})
        ax.set_xscale("log", base=2)
        ax.minorticks_off()
        ax.set_xticks(ths)
        ax.set_xticklabels([f"{t:g}" for t in ths])
        ax.set(title=g, xlabel="th (multiple of average degree)", ylabel="median time (s)")
        ax.legend(fontsize=8)
    save(fig, outdir, f"tau_{machine}.png")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("csv", nargs="+", help="CSV files written by run.sh")
    ap.add_argument("-o", default="results/plots", help="output folder (default results/plots)")
    ap.add_argument("-t", default="1 8",
                    help='thread counts to compare variants at, quoted list (default "1 8")')
    a = ap.parse_args()

    rows = load(a.csv)
    if not rows:
        sys.exit("plot.py: no valid=1 rows in " + " ".join(a.csv))
    os.makedirs(a.o, exist_ok=True)
    threads = [float(t) for t in a.t.split()]
    for machine in sorted({r["machine"] for r in rows}):
        fig_speedup(rows, machine, a.o)
        for fig in (fig_time, fig_atomics, fig_sched, fig_tau):
            fig(rows, machine, a.o, threads)


if __name__ == "__main__":
    main()
