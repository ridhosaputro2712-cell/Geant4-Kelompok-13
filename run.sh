#!/usr/bin/env bash
set -eo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
ROOT="$PWD"
G4_INSTALL="${G4_INSTALL:-$HOME/Geant4/install}"
if [[ ! -x "$ROOT/build/emshower" ]]; then
  echo "Build dulu: bash build.sh" >&2; exit 1
fi
source "$G4_INSTALL/bin/geant4.sh"
mode="${1:-batch}"
case "$mode" in
  batch|vis|smoke) ;;
  *) echo "Usage: bash run.sh [batch|vis|smoke]" >&2; exit 2;;
esac
mkdir -p "$ROOT/results"
OUT=$(mktemp -d "$ROOT/results/${mode}_$(date +%Y%m%d_%H%M%S)_XXXXXX")
cd "$OUT"
# Relative macro names avoid Geant4 UI parsing paths with spaces.
case "$mode" in
  batch) cp "$ROOT/macros/run.mac" input.mac; "$ROOT/build/emshower" --batch input.mac 2>&1 | tee simulation.log; python3 "$ROOT/analyze.py" . --expected 1000;;
  smoke) sed 's|/run/beamOn 1000|/run/beamOn 3|' "$ROOT/macros/run.mac" > input.mac; "$ROOT/build/emshower" --batch input.mac 2>&1 | tee simulation.log; python3 "$ROOT/analyze.py" . --expected 3;;
  vis) cp "$ROOT/macros/vis.mac" input.mac; "$ROOT/build/emshower" --vis input.mac 2>&1 | tee simulation.log;;
esac
printf '\nFolder hasil: %s\n' "$OUT"
