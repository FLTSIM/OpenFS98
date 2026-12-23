#!/usr/bin/env bash
# Make a 6.10.446 tree: the reference CD's files with Patch Set 1 (fs98pat1.exe) laid over them.
#
#   tools/extract_446.sh ORIG PATCH OUT
#
# ORIG is orig/ (CD names) or an installed tree from tools/stage_game.py; OUT must not exist,
# and not lie inside an input, links followed; the folder it goes in must exist. It appears only when it is complete.
# The patch's own INF says where each file goes. It uses installed names, so in a tree with
# CD names docs/setup_map.tsv gives the name to replace. orig/ holds no adventures or lessons:
# those are skipped there, and named.
set -euo pipefail
[ $# = 3 ] || { sed -n '2,10p' "$0" >&2; exit 2; }
ORIG=$(realpath -e "$1")
PATCH=$(realpath -e "$2")
OUT=$(realpath -m "$3")
MAP="$(cd "$(dirname "$0")/.." && pwd)/docs/setup_map.tsv"
PATCH_SHA=cd75e73ea8fd209566230b6fa757eef54d93b89e236fd103528347188a420613   # the English fs98pat1.exe
EXE_SHA=f47c124a1ad44475a8a3a5ecbce83f5dc5d6e7dad78cf120b20616738bd99f6a     # the reference FLTSIM98.EXE

sha() { sha256sum < "$1" | cut -d' ' -f1; }
die() { echo "extract_446: $*" >&2; exit 1; }
[ "$(sha "$PATCH")" = $PATCH_SHA ] || die "$PATCH is not the English fs98pat1.exe"
[ "$(sha "$ORIG/FLTSIM98.EXE")" = $EXE_SHA ] || die "$ORIG/FLTSIM98.EXE is not the reference CD's"
dirs=$(find -L "$ORIG" -type d -exec realpath {} +)     # every folder that cp -L will read, wherever a link leads
while IFS= read -r d; do
    case $OUT/ in "$d"/*) die "$OUT is inside an input ($d)" ;; esac
done <<< "$dirs"$'\n'"$PATCH"
[ ! -e "$OUT" ] || die "$OUT exists"

[ -d "$(dirname "$OUT")" ] || die "no folder $(dirname "$OUT")"
work="$(mktemp -d "$OUT.XXXXXX")"                       # beside OUT, so that the last step is a rename
trap 'rm -rf "$work"' EXIT
trap 'exit 1' INT TERM HUP                              # after the running command, or cp would go on writing
tmp=$work/patch new=$work/tree
mkdir "$tmp" "$new"
7z x -y -o"$tmp" "$PATCH" >/dev/null
cp -rL "$ORIG"/. "$new"/
chmod -R u+w "$new"

# the one file under $1 whose path is $2, ignoring case (empty if there is none)
under() { (cd "$1" && find . -type f -ipath "./$2" -print -quit); }

copied=0 skipped=0
while IFS='=' read -r name dest; do
    dest=$(tr '\\' / <<< "$dest")
    from=$(under "$tmp" "$name")
    [ -n "$from" ] || die "the patch has no $name"
    to=$(under "$new" "$dest")
    if [ -z "$to" ]; then
        cd_name=$(tr '\\' / < "$MAP" | awk -F'\t' -v d="$dest" 'tolower($2) == tolower(d) { print $1; exit }')
        [ -z "$cd_name" ] || to=$(under "$new" "$cd_name")
    fi
    if [ -z "$to" ]; then
        case ${dest,,} in
        fs98pat1.txt) to=$dest ;;                       # new: the patch's readme
        adv/*|lessons/*) [ -z "$(find "$new" -maxdepth 1 -iname "${dest%%/*}")" ] || die "no $dest in $ORIG"
                         echo "skipped (no ${dest%%/*}/ in $ORIG): $dest"; skipped=$((skipped + 1)); continue ;;
        *) die "no $dest in $ORIG" ;;
        esac
    fi
    cat "$tmp/$from" > "$new/$to"
    cmp -s "$tmp/$from" "$new/$to" || die "$to was not written"
    echo "$name -> ${to#./}"
    copied=$((copied + 1))
done < <(tr -d '\r' < "$(find "$tmp" -iname fs98pat1.inf)" | sed -n 's/^\([^=;]*\)=%s\\\(.*\)$/\1=\2/p')

[ $((copied + skipped)) = 28 ] || die "$((copied + skipped)) files in the INF, not 28"
mv -nT "$new" "$OUT"
[ ! -e "$new" ] || die "$OUT exists"
echo "extracted to $OUT: $copied files from the patch, $skipped skipped"
