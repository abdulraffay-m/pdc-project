#!/usr/bin/env bash
# Final experiment sweep (task T9). Every machine runs this same script, so
# the three laptops produce the same set of rows and the plots compare:
#
#   KCORE_MACHINE=raffay scripts/t9.sh            # all experiments
#   KCORE_MACHINE=raffay scripts/t9.sh E3 E5      # only some
#   KCORE_MACHINE=raffay T9_PASS=2 scripts/t9.sh E2 E1   # second pass
#
# Each experiment of vault/06 Experiments/Experiment Plan.md becomes one call
# (or a few) of scripts/run.sh, written to results/t9/<machine>/<exp>.csv.
# The grid sizes are a time budget: on the 7.3 GB laptop the whole set takes
# about 3.5 hours, almost all of it loading graphs (every run.sh row is a
# fresh process that reloads its graph; com-LiveJournal takes ~40 s).
#
# Rules:
#   - Only graphs present in data/ are used; a missing one is reported and
#     skipped (com-Orkut exists only on the 16 GB laptops).
#   - A graph that would not fit in memory is skipped: peak memory was
#     measured at about 4x the file size (rmat-22: 0.9 GB file, 3.6 GB peak),
#     and a run that swaps measures the disk, not the algorithm.
#   - An experiment is written to <exp>.csv.part and renamed to <exp>.csv
#     only when it finishes. A finished experiment is skipped on the next
#     call, so after an interruption just run the script again; the
#     unfinished one starts over.
#   - Most important first (E2c, E2, E1, ...), so an interrupted night still
#     leaves the headline comparison.

set -u
cd "$(dirname "$0")/.."

if [ -z "${KCORE_MACHINE:-}" ]; then
    echo "t9.sh: set KCORE_MACHINE to raffay, ibrahim or hadeed first" >&2
    exit 2
fi
export KCORE_MACHINE

# T9_PASS=2 writes a second, separate pass (results/t9/<machine>/pass2/):
# the Experiment Plan runs the headline experiments twice, since separate
# processes vary more than the repeats inside one.
dir=results/t9/$KCORE_MACHINE${T9_PASS:+/pass$T9_PASS}
mkdir -p "$dir"
log=$dir/t9.log
mem_kb=$(awk '/MemTotal/{print $2}' /proc/meminfo)

# graphs NAME...: the data/ paths of the named graphs that exist and fit in
# memory, with a note in the log for each one left out.
graphs() {
    local out="" f size_kb
    for name in "$@"; do
        f=data/$name.txt
        if [ ! -s "$f" ]; then
            echo "t9.sh: $name not in data/, skipped" >> "$log"; continue
        fi
        size_kb=$(( $(stat -c %s "$f") / 1024 ))
        if [ $((4 * size_kb)) -gt $((mem_kb * 6 / 10)) ]; then
            echo "t9.sh: $name needs ~$((4 * size_kb / 1024)) MB, more than 60% of this machine's memory, skipped" >> "$log"
            continue
        fi
        out="$out $f"
    done
    echo "$out"
}

