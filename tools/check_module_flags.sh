#!/bin/sh
# Story 1.3: every gcc invocation takes OFS_MODULE_FLAGS, and only the toolchain file spells the six; scripts that only name gcc are exempt (named_only below).
cd "$(dirname "$0")/.." || exit 1
fail=0
spelled=$(grep -rnE -- '-f(no-)?(wrapv|strict-aliasing|delete-null-pointer-checks)|-mfpmath|-ffp-contract|-fexcess-precision' \
    cmake CMakeLists.txt tools/*.py tools/*.sh tools/ofs | grep -v '^cmake/toolchains/win32-retail.cmake:' | grep -v '^tools/check_module_flags.sh:')
[ -z "$spelled" ] || { echo "spells a module flag itself:"; echo "$spelled"; fail=1; }
bare=$(grep -n 'mingw32-gcc ' cmake/steps/*.cmake cmake/targets.cmake | grep -v 'mingw32-gcc @MODULE_FLAGS@ ')
[ -z "$bare" ] || { echo "gcc without @MODULE_FLAGS@:"; echo "$bare"; fail=1; }
# name gcc without running it, so they need no module_flags (verified 2026-12-13):
# tools/check_break_selectors.py:8,76 - docstring and shim-name list only; its checks fail if a shim ever logs a launch
# tools/check_codegen_overrides.py:25,34,60,129-152 - name held in GCC to scan build recipes; imports no subprocess
# tools/private_workers.py:836 - preflight shutil.which prerequisite check; no launch takes gcc in argv
named_only="tools/check_break_selectors.py tools/check_codegen_overrides.py tools/private_workers.py"
nopy=$(grep -L 'module_flags' $(grep -l 'mingw32-gcc' tools/*.py))
for p in $nopy; do
    case " $named_only " in
        *" $p "*) nopy=$(printf '%s\n' "$nopy" | grep -vxF "$p") ;;
    esac
done
[ -z "$nopy" ] || { echo "Python gcc site without module_flags:"; echo "$nopy"; fail=1; }
[ $fail = 0 ] && echo "module flags: every site takes OFS_MODULE_FLAGS"
exit $fail
