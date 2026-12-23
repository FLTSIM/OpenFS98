#!/usr/bin/env bash
# Each of our modules alone in a retail game, comparing what its Linkage functions leave in
# the registers with what retail's left: tools/reg_contracts.py says how to read the result.
# Without sound, since a crash's timing would otherwise change which calls happen.
#
#   tools/reg_contracts.sh [module...]     default every module, SIM1 and the English DLLs, less those in `unreached`
#
# Exit 0: in every module at least one slot was compared, each requested flight ran and matched retail's frames, retail
# called no slot that ours did not, and no register that retail keeps was lost. NOT CHECKED modules are not passes.
#
# REG_CONTRACTS_RUNS   flight:scenario pairs, - for no input
# REG_CONTRACTS_JOBS   runs at once (default 8; each is three games)
# REG_CONTRACTS_PASSES (default 300)
# REG_CONTRACTS_OUT    output directory (default bin/reg-contracts)
set -uo pipefail
cd "$(dirname "$0")/.."
runs=${REG_CONTRACTS_RUNS:-PARIS:controls LEARLON:avionics NEWYORK:views KAUAI:-}
jobs=${REG_CONTRACTS_JOBS:-8}
passes=${REG_CONTRACTS_PASSES:-300}
out=$(realpath -m "${REG_CONTRACTS_OUT:-bin/reg-contracts}")
modules=("$@")
for m in "${modules[@]}"; do    # an unknown name would fly retail against retail
    tr ' ' '\n' <<<"SIM1 $(tools/modules.sh modules-of) $(tools/modules.sh english-modules-of)" | grep -qxF -e "$m" ||
        { echo "no module $m to check" >&2; exit 2; }
done
rm -rf "$out"; mkdir -p "$out/scripts"
python3 -B tools/fly_scripts.py "$out/scripts"
if [ ${#modules[@]} -eq 0 ]; then
    # the default flights call no slot of these; named on the command line, they fail for that
    unreached=" ADVDRV WORLD ALERTS HELP SIM VIEWS MP_DIALOG OPTIONS "
    for m in $(tools/modules.sh modules-of) SIM1 $(tools/modules.sh english-modules-of); do
        [[ $unreached == *" $m "* ]] || modules+=("$m")
    done
    echo "NOT CHECKED (the default flights call none of their slots):$unreached"
fi
english=" $(tools/modules.sh english-modules-of) "

one() {     # module flight:scenario
    local m=$1 flight=${2%%:*} scenario=${2##*:} dir args verdict
    dir=$out/$m/$flight
    args=("Situatio\\$flight.STN" "$passes")
    [ "$scenario" = - ] || args+=("$out/scripts/$scenario.txt")
    mkdir -p "$out/$m"
    if [ "$m" = SIM1 ]; then export HG2D_FRAMES_SIM1=$PWD/bin/SIM1.sim; else unset HG2D_FRAMES_SIM1; fi
    FRAMELOCK_REGS=1 HG2D_FRAMES_ONLY=$m HG2D_FRAMES_NOSOUND=1 HG2D_FRAMES_OUT=$dir \
        HG2D_FRAMES_DISPLAY=:$((150 + ${SLOT:-0})) HG2D_FRAMES_TIMEOUT=250 \
        tools/hg2d_frames.sh "${args[@]}" >"$dir.txt" 2>&1
    case $? in 0) verdict=same ;; 1) verdict=DIVERGED ;; *) verdict=NO-VERDICT ;; esac
    echo "$m $flight $verdict $(grep -a 'retail against ours' "$dir.txt" | cut -c24-60)" >>"$out/$m/runs"
    rm -rf "$dir/prefix" "$dir"/*/game.log "$dir"/*/frames.log "$dir"/*/*.png
}
export -f one
export out passes

for m in "${modules[@]}"; do for r in $runs; do echo "$m $r"; done; done |
    xargs -P "$jobs" --process-slot-var=SLOT -L1 bash -c 'one "$1" "$2"' _

status=0
for m in "${modules[@]}"; do
    if [[ " SIM1$english" == *" $m "* ]]; then name=$m; else name=$(tools/modules.sh installed-name-of "$m"); name=${name%.*}; name=${name^^}; fi
    pairs=()
    echo "=== $m"
    for r in $runs; do
        flight=${r%%:*}
        verdicts=$(grep "^$m $flight " "$out/$m/runs")
        [[ $verdicts == "$m $flight same "* && $verdicts != *$'\n'* ]] || { echo "FLIGHT $flight: ${verdicts:-no verdict}" | cut -c1-90; status=1; }
        if [ -s "$out/$m/$flight/retail-a/regs.txt" ] && [ -s "$out/$m/$flight/ours/regs.txt" ]; then
            pairs+=("$out/$m/$flight/retail-a/regs.txt" "$out/$m/$flight/ours/regs.txt")
        else
            echo "FLIGHT $flight: no register log"; status=1
        fi
    done
    python3 -B tools/reg_contracts.py "${pairs[@]}" --module "$name" || status=1
done
exit $status
