#!/usr/bin/env python3
"""Build isolated source mutations and demand actual SIM1 comparison failures."""
import break_verdict as bv
import break_select
import module_flags
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "bin/sim1-diff"
VECTOR_ASM = '''    __asm__ volatile("fldl %3\\n\\tfstpl (%0)\\n\\tfldl %4\\n\\tfstpl (%1)\\n\\t"
                     "fldl %5\\n\\tfstpl (%2)"
        : : "r"(a), "r"(b), "r"(c), "m"(*(double *)(D + 0x13c8)),
            "m"(*(double *)(D + 0x13b8)), "m"(*(double *)(D + 0x13c0))
        : "st", "memory");'''
CASES = [
    ("descriptor-short", "c", "i < 0x2c", "i < 0x2b", "slot=18", "output/guards"),
    ("descriptor-long", "c", "i < 0x2c", "i < 0x2d", "slot=18", "output/guards"),
    ("descriptor-source", "c", "source = D + 0x1730", "source = D + 0x1731", "slot=18", "output/guards"),
    ("word-wide", "c", "uint16_t value;", "uint32_t value;", "slot=28", "output/guards"),
    ("word-eax-high", "S", "movw %ax, 8(%esp)", "movl %eax, 8(%esp)", "slot=28", "integer registers/ESP"),
    ("scaled-float", "c", "fildl %1", "flds %1", "slot=2c", "output/guards"),
    ("scaled-factor", "c", "scale = 0x1p-15", "scale = 0x1p-14", "slot=2c", "output/guards"),
    ("scaled-ecx", "S", "movl 8(%esp), %ecx", "nop", "slot=2c", "integer registers/ESP"),
    ("vector-order", "c", "D + 0x13c8", "D + 0x13c0", "slot=30", "output/guards"),
    ("vector-bitcopy", "c", VECTOR_ASM,
     "    memcpy(a, D + 0x13c8, 8); memcpy(b, D + 0x13b8, 8); memcpy(c, D + 0x13c0, 8);",
     "slot=30", ("output/guards", "x87")),
    ("vector-edx", "S", "movl 12(%esp), %edx", "movl 8(%esp), %edx", "slot=30", "integer registers/ESP"),
    ("vector-stack", "S", "ret $12", "ret $8", "slot=30", "integer registers/ESP"),
    ("reset-signed", "c", "wide = (uint64_t)value", "wide = (int64_t)(int32_t)value", "slot=34", "complete seeded state"),
    ("reset-clear", "c", "D + 0x13f8", "D + 0x1400", "slot=34", "complete seeded state"),
    ("reset-operation", "c", "fmull %2\\n\\tfldl %1", "faddl %2\\n\\tfldl %1", "slot=34", "complete seeded state"),
    ("wind-source", "c", "D + 0x640", "D + 0x648", "slot=38", "x87"),
]

