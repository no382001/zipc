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

set -- $(measure nrev) $(measure nrev_terms) $(measure nrev_call)
awk -v ams="$1" -v ains="$2" -v bms="$3" -v bins="$4" -v cms="$5" -v cins="$6" 'BEGIN {
  print "| nrev 300, 200 times | time | instructions |"
  print "|---|---|---|"
  printf "| direct calls | %.1f ms | %.1fM |\n", ams, ains / 1e6
  printf "| direct calls, each goal also built by a call to =/2 | %.1f ms (%.2fx) | %.1fM (%.2fx) |\n", bms, bms / ams, bins / 1e6, bins / ains
  printf "| those terms called through $call/1 | %.1f ms (%.2fx) | %.1fM (%.2fx) |\n", cms, cms / ams, cins / 1e6, cins / ains
  printf "| $call/1 against a direct call of the same term | %.2fx | %.2fx |\n", cms / bms, cins / bins
}'