# th36 NAME: the -th that makes tau = 20000, #36's degree threshold
# (tau = th * 2m/n, so th = 20000 * n / 2m). n and m come from a row
# already measured for that graph; if there is none, from one quick run.
th36() {
    local nm
    nm=$(cat "$dir"/*.csv "$dir"/*.part 2>/dev/null | awk -F, -v g="$1" '$1==g {print $2, $3; exit}')
    if [ -z "$nm" ]; then
        nm=$(./bin/kcore -g "data/$1.txt" -a bz -r 1 | awk -F, '{print $2, $3}')
    fi
    echo "$nm" | awk '{printf "%.4f", 20000 * $1 / (2 * $2)}'
}

# run EXP -g GRAPHS ARGS...: one run.sh call appending to EXP's .part file.
# With no graphs left it does nothing: run.sh would otherwise fall back to
# every graph in data/.
run() {
    local exp=$1; shift
    if [ -z "$(echo "$2" | tr -d ' ')" ]; then
        echo "=== $exp: no graphs for this call, skipped" >> "$log"; return
    fi
    echo "=== $exp: run.sh $*" >> "$log"
    scripts/run.sh -o "$dir/$exp.csv.part" "$@" 2>> "$log"
}

snap="roadNet-CA com-Youtube web-Google com-LiveJournal"
rmat="rmat-20-skew rmat-20-flat rmat-21-skew rmat-21-flat rmat-22-skew rmat-22-flat"

E2c() {  # control: counting switched off, B2 and C1 must match B1
    run E2c -g "$(graphs rmat-20-skew com-LiveJournal)" -a "jul smp hyb" -t "1 8" -th 1e9
}
E2() {   # B1 vs B2 vs C1 (C1 at the default th = 16)
    run E2 -g "$(graphs star-1m $rmat $snap com-Orkut)" -a "jul smp hyb" -t "1 8 12" -d "vtx edge"
}
E1() {   # does B1 scale? B0 once at 1 thread (it is sequential), B1 at all counts
    local g; g=$(graphs $snap com-Orkut rmat-21-skew rmat-21-flat)
    run E1 -g "$g" -a bz -t 1
    run E1 -g "$g" -a jul -t "1 2 4 8 12"
}
E3() {   # threshold sweep, plus B2 with #36's own degree threshold
    local name g
    run E3 -g "$(graphs rmat-21-skew web-Google com-LiveJournal)" -a "smp hyb" -t 8 -th "4 8 16 32 64"
    for name in rmat-21-skew web-Google com-LiveJournal; do
        g=$(graphs $name); [ -n "$g" ] || continue
        run E3 -g "$g" -a smp -t 8 -th "$(th36 $name)"
    done
}
E4() {   # schedule x decomposition, then the chunk sweep (vtx + dynamic only)
    local g; g=$(graphs roadNet-CA com-LiveJournal com-Orkut)
    run E4 -g "$g" -a "jul smp hyb" -t "8 12" -s "static dynamic guided" -d "vtx edge"
    run E4 -g "$g" -a "jul smp hyb" -t 8 -s dynamic -d vtx -ch "64 1024"
}
E5() {   # bucket window n_B and block size M, B1 only
    local g nb M; g=$(graphs com-LiveJournal rmat-21-skew)
    for nb in 16 32 64 128 256; do
        for M in 1024 2048 4096; do
            run E5 -g "$g" -a jul -t 8 -x "-nb $nb -M $M"
        done
    done
}

exps=${*:-"E2c E2 E1 E3 E4 E5"}
make -s bin/kcore || exit 2
echo "t9.sh: $(date) machine=$KCORE_MACHINE experiments: $exps" >> "$log"
for e in $exps; do
    case $e in E1|E2|E2c|E3|E4|E5) ;; *) echo "t9.sh: unknown experiment $e" >&2; exit 2 ;; esac
    if [ -s "$dir/$e.csv" ]; then
        echo "t9.sh: $e already done ($dir/$e.csv), skipped" | tee -a "$log" >&2; continue
    fi
    rm -f "$dir/$e.csv.part"
    echo "t9.sh: $(date +%H:%M) starting $e" | tee -a "$log" >&2
    $e
    if [ ! -s "$dir/$e.csv.part" ]; then
        echo "t9.sh: $e produced no rows (no graphs?), see $log" | tee -a "$log" >&2; continue
    fi
    mv "$dir/$e.csv.part" "$dir/$e.csv"
    echo "t9.sh: $(date +%H:%M) finished $e: $(($(wc -l < "$dir/$e.csv") - 1)) rows" | tee -a "$log" >&2
done
echo "t9.sh: all done. Wrong answers: $(grep -c 'WRONG ANSWER' "$log")" | tee -a "$log" >&2
