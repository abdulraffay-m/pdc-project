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
    # SNAP's server caps the speed of each connection: we measured 5-9 KB/s
    # for one connection but ~120 KB/s for six together, while the same
    # line got ~890 KB/s from a CDN. So when aria2c is installed
    # (sudo apt install aria2) the file is split over up to 16 connections,
    # and -c resumes an interrupted download. -k 1M matters: by default
    # aria2 never splits into pieces under 20 MB, so the 10-21 MB files
    # would still get one connection (measured: 1 connection, ~3 KB/s
    # without it; 10 connections, ~180 KB/s with it). Otherwise plain wget,
    # which works everywhere but is slow from SNAP.
    if command -v aria2c >/dev/null; then
        aria2c -c -x 16 -s 16 -k 1M --console-log-level=warn --summary-interval=0 \
            --download-result=hide -d data -o "$name.txt.gz.part" "${url[$name]}"
    else
        wget -q --show-progress -O "$out.gz.part" "${url[$name]}"
    fi
    gzip -t "$out.gz.part"                    # a truncated download stops here
    gunzip -c "$out.gz.part" > "$out.part"
    mv "$out.part" "$out"
    rm "$out.gz.part"
    echo "wrote $out"
done
