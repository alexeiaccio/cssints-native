#!/bin/sh
# A/B two builds of the same bench, alternately, on one machine. A machine that drifts mid-run - or another job that
# starts half way - then lands on both sides instead of on one, and the report is the median and the p95 of each side's
# own metric rather than a single number. The metric is the first number of the line BENCH_RE matches:
#
#   sh bench-ab.sh 5 "./build/a/app --bench 300" "./build/b/app --bench 300"
#   BENCH_RE='[0-9.]+ ms of raster' sh bench-ab.sh 3 "bun solid/main.ts --scene a.json" "bun solid/main.ts --scene b.json"
set -eu
rounds="${1:?usage: bench-ab.sh <rounds> \"<command A>\" \"<command B>\"}"
a="${2:?usage: bench-ab.sh <rounds> \"<command A>\" \"<command B>\"}"
b="${3:?usage: bench-ab.sh <rounds> \"<command A>\" \"<command B>\"}"
re="${BENCH_RE:-[0-9]+(\.[0-9]+)? ms a frame}"
dir="$(mktemp -d)"
trap 'rm -rf "$dir"' EXIT

run() { # $1: the command, $2: where its sample goes
  line="$(sh -c "$1" 2>&1 | grep -oE "$re" | head -1 || true)"
  [ -n "$line" ] || { echo "bench-ab: no /$re/ in the output of: $1" >&2; exit 1; }
  printf '%s\n' "${line%% *}" >> "$2"
}

i=0
while [ "$i" -lt "$rounds" ]; do
  i=$((i + 1))
  # the order flips every round: the second command of round one is the first of round two
  if [ $((i % 2)) -eq 1 ]; then run "$a" "$dir/a"; run "$b" "$dir/b"
  else run "$b" "$dir/b"; run "$a" "$dir/a"; fi
done

# the samples as they came, so a run that drifted is visible rather than averaged away
for side in a b; do printf '%s: ' "$side"; tr '\n' ' ' < "$dir/$side"; echo; done

report() { # $1: the samples, $2: the label
  sort -n "$1" | awk -v label="$2" '
    function rank(pct) { r = int((pct * NR + 99) / 100); if (r < 1) r = 1; if (r > NR) r = NR; return v[r] }
    { v[NR] = $1 }
    END {
      if (NR == 0) { printf "%s: no sample\n", label; exit }
      printf "%s: median %.3f  p95 %.3f  min %.3f  max %.3f  (n=%d)\n", label, rank(50), rank(95), v[1], v[NR], NR
      exit
    }'
}

report "$dir/a" A
report "$dir/b" B
median() { sort -n "$1" | awk 'function rank(pct) { r = int((pct * NR + 99) / 100); if (r < 1) r = 1; if (r > NR) r = NR; return v[r] } { v[NR] = $1 } END { print rank(50) }'; }
awk -v x="$(median "$dir/a")" -v y="$(median "$dir/b")"   'BEGIN { if (x > 0) printf "B/A at the median: %.3f\n", y / x; else print "B/A: A is 0" }'
