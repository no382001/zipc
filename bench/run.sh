#!/bin/sh
set -eu
ZIP=${ZIP:-build/zip-bench}
RUNS=${RUNS:-7}
mkdir -p build/bench

measure() {
  ./zipc "bench/$1.pl" "build/bench/$1.bin" 2>/dev/null
  perf stat -r "$RUNS" -x, -e task-clock,instructions:u "$ZIP" "build/bench/$1.bin" 2>&1 >/dev/null |
    awk -F, '/task-clock/ { ms = $1 } /instructions/ { ins = $1 } END { print ms, ins }'
}

set -- $(measure nrev) $(measure nrev_call)
awk -v dms="$1" -v dins="$2" -v cms="$3" -v cins="$4" 'BEGIN {
  print "| nrev 300, 200 times | time | instructions |"
  print "|---|---|---|"
  printf "| direct | %.1f ms | %.1fM |\n", dms, dins / 1e6
  printf "| every call through $call/1 | %.1f ms | %.1fM |\n", cms, cins / 1e6
  printf "| ratio | %.2fx | %.2fx |\n", cms / dms, cins / dins
}'
