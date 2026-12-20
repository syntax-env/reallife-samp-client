#!/usr/bin/env python3
"""Split one of the original's jump-table switches (`tbb`/`tbh`, or A64's `br` through a table in `.rodata`) into its
cases, to draft big command handlers.

    python tools/switchcases.py lib/armeabi-v7a/libGTASA.so MANGLED [--nth 0] [--shared 4] [-l] [--list]
    python tools/switchcases.py lib/arm64-v8a/libGTASA.so MANGLED [...]

Finds the function's switches (`--list` shows them all; `--nth` picks one), reads the case base from the `sub`
before the table and the case count from the `cmp`, and maps each table entry to its target. For each target it
prints the cases that jump there and every block reachable from it, following branches and fall-through, so a case
that ends by jumping into code placed after the last case (a shared `StoreParameters`, `UpdateCompareFlag`, return
block) still reads as one piece. Blocks reached from `--shared` or more targets are printed once at the end instead
of under every case. The `default` (the `bhi` past the table) is labelled. Annotations as in tools/anno.py; `-l`
adds source line markers (the DWARF line table), which give each case's statement order.
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import armdis  # noqa: E402

ENDS = re.compile(r"^(b|b\.w|bx|tbb|tbh|br|ret)$")


def is_end(it):
    if ENDS.match(it.mnemonic):
        return True
    if it.mnemonic in ("pop", "pop.w", "ldm", "ldm.w") and "pc" in it.op_str:
        return True
    return it.mnemonic.startswith("ldr") and it.op_str.startswith("pc,")


def switches(items, read):
    """[(index of the tbb/tbh, base, count, {target address: [case values]}, default address or None)].
    `read(address, size)` gives the code's bytes (the tables are read from them)."""
    out = []
    for k, it in enumerate(items):
        if it.mnemonic not in ("tbb", "tbh"):
            continue
        # tbb/tbh [base, index]: the base is pc (the table follows) or a register an `addw/adr base, pc, #imm` set
        tb, reg = re.search(r"\[(pc|r\d+|sb|sl|fp|ip), (r\d+|sb|sl|fp|ip)", it.op_str).groups()
        table = it.addr + 4 if tb == "pc" else None
        count = base = default = None
        # registers holding the index shifted right (`lsrs rX, index, #s`), bounds-checked instead of the index
        shifted = {}
        for back in items[max(0, k - 12):k]:
            m = re.match(rf"(r\d+|sb|sl|fp|ip), {reg}, #(\d+)$", back.op_str)
            if m and back.mnemonic.rstrip(".w").rstrip("s") == "lsr":
                shifted[m.group(1)] = int(m.group(2))
        for back in items[max(0, k - 12):k][::-1]:
            m = re.match(rf"{tb}, pc, #(0x[0-9a-f]+|\d+)$", back.op_str)
            if table is None and m and back.mnemonic.rstrip(".w") in ("add", "addw", "adr"):
                table = ((back.addr + 4) & ~3) + int(m.group(1), 0)
            m = re.match(rf"{reg}, #(0x[0-9a-f]+|\d+)$", back.op_str)
            if count is None and back.mnemonic in ("cmp", "cmp.w") and m:
                count = int(m.group(1), 0) + 1
            m = re.match(r"(r\d+|sb|sl|fp|ip), #(0x[0-9a-f]+|\d+)$", back.op_str)
            if count is None and back.mnemonic in ("cmp", "cmp.w") and m and m.group(1) in shifted:
                count = (int(m.group(2), 0) + 1) << shifted[m.group(1)]
            if back.mnemonic.startswith("b") and back.target is not None and default is None and \
                    back.mnemonic.rstrip(".w") in ("bhi", "bhs", "bgt", "bge"):
                default = back.target
            m = re.match(rf"{reg}, (?:(r\d+|sb|sl|fp|ip), )?#(0x[0-9a-f]+|\d+)$", back.op_str)
            if base is None and m and back.mnemonic.rstrip(".w").rstrip("s") in ("sub", "subw"):
                base = int(m.group(2), 0)
            m = re.match(rf"{reg}, (?:(r\d+|sb|sl|fp|ip), )?#(-0x[0-9a-f]+|-\d+)$", back.op_str)
            if base is None and m and back.mnemonic.rstrip(".w").rstrip("s") in ("add", "addw"):
                base = -int(m.group(2), 0)
        if count is None or table is None:
            continue
        base = base or 0
        width = 1 if it.mnemonic == "tbb" else 2
        targets = {}
        for i in range(count):
            e = int.from_bytes(read(table + width * i, width), "little")
            # the branch is relative to the tbb/tbh's pc, whatever register holds the table's address
            targets.setdefault(it.addr + 4 + 2 * e, []).append(base + i)
        out.append((k, base, count, targets, default))
    return out


