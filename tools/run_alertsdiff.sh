#!/bin/bash
# Dedicated Wine state: never shares the game's prefix or other harness output.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
# A bad break selection is exit 2 before the lock, the prefix and any provenance (Cleanup 5b).
python3 -B tools/break_select.py --wrapper run_alertsdiff.sh "$@" || exit $?
export WINEPREFIX="$PWD/bin/alerts-diff/wineprefix"
export WINEARCH=win32
export WINEDEBUG=-all
mkdir -p -- "$WINEPREFIX"
exec 9>bin/alerts-diff/wine.lock
flock 9
if [[ "${1:-}" == --breaks ]]; then
    exec python3 -B tools/alerts_breaks.py "${2:-2000}"
fi
if [[ "${1:-}" == --object-breaks ]]; then
    exec python3 -B tools/alerts_object_breaks.py "${2:-2000}"
fi
if [[ "${1:-}" == --ui-breaks ]]; then
    exec python3 -B tools/alerts_ui_breaks.py
fi
if [[ "${1:-}" == --objects ]]; then
    exec timeout 180s wine bin/alerts-diff/alertsobjectsdiff.exe "${2:-20000}" "${3:-0x587a41e9}" "${4:-normal}"
fi
if [[ "${1:-}" == --events-unwind ]]; then
    exec timeout 180s wine bin/alerts-diff/alertseventsdiff.exe "${2:-20000}" "${3:-0x41e2753b}" unwind
fi
if [[ "${1:-}" == --ui ]]; then
    exec timeout 360s wine bin/alerts-diff/alertsuidiff.exe "${2:-bin/alerts-diff/ALERTS_ours.dll}" "${3:-48}"
fi
if [[ "${1:-}" == --smoke ]]; then
    exec python3 -B tools/alerts_smoke.py "${2:-75}"
fi
exec timeout 180s wine bin/alerts-diff/alertseventsdiff.exe "${1:-20000}" "${2:-0x41e2753b}"