# The shipped SIM1's Linkage: (name, retail ABI, file, before, after, slot), each `integer registers/ESP`.  An exchanged
# or dropped save is only a break where the C leaves another value in the register today; the others clear it.
REGISTERS = "integer registers/ESP"
SHIPPED = [
    ("native-desc-eax", "on", "sim1_native.c", 'descriptor@4\\n" BACK', 'descriptor@4\\n    popl %edx\\n    popl %ecx\\n    addl $4, %esp\\n"', "slot=18"),
    ("native-desc-ecx", "on", "sim1_native.c", 'descriptor@4\\n" BACK', 'descriptor@4\\n    popl %edx\\n    addl $4, %esp\\n    popl %eax\\n"', "slot=18"),
    ("native-desc-edx", "on", "sim1_native.c", 'descriptor@4\\n" BACK', 'descriptor@4\\n    addl $4, %esp\\n    popl %ecx\\n    popl %eax\\n"', "slot=18"),
    ("native-word-eax-high", "on", "sim1_native.c", "movw %ax, 8(%esp)", "movl %eax, 8(%esp)", "slot=28"),
    ("native-word-ax", "on", "sim1_native.c", "    movw %ax, 8(%esp)\\n", "", "slot=28"),
    ("native-word-ecx", "on", "sim1_native.c", '8(%esp)\\n" BACK', '8(%esp)\\n" BACK "    xorl %ecx, %ecx\\n"', "slot=28"),
    ("native-word-edx", "on", "sim1_native.c", '8(%esp)\\n" BACK', '8(%esp)\\n    addl $4, %esp\\n    popl %ecx\\n    popl %eax\\n"', "slot=28"),
    ("native-scaled-ecx", "on", "sim1_native.c", "    movl 4(%esp), %ecx\\n", "", "slot=2c"),
    ("native-scaled-edx", "on", "sim1_native.c", "    movl 4(%esp), %ecx\\n", "    movl 4(%esp), %ecx\\n    movl %ecx, %edx\\n", "slot=2c"),
    ("native-slot-swap", "on", "sim1_native.c",
     "(uintptr_t)sim1_linkage_scaled, (uintptr_t)sim1_linkage_vector,\n     (uintptr_t)sim1_linkage_reset",
     "(uintptr_t)sim1_linkage_reset, (uintptr_t)sim1_linkage_vector,\n     (uintptr_t)sim1_linkage_scaled", "slot=2c"),
    ("native-vector-ecx", "on", "sim1_native.c", "movl 8(%esp), %ecx", "movl 4(%esp), %ecx", "slot=30"),
    ("native-vector-edx", "on", "sim1_native.c", "movl 12(%esp), %edx", "movl 8(%esp), %edx", "slot=30"),
    ("native-vector-stack", "on", "sim1_native.c", "ret $12", "ret $8", "slot=30"),
    ("native-reset-ecx", "on", "sim1_native.c", '"    popl %edx\\n"\n        "    popl %ecx\\n"', '"    popl %edx\\n"\n        "    addl $4, %esp\\n"', "slot=34"),
    ("native-reset-edx", "on", "sim1_native.c", '"    popl %edx\\n"\n        "    popl %ecx\\n"', '"    addl $4, %esp\\n"\n        "    popl %ecx\\n"', "slot=34"),
    ("native-wind-eax", "on", "sim1_native.c", 'service_wind\\n" BACK', 'service_wind\\n" BACK "    xorl %eax, %eax\\n"', "slot=38"),
    ("native-wind-ecx", "on", "sim1_native.c", 'service_wind\\n" BACK', 'service_wind\\n" BACK "    xorl %ecx, %ecx\\n"', "slot=38"),
    ("native-wind-edx", "on", "sim1_native.c", 'service_wind\\n" BACK', 'service_wind\\n" BACK "    xorl %edx, %edx\\n"', "slot=38"),
    ("off-reset-result", "off", "sim1_small.c", "SF64(0x13f8) = sim1_x87(RF64(0x152e8));\n    return value;",
     "SF64(0x13f8) = sim1_x87(RF64(0x152e8));\n    return value + 1;", "slot=34"),
    ("off-scaled-result", "off", "sim1_small.c", "RF64(0x152f0));\n    return 0;", "RF64(0x152f0));\n    return 1;", "slot=2c"),
]


def run(command, env=None, timeout=60):
    return subprocess.run(command, cwd=ROOT, env=env, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)


def shipped(name, abi, env, edit=None):
    """SIM1.sim built from its own copy of the sources (without the ABI, retail_abi.h is empty there), and its sim1diff run."""
    directory = OUTPUT / "breaks" / name
    shutil.rmtree(directory, ignore_errors=True)
    for part in ("include/fs98", "src/sim1"):
        shutil.copytree(ROOT / part, directory / part)
    if abi == "off":
        (directory / "include/fs98/retail_abi.h").write_text("")
    if edit:
        path, old, new = directory / "src/sim1" / edit[0], edit[1], edit[2]
        text = path.read_text()
        if text.count(old) != 1:
            raise SystemExit(f"{name}: source anchor moved")
        path.write_text(text.replace(old, new))
    image, sources = directory / "SIM1.sim", directory / "src/sim1"
    built = run(["i686-w64-mingw32-gcc", *module_flags.FLAGS, "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-fno-math-errno",
                 "-fno-tree-loop-distribute-patterns", "-fno-tree-vectorize", f"-I{directory / 'include'}", f"-I{sources}", "-shared", "-nostdlib",
                 "-Wl,--entry=_sim1_native_entry@12", "-Wl,--disable-dynamicbase", "-Wl,--disable-nxcompat", "-Wl,--image-base,0x22000000",
                 "-o", str(image), str(sources / "sim1_native.c"), str(sources / "sim1_small.c"), str(sources / "sim1.def"),
                 "-lmsvcrt", "-lkernel32", "-lgcc"])
    (directory / "build.log").write_text(built.stdout)
    if built.returncode:
        raise SystemExit(f"{name}: build failed:\n{built.stdout}")
    result = run(["wine", "bin/sim1-diff/sim1diff.exe", "24", "relocate", str(image)] + (["native"] if abi == "off" else []), env)
    (directory / "result.log").write_text(result.stdout)
    return result


