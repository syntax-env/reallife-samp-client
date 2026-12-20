#!/usr/bin/env python3
"""List a function's runs of stores to one object, in code order with their lines, and the source order LLVM 5's
backend most likely had for them.

    python tools/storeruns.py lib/armeabi-v7a/libGTASA.so MANGLED... [--obj our.o] [--min 2]

A run is a stretch of straight-line code storing through one base register (a `this`, a global's address); it ends
at a call, a branch or branch target, or a load or store through another register (which may alias). Within a run
the DAG combiner takes the stores off their chain (`findBetterNeighborChains`) and the scheduler orders them:
the first store keeps its chain, so it comes out *second*, and the rest keep their source order. Its alias walk
stops after 18 nodes (`GatherAllAliasesMaxDepth`), so the 20th and 21st stores swap the same way, then the 39th
and 40th, and so on (`docs/symptoms/store-order-from-unchained-stores.md`). The tool prints each run's stores with
`line:column` (the line table) and the order that rule gives back for the source; a run whose line order disagrees
with it has something else going on: merged stores (several stores on one line and column: a memset from MemCpyOpt
or a DAG merge), stores of computed values (scheduled by their operands), or a missing statement. `--obj` does the
same for one of our objects to compare.
"""

import argparse
import bisect
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elfmodel  # noqa: E402
from lines import objdump, row_list, symbol_range  # noqa: E402

INSN = re.compile(r"^\s*([0-9a-f]+):\s+(\S+)\s*(.*?)\s*(?:@.*)?$")
STORE = re.compile(r"^(str|strb|strh|strd|vstr|vst1|stm|stmia)(\.\w+)?$")
LOAD = re.compile(r"^(ldr|ldrb|ldrh|ldrsb|ldrsh|ldrd|vldr|vld1|ldm|ldmia)(\.\w+)?$")
BRANCH = re.compile(r"^(b|bl|blx|bx|cbz|cbnz|tbb|tbh|it\w*|b\w\w|pop)(\.\w+)?$")
ADDIMM = re.compile(r"^(r\d+|ip|lr|sb|sl|fp), (r\d+|ip|sb|sl|fp), #(-?0x[0-9a-f]+|-?\d+)$")


def num(s):
    return int(s, 0)


def mem_operand(mn, ops):
    """(base register, offset) of a load or store, or None (offset None when unknown)."""
    m = re.search(r"\[(\w+)(?:, #(-?0x[0-9a-f]+|-?\d+))?(?::\w+)?\]", ops)
    if m:
        if re.search(r"\[\w+, (r\d+|ip|lr)", ops):
            return m.group(1), None
        return m.group(1), num(m.group(2)) if m.group(2) else 0
    if mn.startswith(("stm", "ldm")):
        return ops.split(",")[0].rstrip("!").strip(), 0
    return None


def instructions(text):
    out = []
    for l in text.splitlines():
        m = INSN.match(l)
        if m and not l.lstrip().startswith(";"):
            out.append((int(m.group(1), 16), m.group(2), m.group(3)))
    return out