def switches64(items, table):
    """switches() for A64: `adrp xB; add xB, xB, #lo; ldrsw xT, [xB, index, ...]; add xT, xT, xB; br xT`, after a `cmp`
    and a `b.hi` to the default (the scheduler spreads them out). `table(adrp, add, count)` gives the targets of the
    table those two instructions point at."""
    out = []
    for k, it in enumerate(items):
        if it.mnemonic != "br":
            continue
        back = items[max(0, k - 32):k][::-1]
        load = next((b for b in back if b.mnemonic == "ldrsw" and b.op_str.startswith(it.op_str + ", [x")), None)
        if load is None:
            # the entry loaded into another register: `ldrsw xE, [xB, ...]; add xT, xE, xB; br xT`
            m = next((m for b in back if b.mnemonic == "add"
                      for m in [re.fullmatch(rf"{it.op_str}, (x\d+), (x\d+)", b.op_str)] if m), None)
            if m is not None:
                load = next((b for b in back if b.mnemonic == "ldrsw"
                             and re.match(rf"({m.group(1)}|{m.group(2)}), \[x", b.op_str)), None)
        if load is None:
            continue
        reg = re.match(r"x\d+, \[(x\d+),", load.op_str).group(1)
        add = next((b for b in back if b.mnemonic == "add" and re.match(rf"{reg}, x\d+, #", b.op_str)), None)
        adrp = None
        if add is not None:
            page = add.op_str.split(", ")[1]
            adrp = next((b for b in back if b.mnemonic == "adrp" and b.op_str.startswith(page + ",")), None)
        jump = next((n for n, b in enumerate(back) if b.mnemonic in ("b.hi", "b.hs")), None)
        cmp_ = None
        if jump is not None:
            cmp_ = next((b for b in back[jump:] if b.mnemonic == "cmp" and re.match(r"[wx]\d+, #", b.op_str)), None)
        if adrp is None or cmp_ is None:
            continue
        index, limit = cmp_.op_str.split(", #")
        count = int(limit, 0) + (back[jump].mnemonic == "b.hi")
        sub = next((b for b in back if b.mnemonic == "sub" and re.match(rf"{index}, [wx]\d+, #", b.op_str)), None)
        base = int(sub.op_str.split("#")[1].split(",")[0], 0) if sub else 0
        targets = {}
        for i, t in enumerate(table(adrp, add, count)):
            targets.setdefault(t, []).append(base + i)
        out.append((k, base, count, targets, back[jump].target))
    return out


def find(side, name, items):
    """The switches of function `name`'s `items`, of an armdis.Original or armdis.Object."""
    original = isinstance(side, armdis.Original)
    if side.m.arm64 if original else side.arm64:
        return switches64(items, lambda *a: side.jump_table(name, *a))
    return switches(items, side.m.read if original else side.reader(name))


def cases(items, targets, default):
    """Split a switch's code into blocks and follow each target: (block(address) -> [items], {target: [case
    values, or 'default']}, {target: set of the block addresses it reaches}, {block address: how many targets
    reach it})."""
    code = [it for it in items if it.mnemonic not in (".word", ".short")]
    idx = {it.addr: n for n, it in enumerate(code)}
    leaders = set(targets) | ({default} if default else set())
    for n, it in enumerate(code):
        inside = it.target is not None and it.target in idx and it.mnemonic not in ("bl", "blx")
        if inside:
            leaders.add(it.target)
        if (inside or is_end(it)) and n + 1 < len(code):
            leaders.add(code[n + 1].addr)

    def block(a):
        out, n = [], idx[a]
        while n < len(code):
            it = code[n]
            out.append(it)
            if is_end(it) or (it.target is not None and it.target in idx and it.mnemonic not in ("bl", "blx")) \
                    or (n + 1 < len(code) and code[n + 1].addr in leaders):
                break
            n += 1
        return out

    def reach(t):
        seen, todo = set(), [t]
        while todo:
            a = todo.pop()
            if a in seen or a not in idx:
                continue
            seen.add(a)
            last = block(a)[-1]
            if last.target is not None and last.target in idx and last.mnemonic not in ("bl", "blx"):
                todo.append(last.target)
            if not is_end(last) and idx[last.addr] + 1 < len(code):
                todo.append(code[idx[last.addr] + 1].addr)
        return seen

    entries = {t: list(v) for t, v in targets.items()}
    if default:
        entries.setdefault(default, []).append("default")
    reached = {t: reach(t) for t in entries}
    count_of = {}
    for s in reached.values():
        for b in s:
            count_of[b] = count_of.get(b, 0) + 1
    return block, entries, reached, count_of


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("name")
    ap.add_argument("--nth", type=int, default=0, help="which switch in the function (in address order)")
    ap.add_argument("--shared", type=int, default=4, help="print blocks reached from this many targets once")
    ap.add_argument("-l", "--lines", action="store_true", help="source line markers")
    ap.add_argument("--list", action="store_true", help="only list the function's switches")
    args = ap.parse_args()

    orig = armdis.Original(args.binary)
    start, size, items = orig.function(args.name)
    sw = find(orig, args.name, items)
    if not sw:
        sys.exit(f"{args.name}: no jump-table switch found")
    if args.list:
        for n, (k, base, count, targets, default) in enumerate(sw):
            print(f"[{n}] {items[k].mnemonic} at +{items[k].offset:#x}: cases {base}..{base + count - 1}, "
                  f"{len(targets)} targets" + (f", default +{default - start:#x}" if default else ""))
        return 0
    k, base, count, targets, default = sw[args.nth]
    block, entries, reached, count_of = cases(items, targets, default)
    lines = armdis.line_map(args.binary, start, size) if args.lines else {}

    def show(a):
        for it in block(a):
            if it.addr in lines:
                print(f"      ; {lines[it.addr]}")
            note = f"  {it.note}" if it.note else ""
            print(f"    {it.offset:5x}: {it.text}{note}")

    print(f"== {args.name}: {items[k].mnemonic} at +{items[k].offset:#x}, cases {base}..{base + count - 1}, "
          f"{len(targets)} distinct targets")
    for t in sorted(entries):
        print(f"=== cases {', '.join(map(str, entries[t]))} @ +{t - start:#x}")
        for b in sorted(reached[t]):
            if count_of[b] >= args.shared and b != t:
                print(f"    -> shared block +{b - start:#x}")
                continue
            show(b)
    shared = sorted(b for b, c in count_of.items() if c >= args.shared)
    if shared:
        print("=== shared blocks")
        for b in shared:
            print(f"-- +{b - start:#x} (reached from {count_of[b]} targets)")
            show(b)
    return 0


if __name__ == "__main__":
    sys.exit(main())
