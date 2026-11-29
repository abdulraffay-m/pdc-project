#!/usr/bin/env bash
# Benchmark sweep (task T7). Runs bin/kcore over every combination of the
# lists below and appends one CSV row per run to a results file.
#
#   KCORE_MACHINE=hadeed scripts/run.sh -o results/e1_hadeed.csv \
#       -g "data/roadNet-CA.txt data/web-Google.txt" -a "bz jul" -t "1 2 4 8 12"
#
# Every option takes a space-separated list (quote it), and the sweep is the
# full cross product of all lists, so one call covers one experiment in
# vault/06 Experiments/Experiment Plan.md:
#   -g graphs   (default: every data/*.txt)
#   -a variants (default: "bz")
#   -t threads  (default: "1 2 4 8")
#   -s schedules static|dynamic|guided (default: "static")
#   -ch chunk sizes for schedule(runtime), 0 = OpenMP's default (default: "0").
#       Sweep it only with -d vtx -s dynamic, e.g. -ch "0 64 1024" (Decision
#       Log, 2026-11-28): with -d edge a chunk counts edge pieces, not vertices
#   -d decompositions vtx|edge (default: "vtx")
#   -th thresholds (default: "16")
#   -r repeats per run, a single number (default: 5; the driver reports the
#      median, and the fastest and slowest repeat as min_s and max_s)
#   -x extra flags passed unchanged to every run, e.g. "-nb 64 -M 1024"
#   -o output CSV (default: results/run.csv)
#
# Rules this script enforces:
#   - KCORE_MACHINE must be set, because every row has to say which laptop
#     it ran on (Experiment Plan) and the hostname isn't one of our names.
#   - The header is written only when the output file is new, so several
#     calls can append to one file. A file with a different header is
#     refused rather than appended to.
#   - A wrong answer (driver exit 1) keeps its row, with valid=0, so the bug
#     stays visible, and the sweep goes on. plot.py drops valid=0 rows.
#   - A variant that isn't built yet (exit 2) is skipped with a warning.
#   - Fair comparisons (Decision Log, 2026-11-29): for each configuration the
#     variants run back to back, and their order is reversed on every other
#     configuration, so heat or background load can't keep favouring one
#     variant. Threads are pinned (OMP_PROC_BIND=close, OMP_PLACES=threads)
#     unless you set those variables yourself.

set -u

out=results/run.csv
graphs=""
algos="bz"
threads="1 2 4 8"
scheds="static"
chs="0"
decs="vtx"
ths="16"
reps=5
extra=""

while [ $# -gt 0 ]; do
    [ $# -ge 2 ] || { echo "run.sh: $1 needs a value" >&2; exit 2; }
    case "$1" in
        -o)  out=$2 ;;
        -g)  graphs=$2 ;;
        -a)  algos=$2 ;;
        -t)  threads=$2 ;;
        -s)  scheds=$2 ;;
        -ch) chs=$2 ;;
        -d)  decs=$2 ;;
        -th) ths=$2 ;;
        -r)  reps=$2 ;;
        -x)  extra=$2 ;;
        *)   echo "run.sh: unknown option $1 (see the comment at the top)" >&2; exit 2 ;;
    esac
    shift 2
done

if [ -z "${KCORE_MACHINE:-}" ]; then
    echo "run.sh: set KCORE_MACHINE to raffay, ibrahim or hadeed first" >&2
    exit 2
fi
export KCORE_MACHINE

# Pin threads to logical CPUs, next to each other. Measured on a 6-core /
# 12-thread laptop: 12 unpinned threads were slower and noisier (median
# 0.73 s) than pinned (0.61 s). A value you set yourself is kept.
export OMP_PROC_BIND=${OMP_PROC_BIND:-close} OMP_PLACES=${OMP_PLACES:-threads}

if [ -z "$graphs" ]; then
    graphs=$(ls data/*.txt 2>/dev/null)
    [ -n "$graphs" ] || { echo "run.sh: no graphs given and data/*.txt is empty" >&2; exit 2; }
fi

# Always benchmark a fresh optimised build, never a stale binary.
make -s bin/kcore || exit 2

# Must match the row printed by src/main.cpp (Interfaces.md, "Driver CLI").
header="graph,n,m,machine,variant,threads,sched,ch,dec,nb,M,th,rounds,atomics,imb,t_edge,t_bkt,median_s,valid,min_s,max_s"
mkdir -p "$(dirname "$out")"
if [ ! -s "$out" ]; then
    echo "$header" > "$out"
elif [ "$(head -n 1 "$out" | tr -d '\r')" != "$header" ]; then
    # A file from an older run.sh (fewer columns): appending would put rows
    # under a header that doesn't match them, and plot.py would read them
    # shifted.
    echo "run.sh: $out has a different header (older run.sh?); use a new -o file" >&2
    exit 2
fi

total=0; bad=0; skipped=0
# The variant list in reverse, for every other configuration.
algos_rev=$(for a in $algos; do echo "$a"; done | tac | tr '\n' ' ')
config=0
for g in $graphs; do
  for t in $threads; do
    for s in $scheds; do
     for ch in $chs; do
      for d in $decs; do
        for th in $ths; do
          # Variants innermost, in alternating order (see the rules above).
          if [ $((config % 2)) -eq 0 ]; then order=$algos; else order=$algos_rev; fi
          config=$((config + 1))
          for a in $order; do
            # $extra is left unquoted on purpose so "-nb 64 -M 1024" splits into flags.
            row=$(./bin/kcore -g "$g" -a "$a" -t "$t" -s "$s" -ch "$ch" -d "$d" -th "$th" -r "$reps" $extra)
            status=$?
            total=$((total + 1))
            case $status in
                0) echo "$row" >> "$out"
                   echo "ok   $row" >&2 ;;
                1) echo "$row" >> "$out"
                   bad=$((bad + 1))
                   echo "WRONG ANSWER (kept with valid=0): $g $a t=$t s=$s ch=$ch d=$d th=$th" >&2 ;;
                *) skipped=$((skipped + 1))
                   echo "skip $g $a t=$t s=$s ch=$ch d=$d th=$th (driver exit $status)" >&2 ;;
            esac
          done
        done
      done
     done
    done
  done
done

echo "run.sh: $total runs, $bad wrong, $skipped skipped -> $out" >&2
[ $bad -eq 0 ]
