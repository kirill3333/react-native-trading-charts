#!/usr/bin/env bash
# Run the installed Release example on a physical iPhone. No Metro or external market data.
set -euo pipefail
device="${1:?Pass the iPhone UDID}"
app="${2:?Pass the example bundle identifier}"
out="${3:?Pass a new output directory}"
mkdir -p "$out"
for i in $(seq 1 "${4:-5}"); do
  run="$(uuidgen)"
  file="$out/$i.json"
  if [[ -e "$file" ]]; then echo "Already exists: $file" >&2; exit 1; fi
  xcrun devicectl device process launch --device "$device" --terminate-existing \
    --environment-variables "{\"CHART_METAL_BENCHMARK\":\"$run\",\"CHART_METAL_EAGER\":\"${CHART_METAL_EAGER:-0}\"}" "$app"
  sleep 7
  for attempt in {1..12}; do
    tmp="$out/$run-$attempt.json"
    if xcrun devicectl device copy from --device "$device" --domain-type appDataContainer \
      --domain-identifier "$app" --source Documents/ChartBenchmark.json --destination "$tmp" >/dev/null &&
      python3 - "$tmp" "$run" <<'PY'
import json, sys
from statistics import median
with open(sys.argv[1]) as f:
    data = json.load(f)
if data['run'] != sys.argv[2]:
    sys.exit(1)
assert len(data["intervalMs"]) == 120 and len(data["initMs"]) == 11 and data["gpuMs"]
print("first / repeat median / first presented / GPU median (ms), thermal:",
      data["initMs"][0], median(data["initMs"][1:]), data["presentMs"][0] or "unavailable",
      median(data["gpuMs"]), data["thermal"])
PY
    then
      mv "$tmp" "$file"
      break
    fi
    rm -f "$tmp"
    sleep 1
  done
  test -s "$file" || { echo "No complete report for run $run" >&2; exit 1; }
done
