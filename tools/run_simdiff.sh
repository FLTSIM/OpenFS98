#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
# A bad break selection is exit 2 before the lock, the prefix and any provenance (Cleanup 5b).
python3 -B tools/break_select.py --wrapper run_simdiff.sh "$@" || exit $?
export WINEPREFIX="$PWD/bin/sim-diff/wineprefix"
export WINEARCH=win32
export WINEDEBUG=-all
mkdir -p -- "$WINEPREFIX"
exec 9>bin/sim-diff/wine.lock
flock 9
if [[ "${1:-}" == --ui-breaks ]]; then
    exec python3 -B tools/sim_ui_breaks.py "${@:2}"
fi
if [[ "${1:-}" == --ui ]]; then
    exec timeout 360s wine bin/sim-diff/simuidiff.exe "${2:-bin/sim-diff/SIM_ours.dll}" "${3:-30}"
fi
if [[ "${1:-}" == --smoke ]]; then
    exec python3 -B tools/sim_smoke.py "${2:-75}"
fi
if [[ "${1:-}" == --breaks ]]; then
    wineserver -p60
    exec python3 -B tools/sim_breaks.py "${2:-100}" "${@:3}"
fi
exec timeout 300s wine bin/sim-diff/simdiff.exe "${1:-20000}" "${2:-0x73a915e2}" "${3:-normal}"