def find_runs(insns, rows, minimum):
    addrs = [a for a, _ in rows]
    loc = lambda a: rows[bisect.bisect_right(addrs, a) - 1][1].split("/")[-1] if addrs and a >= addrs[0] else "?"
    targets = set()
    for _, mn, ops in insns:
        if BRANCH.match(mn):
            m = re.search(r"(?:^|, )#?0x([0-9a-f]+)", ops) or re.match(r"^([0-9a-f]+)\b", ops)
            if m:
                targets.add(int(m.group(1), 16))
    derived = {}  # register -> (base register, offset) from add rD, rS, #imm
    runs, cur = [], None

    def close():
        nonlocal cur
        if cur and len(cur["stores"]) >= minimum:
            runs.append(cur)
        cur = None

    for addr, mn, ops in insns:
        if addr in targets:
            close()
        if BRANCH.match(mn):
            close()
            if mn.startswith("bl"):
                derived.clear()
            continue
        st, ld = STORE.match(mn), LOAD.match(mn)
        if st or ld:
            mo = mem_operand(mn, ops)
            if mo is None:
                close()
                continue
            base, off = mo
            if base in derived and off is not None:
                base, off = derived[base][0], derived[base][1] + off
            if ld:
                # a load through the run's own base can't stop it; another base may alias
                if cur and base != cur["base"] and not base.startswith("pc"):
                    close()
                dest = ops.split(",")[0].strip("{} ")
                derived.pop(dest, None)
                continue
            if cur and base != cur["base"]:
                close()
            if cur is None:
                cur = {"base": base, "stores": []}
            cur["stores"].append((addr, mn, off, loc(addr)))
            continue
        dest = ops.split(",")[0].strip()
        two = re.match(r"^(r\d+), #(-?0x[0-9a-f]+|-?\d+)$", ops)
        if two and mn.startswith(("add", "sub")):
            ops = f"{two.group(1)}, {two.group(1)}, #{two.group(2)}"
        m = ADDIMM.match(ops)
        if mn.startswith("add") and m:
            src = derived.get(m.group(2), (m.group(2), 0))
            derived[m.group(1)] = (src[0], src[1] + num(m.group(3)))
        elif mn.startswith("sub") and m:
            src = derived.get(m.group(2), (m.group(2), 0))
            derived[m.group(1)] = (src[0], src[1] - num(m.group(3)))
        else:
            derived.pop(dest, None)
    close()
    return runs


def unswapped(n):
    """Code positions in the order the rule gives back for the source: each group of 19 stores (the alias walk's
    depth) has its first two swapped."""
    order = list(range(n))
    for g in range(0, n, 19):
        if g + 1 < n:
            order[g], order[g + 1] = order[g + 1], order[g]
    return order


def line_key(loc):
    m = re.search(r":(\d+):(\d+)$", loc)
    return (int(m.group(1)), int(m.group(2))) if m else (1 << 30, 0)


def show(title, runs):
    print(f"== {title}")
    for i, r in enumerate(runs, 1):
        st = r["stores"]
        print(f"  run {i}: {len(st)} stores through {r['base']}")
        locs = {}
        for _, _, _, l in st:
            locs[l] = locs.get(l, 0) + 1
        for addr, mn, off, l in st:
            mark = "  (location shared: merged, or one inlined line)" if locs[l] > 1 else ""
            o = f"{off:#x}" if off is not None else "?"
            print(f"    {addr:8x}  {mn:10} {o:>7}  {l}{mark}")
        lines = [line_key(s[3]) for s in st]
        src = [lines[k] for k in unswapped(len(st))]
        inorder = all(a <= b for a, b in zip(src, src[1:]))
        print(f"    source order by the rule: {' '.join(str(x[0]) for x in src)}"
              f"  -> {'agrees with the line table' if inorder else 'NOT in line order'}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("names", nargs="+")
    ap.add_argument("--obj", help="also show this object's copy of each function")
    ap.add_argument("--min", type=int, default=2, help="the shortest run to show (default 2)")
    args = ap.parse_args()
    model = elfmodel.load(args.binary)
    funcs = {s.name: (s.value & ~1, s.size) for s in model.symtab if s.type == "FUNC"}
    for name in args.names:
        if name not in funcs:
            print(f"{name}: not in the symbol table")
            continue
        addr, size = funcs[name]
        insns = instructions(objdump(args.binary, addr, addr + size))
        show(f"{name} (original)", find_runs(insns, row_list(args.binary, addr, addr + size), args.min))
        if args.obj:
            r = symbol_range(args.obj, name)
            insns = instructions(objdump(args.obj, *r)) if r else []
            show(f"{name} (ours)", find_runs(insns, row_list(args.obj, 0, 0, symbol=name), args.min))


if __name__ == "__main__":
    main()
