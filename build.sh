#!/usr/bin/env bash
set -eo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
G4_INSTALL="${G4_INSTALL:-$HOME/Geant4/install}"
if [[ ! -f "$G4_INSTALL/bin/geant4.sh" ]]; then
  echo "Geant4 belum selesai di-install. Jalankan cmake --install ~/Geant4/build dulu." >&2
  exit 1
fi
source "$G4_INSTALL/bin/geant4.sh"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$G4_INSTALL"
cmake --build build -j "${JOBS:-2}"
