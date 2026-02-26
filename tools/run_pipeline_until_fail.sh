#!/usr/bin/env bash
set -euo pipefail

i=0
while true; do
  i=$((i+1))
  echo "=== pipeline run #$i ==="

  python3 pipeline.py --config conf.ndjson || {
    rc=$?
    echo "=== TLC failed (pipeline exit code $rc) on run #$i ==="
    exit "$rc"
  }
done
