#!/usr/bin/env bash
# Downloads the SNAP graphs listed in vault/06 Experiments/Datasets.md into
# data/ (task T8). data/ is git-ignored: graphs are never committed.
#
#   scripts/get_data.sh                  # every graph except com-Orkut
#   scripts/get_data.sh com-Orkut        # only the graphs named
#
# com-Orkut is opt-in: about 1.8 GB unpacked, so it is only for the 16 GB
# machines (Datasets.md).
#
# Files keep SNAP's edge-list format as they are. load() in src/io.cpp
# already symmetrises, drops self-loops and duplicates, and relabels ids,
# so nothing is converted here. Each graph is saved as data/<name>.txt,
# and the driver uses <name> as the graph column of the CSV.
#
# Safe to rerun: a graph already in data/ is skipped. Downloads and
# unpacking write to a .part file that is renamed only when complete, so
# an interrupted run never leaves a file that looks finished.
#
# Source: J. Leskovec and A. Krevl, SNAP Datasets, http://snap.stanford.edu/data
# (listed in vault/08 Deliverables/Acknowledgements.md).

set -euo pipefail

declare -A url=(
    [roadNet-CA]=https://snap.stanford.edu/data/roadNet-CA.txt.gz
    [com-Youtube]=https://snap.stanford.edu/data/bigdata/communities/com-youtube.ungraph.txt.gz
    [web-Google]=https://snap.stanford.edu/data/web-Google.txt.gz
    [com-LiveJournal]=https://snap.stanford.edu/data/bigdata/communities/com-lj.ungraph.txt.gz
    [com-Orkut]=https://snap.stanford.edu/data/bigdata/communities/com-orkut.ungraph.txt.gz
)
default="roadNet-CA com-Youtube web-Google com-LiveJournal"
names=${*:-$default}

cd "$(dirname "$0")/.."                       # repo root, wherever it is run from
mkdir -p data

for name in $names; do
    if [ -z "${url[$name]:-}" ]; then
        echo "get_data.sh: unknown graph '$name' (known: ${!url[*]})" >&2
        exit 2
    fi
    out=data/$name.txt
    if [ -s "$out" ]; then
        echo "have  $out"
        continue
    fi
    echo "fetch $name"
    wget -q --show-progress -O "$out.gz.part" "${url[$name]}"
    gzip -t "$out.gz.part"                    # a truncated download stops here
    gunzip -c "$out.gz.part" > "$out.part"
    mv "$out.part" "$out"
    rm "$out.gz.part"
    echo "wrote $out"
done
