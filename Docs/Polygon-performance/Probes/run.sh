#!/bin/bash
# Waits until no other benchmark uses the card, runs, and says so when one came in between.
busy() { tasklist 2>/dev/null | grep -qiE '^(current|AQUA|trial|TriangleBench|cl)\.exe'; }
for i in $(seq 1 45); do busy || break; sleep 2; done
busy && { echo "OTHER BENCHMARK STILL RUNS"; exit 3; }
: > busy.txt; (while :; do busy && echo x >> busy.txt; sleep 2; done) & q=$!
nvidia-smi --query-gpu=clocks.gr,clocks.mem,pstate --format=csv,noheader -l 3 > clocks.txt & p=$!
echo "## $*"; timeout 100 ./lab.exe "$@" 2>&1; kill $p $q 2>/dev/null
echo "clocks: $(tail -n +2 clocks.txt | uniq -c | sort -rn | head -3 | tr '\n' ';') overlap samples: $(wc -l < busy.txt)"
