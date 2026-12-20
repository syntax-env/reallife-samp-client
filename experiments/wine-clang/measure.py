#!/usr/bin/env python3
"""Compile units with both NDK r15c clangs (Linux ndk-clang through tools/cc.sh, Windows clang.exe under wine through
experiments/wine-clang/wcc.sh) with the same flags, and compare: the two objects with each other (code and relocations
of every allocated section) and every function with the original (tools/funcdiff.py's comparison).

    WINE_CLANG=.../clang.exe WINEPREFIX=... python3 experiments/wine-clang/measure.py OUTDIR [OBJECT ...] [-j 12]

OBJECTs are original object names (Automobile.o) or paths (ARM-Android-NVIDIA/OSWFinalRelease/Automobile.o); none
means every unit with a source under src/ or wip/ (build/units.mk; run make first). Writes OUTDIR/functions.tsv
(object, function, linux, windows: OK/XX/? per function) and OUTDIR/objects.tsv (object, source, whether the two
objects' code and relocations are identical, which sections differ), and prints a summary.
"""
import argparse
import concurrent.futures as cf
import os
import re
import shlex
import subprocess
import sys

from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import funcdiff  # noqa: E402


def units():
    """build/units.mk's compile rules: object path -> (source, wip?, tools/cc.sh arguments after the output)."""
    rules = {}
    lines = open(os.path.join(ROOT, "build/units.mk")).read().splitlines()
    for i, line in enumerate(lines):
        m = re.match(r"^build/cc/(wip/)?(\S+\.o): ((?:\\ |\S)+)", line)
        if not m:
            continue
        recipe = lines[i + 1].strip().split("||")[0]
        args = shlex.split(recipe)
        assert args[0] == "tools/cc.sh", recipe
        k = args.index("$@")
        opts = [a for a in args[1:k - 1] if a.startswith("--")]
        extra, skip = [], False
        for a in args[k + 1:]:  # without the dependency-file flags (-MF '$@.d' would land in the repository)
            if skip or a in ("-MMD", "-MP", "-MD"):
                skip = False
                continue
            if a in ("-MF", "-MQ", "-MT"):
                skip = True
                continue
            extra.append(a)
        rules[m.group(2)] = (m.group(3).replace("\\ ", " "), bool(m.group(1)), opts, extra)
    return rules


def compile_one(out, obj, rule):
    src, wip, opts, extra = rule
    res = {}
    for tag, cc in (("linux", "tools/cc.sh"), ("windows", "experiments/wine-clang/wcc.sh")):
        o = os.path.join(out, tag, obj)
        os.makedirs(os.path.dirname(o), exist_ok=True)
        for attempt in range(2):  # wine occasionally fails a compile; retry once (the log keeps both)
            p = subprocess.run(["bash", cc, *opts, src, o, *extra], cwd=ROOT, capture_output=True, text=True,
                               env={**os.environ, "GTASA_CLANG": "linux"})  # tools/cc.sh: ndk-clang
            with open(o + ".log", "a") as log:
                log.write(f"--- attempt {attempt + 1}: exit {p.returncode}\n{p.stderr}")
            if not p.returncode:
                break
        if p.returncode:
            res[tag] = p.stderr[-2000:]
            if os.path.exists(o):
                os.remove(o)
    return obj, res


def sections(path):
    """Every allocated section's bytes and its relocations (offset, type, symbol name, addend-free)."""
    out = {}
    with open(path, "rb") as f:
        elf = ELFFile(f)
        symtab = elf.get_section_by_name(".symtab")
        for s in elf.iter_sections():
            if s["sh_flags"] & 2 and s["sh_type"] != "SHT_NOBITS":
                out[s.name] = s.data()
            if isinstance(s, RelocationSection):
                target = elf.get_section(s["sh_info"])
                if not target["sh_flags"] & 2:
                    continue
                rels = []
                for r in s.iter_relocations():
                    sym = symtab.get_symbol(r["r_info_sym"])
                    name = sym.name or elf.get_section(sym["st_shndx"]).name if sym["st_shndx"] not in (
                        "SHN_UNDEF", "SHN_ABS") else sym.name
                    rels.append((r["r_offset"], r["r_info_type"], name))
                out[s.name] = tuple(rels)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("objects", nargs="*")
    ap.add_argument("-j", type=int, default=12)
    args = ap.parse_args()
    out = os.path.abspath(args.out)
    rules = units()
    if args.objects:
        want = {}
        for o in args.objects:
            hits = [k for k in rules if k == o or os.path.basename(k) == o]
            if not hits:
                sys.exit(f"{o}: no unit with a source")
            want.update({k: rules[k] for k in hits})
    else:
        want = rules

    failed = {}
    with cf.ThreadPoolExecutor(args.j) as ex:
        for n, (obj, res) in enumerate(ex.map(lambda kv: compile_one(out, *kv), want.items()), 1):
            if res:
                failed[obj] = res
            print(f"\r{n}/{len(want)} compiled", end="", file=sys.stderr, flush=True)
    print(file=sys.stderr)

    theirs = funcdiff.load_original(os.path.join(ROOT, "lib/armeabi-v7a/libGTASA.so"))
    ftsv = open(os.path.join(out, "functions.tsv"), "w")
    otsv = open(os.path.join(out, "objects.tsv"), "w")
    ftsv.write("object\tfunction\tlinux\twindows\n")
    otsv.write("object\tsource\tidentical\tdiffering_sections\n")
    totals = {"linux": 0, "windows": 0}
    nfuncs = nident = ncmp = 0
    changed = []
    for obj, (src, wip, _, _) in sorted(want.items()):
        paths = {t: os.path.join(out, t, obj) for t in ("linux", "windows")}
        if obj in failed or not all(os.path.exists(p) for p in paths.values()):
            otsv.write(f"{obj}\t{src}\tfailed:{','.join(failed.get(obj, {}))}\t\n")
            continue
        a, b = sections(paths["linux"]), sections(paths["windows"])
        diff = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
        ncmp += 1
        nident += not diff
        otsv.write(f"{obj}\t{src}\t{'yes' if not diff else 'no'}\t{' '.join(diff)}\n")
        funcs = {}
        for t, p in paths.items():
            with open(p, "rb") as f:
                funcs[t] = funcdiff.object_functions(ELFFile(f))
        for name in sorted(set(funcs["linux"]) | set(funcs["windows"])):
            st = {}
            for t in ("linux", "windows"):
                if name not in funcs[t] or not theirs.get(name):
                    st[t] = "?"
                    continue
                code, mask = funcs[t][name]
                ok = any(funcdiff.first_difference(code, mask, c) is None for c in theirs[name])
                st[t] = "OK" if ok else "XX"
                totals[t] += ok
            nfuncs += 1
            ftsv.write(f"{obj}\t{name}\t{st['linux']}\t{st['windows']}\n")
            if st["linux"] != st["windows"]:
                changed.append((obj, name, st["linux"], st["windows"]))
    print(f"{ncmp} units compared ({len(failed)} failed to compile with either), {nident} identical "
          f"(allocated sections and relocations)")
    print(f"{nfuncs} functions: {totals['linux']} match with ndk-clang, {totals['windows']} with clang.exe under wine")
    for c in changed:
        print("\t".join(c))
    for obj, res in failed.items():
        for t, err in res.items():
            print(f"{obj}: {t} failed: {err.strip().splitlines()[-1] if err.strip() else ''}")


if __name__ == "__main__":
    main()
