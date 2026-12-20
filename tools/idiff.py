#!/usr/bin/env python3
"""Align our copy of a function with the original's instruction by instruction, and show where they differ.

    python tools/idiff.py lib/armeabi-v7a/libGTASA.so our.o MANGLED... [-C 2] [--all] [-n] [-m [-l]] [-b]

tools/funcdiff.py reports the first differing byte, which says little once a large function has drifted by an
instruction or two. This aligns the two instruction streams (difflib) and prints only the regions that differ, with
`-C` lines of context, plus a similarity ratio. Branch targets and PC-relative offsets are ignored when aligning
(they shift with everything before them), as are literal pool words; the original's side is annotated like
tools/anno.py's (call targets, GOT slots, constants). `--all` prints the whole aligned listing; `-n` only the
summary line per function. A static initializer named after another file than the original's (a scratch copy
compiled as foo_v2.cpp) is compared with the original object's, as in tools/funcdiff.py.

Given the arm64 library (lib/arm64-v8a) and an AArch64 object, it compares A64 code (tools/armdis.py): the
immediates the linker fills in (`adrp`, the `:lo12:` offset of the `add`/`ldr`/`str` after it, a relocated
instruction's) are ignored like PC-relative offsets, and ld's erratum 843419 veneers are undone in the original.

`-m` (`--mnemonics`) aligns by mnemonic only: registers, immediates and offsets are ignored, narrow and wide
encodings (`.n`/`.w`) and the flag-setting `s` of data-processing instructions (`movs`/`mov.w`, which follows from
whether the registers are low) are folded, `nop`s (alignment padding) left out, and calls compare by callee. Where
the two sides then still differ, one has instructions the other lacks: missing or extra code, not register
allocation (Thumb-2 encodings make a register difference change the size, so a function bytes short can have every
instruction). Each instruction is printed with its source line (`file:line` from each side's line table), and a
table follows with the instructions only one side has per original source line: `+N` the original has N the draft
lacks, `-N` the other way round (attributed to the original instruction aligned just before them). `-l` prints
only that table. Register-dependent forms still differ: `cbz rN` (low registers, short forward branches) against
`cmp rN, #0; beq`, and a spill or reload.

`-b` (`--branches`) then checks where the aligned branches go: for every pair of aligned conditional or
unconditional branches inside the function (`b`, `bxx`, `cbz`/`cbnz`, `tbz`/`tbnz` and `b.xx` on arm64, and each
case of an aligned jump table: `tbb`/`tbh`, or arm64's `br` through a table in `.rodata`, as
tools/switchcases.py reads them), it maps the original's target to our instruction aligned with it and lists the branches whose targets
don't correspond, each with its source line and both targets' (and where the original's target is in ours). A
target that falls on an instruction only one side has counts as the first aligned instruction after it. Identical
instructions that jump elsewhere are a logic slip (statements inside or outside the wrong `if`, an `else` that
belongs to another test) that the listing can't show, as only the branch's offset differs. Works with or without
`-m` (the mnemonic alignment pairs more instructions); `-n -b` prints only the summary and the branches.
"""
import argparse
import bisect
import difflib
import os
import re
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import armdis  # noqa: E402
import elfmodel  # noqa: E402
import switchcases  # noqa: E402