def main():
    break_select.Sel('sim1_breaks.py', '(no arguments)').none()
    env = dict(os.environ, WINEPREFIX=str(OUTPUT / "wineprefix"), WINEARCH="win32", WINEDEBUG="-all")
    source = (ROOT / "src/sim1/sim1.c").read_text()
    assembly = (ROOT / "src/sim1/sim1_stack.S").read_text()
    with (OUTPUT / "wine.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        baseline = run(["wine", "bin/sim1-diff/sim1diff.exe", "24", "relocate"], env)
        if baseline.returncode or "PASS:" not in baseline.stdout:
            raise SystemExit("SIM1 baseline failed:\n" + baseline.stdout)
        for abi in ("on", "off"):
            unbroken = shipped(f"unbroken-{abi}", abi, env)
            if unbroken.returncode or "PASS:" not in unbroken.stdout:
                raise SystemExit(f"shipped SIM1, retail ABI {abi}, unbroken:\n{unbroken.stdout}")
        results = []
        for name, kind, old, new, slot, reason in CASES:
            directory = OUTPUT / "breaks" / name
            directory.mkdir(parents=True, exist_ok=True)
            text = source if kind == "c" else assembly
            # The ECX restore instruction appears in two wrappers; mutate only
            # the first (scaled). Every other anchor must be unique.
            expected_count = 2 if name == "scaled-ecx" else 1
            if text.count(old) != expected_count:
                raise SystemExit(f"{name}: source anchor moved")
            changed = text.replace(old, new, 1)
            c_file = directory / "sim1.c"
            s_file = directory / "sim1_stack.S"
            c_file.write_text(changed if kind == "c" else source)
            s_file.write_text(changed if kind == "S" else assembly)
            dll = directory / "SIM1_PARTIAL.DLL"
            dll.unlink(missing_ok=True)
            built = run(["i686-w64-mingw32-gcc", *module_flags.FLAGS, "-std=c99", "-Itools/difftest", "-O2", "-Wall", "-Wextra", "-Iinclude", "-Isrc/sim1", "-Ibin/sim1-diff", "-shared",
                         "-Wl,--disable-dynamicbase", "-Wl,--image-base,0x22000000", "-o", str(dll),
                         str(c_file), str(s_file), "src/sim1/sim1_state_stack.S",
                         "src/sim1/sim1_velocity.S", "src/sim1/sim1.def"])
            (directory / "build.log").write_text(built.stdout)
            if built.returncode:
                raise SystemExit(f"{name}: build failed:\n{built.stdout}")
            result = run(["wine", "bin/sim1-diff/sim1diff.exe", "24", "relocate", str(dll)], env)
            (directory / "result.log").write_text(result.stdout)
            reasons = reason if isinstance(reason, tuple) else (reason,)
            caught = bv.lane("sim1", slot=slot, reasons=reasons).caught(result.returncode, result.stdout)
            results.append({"name": name, "caught": caught, "returncode": result.returncode})
            print(f"{name}: {'caught' if caught else 'FAILED'}", flush=True)
            if not caught:
                raise SystemExit(result.stdout)
        for name, abi, *edit, slot in SHIPPED:
            result = shipped(name, abi, env, edit)
            caught = bv.lane("sim1", slot=slot, reasons=REGISTERS).caught(result.returncode, result.stdout)
            results.append({"name": name, "caught": caught, "returncode": result.returncode})
            print(f"{name}: {'caught' if caught else 'FAILED'}", flush=True)
            if not caught:
                raise SystemExit(result.stdout)
        (OUTPUT / "breaks/results.json").write_text(json.dumps(results, indent=2) + "\n")
        print(f"PASS: {len(results)}/{len(results)} rebuilt mutations detected")


if __name__ == "__main__":
    main()
