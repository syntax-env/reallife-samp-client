#!/usr/bin/env python3
"""Search for empty `case` labels that give a switch the original's case-list order.

    python tools/emptycases.py lib/armeabi-v7a/libGTASA.so FILE.cpp MANGLED PIECE.o FIRST LAST VALUES [-k 2]
        [-j 24] [--wrapper UNIT.cpp] [--cflags "..."] [-v]

FILE's lines FIRST..LAST (1-based) hold the switch, its cases in the line table's order. For every way to put up to
`-k` labels `case V: break;` (V taken in turn from VALUES, a comma list of values the switch doesn't handle) before
its top-level labels (several at one place too), this compiles FILE (or, with `--wrapper`, the unit that #includes
it) and prints the placements under which MANGLED matches: funcdiff's bytes, and the order of its relocations
against the piece's (`build/split/obj/...`; relocations against our own local symbols are left out, the piece has
them resolved). That second check sees GOT entries in another literal pool order, which funcdiff can't.

Why it works (docs/decompiling.md §4.1): clang adds `case V: break;` to the switch pointing at the default's block;
SimplifyCFG's first run drops each such case with `SwitchInst::removeCase`, which moves the switch's *last* case into
its slot (front to back, so two labels move the last two cases). The case list's order is the successor order, which
sets instruction selection's reverse post-order (literal pool entries), LICM's hoisting order and more, while the
blocks stay in source order. So a case the line table puts last but the original treats as earlier needs an empty
label where it belongs, not to be moved. Only placements in line-table gaps are plausible; the values are unknowable.
"""
import argparse
import concurrent.futures as cf
import itertools
import os
import re
import subprocess
import sys
import tempfile

TOOLS = os.path.dirname(os.path.abspath(__file__))
LABEL = re.compile(r"^(\s*)(case\b.*|default\s*):")


def relocs(obj, mangled):
    """The function's relocations in order, as (type, symbol), without those against our own local symbols."""
    out = subprocess.run(["llvm-objdump", "-dr", obj], capture_output=True, text=True).stdout
    nm = subprocess.run(["nm", obj], capture_output=True, text=True).stdout.split("\n")
    local = {f[2] for f in (l.split() for l in nm) if len(f) == 3 and f[1].islower()}
    found, on = [], False
    for line in out.split("\n"):
        m = re.match(r"^[0-9a-f]+ <(.*)>:$", line)
        # older llvm-objdumps (LLVM 14) print ARM mapping symbols as labels (`<$t.N>:`, `<$d.N>:` for a literal
        # pool): they're inside the function, so they mustn't end it
        if m and not m.group(1).startswith("$"):
            on = m.group(1) == mangled
        elif on and "R_ARM_" in line:
            f = line.split()
            sym = re.sub(r"[-+]0x[0-9a-f]+$", "", f[2]) if len(f) > 2 else ""
            if sym not in local and not sym.startswith("."):
                found.append((f[1], sym))
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("original")
    ap.add_argument("file")
    ap.add_argument("mangled")
    ap.add_argument("piece")
    ap.add_argument("first", type=int)
    ap.add_argument("last", type=int)
    ap.add_argument("values")
    ap.add_argument("-k", type=int, default=2, help="most labels to add (default 2)")
    ap.add_argument("-j", type=int, default=os.cpu_count())
    ap.add_argument("--wrapper", help="the unit that #includes FILE (compiled instead, including the variant)")
    ap.add_argument("--cflags", default="", help="more compiler flags, as build/units.mk gives the unit (-I...)")
    ap.add_argument("-v", action="store_true", help="print every placement's result")
    a = ap.parse_args()

    lines = open(a.file).read().split("\n")
    labels = [i for i in range(a.first - 1, a.last) if LABEL.match(lines[i])]
    indent = LABEL.match(lines[labels[0]]).group(1)
    points = [i for i in labels if LABEL.match(lines[i]).group(1) == indent]
    values = a.values.split(",")
    unit = a.wrapper or a.file
    inc = os.path.dirname(unit).split("/", 1)[1] if unit.startswith(("src/", "wip/")) else os.path.dirname(unit)
    ref = relocs(a.piece, a.mangled)

    def run(combo):
        out = list(lines)
        for n, p in enumerate(sorted(combo, reverse=True)):
            out.insert(p, f"{indent}case {values[n % len(values)]}:\n{indent}    break;")
        made = []
        try:
            fd, path = tempfile.mkstemp(suffix=".cpp", dir=os.path.dirname(a.file), prefix=".emptycases_")
            made.append(path)
            os.write(fd, "\n".join(out).encode())
            os.close(fd)
            src = path
            if a.wrapper:
                text = open(a.wrapper).read().replace("/" + os.path.basename(a.file) + '"', "/" + os.path.basename(path) + '"')
                fd, src = tempfile.mkstemp(suffix=".cpp", dir=os.path.dirname(a.wrapper), prefix=".emptycases_")
                made.append(src)
                os.write(fd, text.encode())
                os.close(fd)
            obj = path[:-4] + ".o"
            made.extend((obj, obj + ".d"))
            r = subprocess.run([os.path.join(TOOLS, "cc.sh"), "--c++", src, obj, "-iquote", "src/" + inc, "-Isrc", "-w"] + a.cflags.split(),
                               capture_output=True, text=True)
            if r.returncode:
                return combo, "doesn't compile"
            fd_out = subprocess.run([sys.executable, os.path.join(TOOLS, "funcdiff.py"), a.original, obj, "-q", "-f",
                                     a.mangled], capture_output=True, text=True).stdout.strip().split("\n")[-1]
            same = fd_out.startswith("1/1")
            if same and relocs(obj, a.mangled) == ref:
                return combo, "MATCH"
            return combo, "same bytes, relocations in another order" if same else "differs"
        finally:
            for f in made:
                if os.path.exists(f):
                    os.unlink(f)

    combos = [c for k in range(0, a.k + 1) for c in itertools.combinations_with_replacement(points, k)]
    print(f"{len(points)} places, {len(combos)} placements", file=sys.stderr)
    with cf.ThreadPoolExecutor(a.j) as ex:
        for combo, res in ex.map(run, combos):
            if a.v or res == "MATCH":
                where = " + ".join(f"before line {p + 1} ({lines[p].strip()[:40]})" for p in combo) or "(none)"
                print(f"{where}: {res}")


if __name__ == "__main__":
    main()