IMM = re.compile(r"#-?(0x[0-9a-f]+|\d+)")
LO12 = re.compile(r"\[(x\d+|sp)\]")
CONDS = ("eq", "ne", "cs", "hs", "cc", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le")
# data-processing instructions whose 16-bit encodings set the flags (`movs r0, r1`) where a high register makes
# them 32-bit and flagless (`mov.w r8, r1`, `mov r8, r1`)
FLAGS = re.compile(r"^(mov|mvn|add|adc|sub|sbc|rsb|and|orr|orn|eor|bic|lsl|lsr|asr|ror|mul|neg)s$")


def key(it):
    """What must be equal for two instructions to align: the operands, without PC-relative offsets."""
    if it.mnemonic in (".word", ".short"):
        return ".data"
    ops, mn = it.op_str, it.mnemonic
    if ops.startswith("#") and (mn.startswith("blx") or mn == "bl" or (len(mn) == 4 and mn[2:] in CONDS)):
        # a call in an object is BL until the linker makes it BLX (ARM PLT entries), conditional ones too
        return ("bl" + mn[3:] if mn.startswith("blx") else mn) + " #N"
    if it.pcrel:  # A64: the linker's immediate; `[x8]` in an object is `[x8, #0x5e8]` once linked
        return mn + " " + LO12.sub(r"[\1, #N]", IMM.sub("#N", ops))
    if it.is_branch() or "[pc" in ops or mn in ("adr", "tbb", "tbh") or ", pc," in ops:
        ops = IMM.sub("#N", ops)
        mn = mn[:-2] if mn.endswith(".w") else mn  # narrow/wide encodings follow the offset
        if mn == "addw" and ", pc," in ops:
            mn, ops = "adr", ops.replace(", pc,", ",")
    return f"{mn} {ops}"


def callee(note):
    """A call's target as both sides name it: ours by its relocation's symbol, the original's through the PLT
    or its symbol table (`name+0x4` when it lands inside one)."""
    return re.sub(r"(@plt|\+0x[0-9a-f]+)$", "", note.split()[-1]) if note else "?"


def mkey(it):
    """The mnemonic only (`-m`): no operands, no `.n`/`.w`, no flag-setting `s`; calls by callee."""
    if it.mnemonic in (".word", ".short"):
        return ".data"
    mn = it.mnemonic
    if mn.endswith((".w", ".n")):
        mn = mn[:-2]
    if mn.startswith("blx") and it.op_str.startswith("#"):
        mn = "bl" + mn[3:]
    if not isinstance(it, armdis.Item64):  # A64's flag-setting forms are their own instructions
        mn = FLAGS.sub(r"\1", mn)
    if it.is_branch() and it.note:
        return f"{mn} {callee(it.note)}"  # a call, or a tail call (a branch out of the function)
    if mn == "addw" and ", pc," in it.op_str:
        return "adr"
    return mn


def fmt(it, note=True, line=None):
    if it is None:
        return ""
    n = f"  {it.note}" if note and it.note and it.mnemonic != ".word" else ""
    where = f"{line(it):>22} " if line else ""
    return f"{where}{it.offset:5x}: {it.text}{n}"


def liner(path, start, size, symbol=None):
    """A function giving each item's (or address's) source line (`file:line`, without the directories), from the
    line table."""
    runs = sorted(armdis.line_map(path, start, size, symbol).items())
    addrs = [a for a, _ in runs]

    def line(it):
        k = bisect.bisect_right(addrs, it if isinstance(it, int) else it.addr) - 1
        return runs[k][1].rsplit("/", 1)[-1] if k >= 0 else "?"

    return line


def per_line(sm, a, b, line_a, line_b):
    """{the original's line: [original-only count, ours-only count, {our lines}]} for the unaligned instructions.
    Ours are attributed to the original instruction aligned just before them (the first one at the top)."""
    out = {}
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == "equal":
            continue
        for y in b[j1:j2]:
            out.setdefault(line_b(y), [0, 0, Counter()])[0] += 1
        if i2 > i1:
            at = line_b(b[j1 - 1]) if j1 > 0 else line_b(b[0])
            row = out.setdefault(at, [0, 0, Counter()])
            row[1] += i2 - i1
            row[2].update(line_a(x) for x in a[i1:i2])
    return out


def line_order(loc):
    f, _, n = loc.rpartition(":")
    return (f, int(n)) if n.isdigit() else (loc, 0)


def jumps(items, switches, start, size):
    """{index in `items`: {label: target address, or None when it leaves the function}} for its branches (label
    "") and the cases of its jump tables (label: the case value; `switches(items)` finds them, tools/switchcases.py's
    `find`: `tbb`/`tbh` on armv7, `br` through a table on arm64). Calls are left out."""
    out = {}
    for n, it in enumerate(items):
        if it.is_branch() and it.mnemonic not in ("bl", "blx"):
            inside = it.target is not None and start <= it.target < start + size
            out[n] = {"": it.target if inside else None}
    for n, _, _, targets, _ in switches(items):
        out[n] = {v: t for t, vs in targets.items() for v in vs}
    return out


def where(items, addrs, aligned, line, t):
    """The index of the first aligned item at or after address `t` (len(items) if none), and `t` described as
    `offset file:line`."""
    k = bisect.bisect_left(addrs, t)
    while k < len(items) and k not in aligned:
        k += 1
    base = items[0].addr - items[0].offset
    return k, f"{t - base:x} {line(t)}"


def branch_targets(sm, a, b, jumps_a, jumps_b, line_a, line_b):
    """List the aligned branches (and jump table cases) whose targets don't correspond: ours, mapped to the
    original through the alignment (the first aligned instruction at or after it), isn't the original's."""
    a2b, b2a = {}, {}
    for i, j, n in sm.get_matching_blocks():
        for d in range(n):
            a2b[i + d], b2a[j + d] = j + d, i + d
    # per side: its items, their addresses, its alignment to the other side, its lines; then the other side's
    sides = ((a, [x.addr for x in a], a2b, line_a, b, "the original's", line_b),
             (b, [y.addr for y in b], b2a, line_b, a, "our", line_a))
    rows, total, flagged = [], 0, 0
    for i, j in sorted(a2b.items()):
        if i not in jumps_a or j not in jumps_b:
            continue
        total += 1
        ja, jb = jumps_a[i], jumps_b[j]
        bad = {}  # (our target, the original's) -> labels
        for label in sorted(set(ja) | set(jb), key=lambda v: (isinstance(v, str), v if isinstance(v, int) else 0)):
            ta, tb = ja.get(label, "missing"), jb.get(label, "missing")
            if ta is None and tb is None:
                continue
            if isinstance(ta, int) and isinstance(tb, int):
                ka = where(*sides[0][:4], ta)[0]
                kb = where(*sides[1][:4], tb)[0]
                if a2b.get(ka, len(b)) == kb:
                    continue
            bad.setdefault((ta, tb), []).append(label)
        if not bad:
            continue
        flagged += 1
        x, y = a[i], b[j]
        for (ta, tb), labels in bad.items():
            what = x.mnemonic if labels == [""] else f"{x.mnemonic} case{'s' if len(labels) > 1 else ''} " + \
                ", ".join(str(v) for v in labels)
            side = []
            for it, t, (items, addrs, aligned, line, other, name, other_line) in ((x, ta, sides[0]),
                                                                                  (y, tb, sides[1])):
                if t is None:
                    out = callee(it.note) if it.note or it.target is None else hex(it.target)
                    dest = f"out of the function ({out})"
                elif t == "missing":
                    dest = "no such case"
                else:
                    k, desc = where(items, addrs, aligned, line, t)
                    if k < len(items):
                        o = other[aligned[k]]
                        dest = f"{desc} (aligned with {name} {o.offset:x} {other_line(o)})"
                    else:
                        dest = f"{desc} (past the last aligned instruction)"
                side.append(f"{it.offset:5x} {line(it):<22} -> {dest}")
            rows.append(f"  ! {what}\n      ours {side[0]}\n      orig {side[1]}")
    print(f"  branch targets: {flagged} of {total} aligned branches go elsewhere")
    for r in rows:
        print(r)


def compare(name, ours, orig, context, everything, quiet, mnem=None, branches=None):
    """`mnem`: (our line function, the original's) to align by mnemonic and print source lines; None for the
    default alignment. `quiet`: 1 for only the summary, 2 (with `mnem`) for the summary and the per-line table.
    `branches`: (our line function, the original's, our switches(items), the original's, our function's (start, size),
    the original's) to check the aligned branches' targets after the rest."""
    skip = (".word", ".short", "nop") if mnem else (".word", ".short")  # by mnemonic: alignment padding too
    a = [i for i in ours if i.mnemonic not in skip]
    b = [i for i in orig if i.mnemonic not in skip]
    k = mkey if mnem else key
    sm = difflib.SequenceMatcher(None, [k(i) for i in a], [k(i) for i in b], autojunk=False)
    same = sum(n for _, _, n in sm.get_matching_blocks())
    head = (f"== {name}: ours {len(a)} instructions ({sum(i.size for i in ours)} bytes), original {len(b)} "
            f"({sum(i.size for i in orig)} bytes); {same} aligned, ratio {sm.ratio():.3f}")
    if mnem:
        head += f"; by mnemonic: {len(b) - same} only in the original, {len(a) - same} only in ours"
    print(head)
    if branches:
        line_a, line_b, switches_a, switches_b, range_a, range_b = branches
        check = (sm, a, b, jumps(a, switches_a, *range_a), jumps(b, switches_b, *range_b), line_a, line_b)
    if quiet == 1:
        if branches:
            branch_targets(*check)
        return
    line_a, line_b = mnem or (None, None)
    w = 64 + (23 if mnem else 0)
    ops = sm.get_opcodes()
    for n_op, (tag, i1, i2, j1, j2) in enumerate(ops if quiet != 2 else []):
        if tag == "equal":
            if everything:
                for x, y in zip(a[i1:i2], b[j1:j2]):
                    print(f"    {fmt(x, line=line_a):{w}} {fmt(y, line=line_b)}")
                continue
            n = i2 - i1
            lead = min(context, n) if n_op > 0 else 0
            trail = min(context, n - lead) if n_op + 1 < len(ops) else 0
            for x, y in zip(a[i1:i1 + lead], b[j1:j1 + lead]):
                print(f"    {fmt(x, line=line_a):{w}} {fmt(y, line=line_b)}")
            if n > lead + trail:
                print(f"    ... {n - lead - trail} aligned")
            for x, y in zip(a[i2 - trail:i2], b[j2 - trail:j2]):
                print(f"    {fmt(x, line=line_a):{w}} {fmt(y, line=line_b)}")
            continue
        mark = {"replace": "!", "delete": "<", "insert": ">"}[tag]
        for m in range(max(i2 - i1, j2 - j1)):
            x = a[i1 + m] if i1 + m < i2 else None
            y = b[j1 + m] if j1 + m < j2 else None
            print(f"  {mark} {fmt(x, line=line_a):{w}} {fmt(y, line=line_b)}")
    if mnem and same < max(len(a), len(b)):
        rows = per_line(sm, a, b, line_a, line_b)
        print("  by the original's line: +N only in the original, -N only in ours (our lines)")
        for loc in sorted(rows, key=line_order):
            orig_only, ours_only, where = rows[loc]
            ls = ", ".join(loc_a + (f" x{c}" if c > 1 else "")
                           for loc_a, c in sorted(where.items(), key=lambda r: line_order(r[0])))
            print(f"    {loc:28} +{orig_only:<3} -{ours_only:<3}" + (f"  ({ls})" if ls else ""))
    if branches:
        branch_targets(*check)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("obj")
    ap.add_argument("names", nargs="+")
    ap.add_argument("-C", "--context", type=int, default=2, help="aligned lines around each difference")
    ap.add_argument("--all", action="store_true", help="the whole aligned listing")
    ap.add_argument("-n", action="store_true", help="only the summary line")
    ap.add_argument("-m", "--mnemonics", action="store_true",
                    help="align by mnemonic only (registers and operands ignored), with source lines")
    ap.add_argument("-l", "--lines", action="store_true", help="with -m: only the summary and the per-line table")
    ap.add_argument("-b", "--branches", action="store_true",
                    help="list the aligned branches (and jump table cases) whose targets don't correspond")
    args = ap.parse_args()
    if args.lines and not args.mnemonics:
        ap.error("-l needs -m")
    orig, obj = armdis.Original(args.binary), armdis.Object(args.obj)
    status = 0
    for name in args.names:
        oname = name  # the original's name for it
        try:
            ostart, osize, ours = obj.function(name)
            try:
                start, size, theirs = orig.function(name)
            except KeyError:
                if not name.startswith("_GLOBAL__sub_I_"):
                    raise
                names = [s.name for s in obj.symtab.iter_symbols() if s["st_info"]["type"] == "STT_FUNC"]
                sinit = elfmodel.load(args.binary).static_initializer(names)
                if sinit is None:
                    raise
                start, size, theirs = orig.function(sinit)
                name, oname = f"{name} (as {sinit})", sinit
        except KeyError as e:
            print(e.args[0])
            status = 1
            continue
        mnem = branches = None
        if args.mnemonics or args.branches:
            lines = (liner(args.obj, ostart, osize, symbol=name.split()[0]), liner(args.binary, start, size))
            mnem = lines if args.mnemonics else None
            if args.branches:
                ours_name = name.split()[0]
                branches = lines + (lambda items, n=ours_name: switchcases.find(obj, n, items),
                                    lambda items, n=oname: switchcases.find(orig, n, items), (ostart, osize),
                                    (start, size))
        compare(name, ours, theirs, args.context, args.all, 2 if args.lines else 1 if args.n else 0, mnem,
                branches)
    return status


if __name__ == "__main__":
    sys.exit(main())
