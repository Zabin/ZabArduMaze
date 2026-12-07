#!/usr/bin/env bash
# Runs the Monte Carlo playtest experiments (see test/montecarlo.cpp) in
# parallel and writes the report.
#
#   tools/mc_run.sh            full set (about 15 minutes on 4 cores)
#   RUNS=500 tools/mc_run.sh   quicker, smaller samples
#
# Output: build/mc/*.csv, build/mc/gen.csv, build/mc/report.md, report.json
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$ROOT/build/mc
RUNS=${RUNS:-5000}          # experiment A, per bot and mode
UPG_RUNS=${UPG_RUNS:-2000}  # experiment D, per upgrade
FOG_RUNS=${FOG_RUNS:-2000}  # player bot with fog of war
GEN=${GEN:-100000}          # experiment F, floors per depth
JOBS=${JOBS:-$(nproc)}

make -s -C "$ROOT/test" mc
MC=$ROOT/test/mc
mkdir -p "$OUT"
rm -f "$OUT"/*.csv

{
  # A/B/C/E/G: every bot in every mode.
  for bot in wanderer runner player; do
    for diff in 0 1 2; do
      echo "--runs $RUNS --diff $diff --bot $bot --out $OUT/A_${bot}_${diff}"
    done
  done
  # Fog of war: how much does map knowledge flatter the player bot?
  for diff in 1 2; do
    echo "--runs $FOG_RUNS --diff $diff --bot player --fog --out $OUT/fog_player_${diff}"
  done
  # D: start with each upgrade (and none, as the baseline) at 1x.
  for u in none bombs wide spread pierce cluster remote kick heal shield torch; do
    echo "--runs $UPG_RUNS --diff 1 --bot player --start-upg $u --out $OUT/D_$u"
  done
} | xargs -P "$JOBS" -I{} sh -c "$MC {}"

"$MC" --gen "$GEN" > "$OUT/gen.csv" 2> "$OUT/gen.log"
python3 "$ROOT/tools/mc_report.py" "$OUT"
