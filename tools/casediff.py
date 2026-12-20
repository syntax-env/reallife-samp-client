#!/usr/bin/env python3
"""Compare a big `switch` (a script command handler, say) of ours with the original's, case by case.

    python tools/casediff.py lib/armeabi-v7a/libGTASA.so our.o MANGLED [--cases 1602-1650,1660] [-v CASE] [-a]
    python tools/casediff.py lib/arm64-v8a/libGTASA.so our.o MANGLED [...]

A handler of a few KB that differs somewhere tells little through tools/idiff.py, whose alignment drifts across the
cases. This splits both copies' jump tables (`tbb`/`tbh`, or A64's `br` through a table in `.rodata`, decoded as
tools/switchcases.py does) and, for every case
value, takes the blocks reachable from its target that fewer than `--shared` targets reach (a case's own code, with
what it jumps to below the table), aligns ours with the original's (tools/idiff.py's key: registers kept, branch
offsets ignored) and prints one line per case that differs: the similarity ratio and both instruction counts. The
blocks reached from `--shared` or more targets (the shared exits) are compared as one pseudo-case, `shared`.
`-v CASE` (repeatable; `shared` and `default` too) prints the aligned listing of that case, `-a` lists the
matching cases too. A case whose instructions all align can still sit elsewhere in the function (block order) or
call another function: tools/idiff.py, funcdiff and `make` have the last word.
"""
import argparse
import difflib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import armdis  # noqa: E402
import idiff  # noqa: E402
import switchcases  # noqa: E402


def per_case(side, name, items, nth, shared):
    """{case value (or 'default', 'shared'): [items]} for the nth switch, and (base, count), or None."""
    sw = switchcases.find(side, name, items)
    if len(sw) <= nth:
        return None, None
    _, base, count, targets, default = sw[nth]
    block, entries, reached, count_of = switchcases.cases(items, targets, default)
    out = {}
    for t, values in entries.items():
        ins = []
        for b in sorted(reached[t]):
            if count_of[b] < shared or b == t:
                ins.extend(block(b))
        for v in values:
            out[v] = ins
    out["shared"] = [it for b in sorted(b for b, c in count_of.items() if c >= shared and b not in entries)
                     for it in block(b)]
    return out, (base, count)


def wanted(spec):
    """--cases 1602-1650,1660 -> a test for case values."""
    if not spec:
        return lambda c: True
    ranges = []
    for part in spec.split(","):
        lo, _, hi = part.partition("-")
        ranges.append((int(lo), int(hi or lo)))
    return lambda c: isinstance(c, int) and any(lo <= c <= hi for lo, hi in ranges)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("obj")
    ap.add_argument("name")
    ap.add_argument("--nth", type=int, default=0, help="which switch in the function (in address order)")
    ap.add_argument("--shared", type=int, default=4, help="blocks reached from this many targets are 'shared'")
    ap.add_argument("--cases", help="only these case values (1602-1650,1660)")
    ap.add_argument("-v", action="append", default=[], metavar="CASE", help="the aligned listing of this case")
    ap.add_argument("-a", "--all", action="store_true", help="list the matching cases too")
    args = ap.parse_args()

    orig, obj = armdis.Original(args.binary), armdis.Object(args.obj)
    try:
        _, _, theirs = orig.function(args.name)
        _, _, ours = obj.function(args.name)
    except KeyError as e:
        sys.exit(e.args[0])
    oc, otab = per_case(orig, args.name, theirs, args.nth, args.shared)
    rc, rtab = per_case(obj, args.name, ours, args.nth, args.shared)
    if oc is None or rc is None:
        sys.exit(f"{args.name}: no switch #{args.nth} in the " + ("original" if oc is None else "object"))
    show = set(args.v)
    want = wanted(args.cases)
    ok = bad = 0
    for c in sorted(set(oc) | set(rc), key=lambda c: (isinstance(c, str), c if isinstance(c, int) else 0, str(c))):
        if not want(c) and str(c) not in show:
            continue
        a, b = rc.get(c), oc.get(c)
        if a is None or b is None:
            bad += 1
            print(f"{c}: only in {'ours' if b is None else 'the original'}")
            continue
        sm = difflib.SequenceMatcher(None, [idiff.key(i) for i in a], [idiff.key(i) for i in b], autojunk=False)
        same = [idiff.key(i) for i in a] == [idiff.key(i) for i in b]
        ok += same
        bad += not same
        if same and (args.all or str(c) in show):
            print(f"{c}: ok ({len(b)} instructions)")
        elif not same:
            print(f"{c}: ratio {sm.ratio():.3f}, ours {len(a)} instructions, original {len(b)}")
        if str(c) in show:
            for tag, i1, i2, j1, j2 in sm.get_opcodes():
                mark = {"equal": " ", "replace": "!", "delete": "<", "insert": ">"}[tag]
                for m in range(max(i2 - i1, j2 - j1)):
                    x = a[i1 + m] if i1 + m < i2 else None
                    y = b[j1 + m] if j1 + m < j2 else None
                    print(f"  {mark} {idiff.fmt(x):64} {idiff.fmt(y)}")
    print(f"== {args.name}: {ok} cases align, {bad} differ; table: original cases {otab[0]}..{sum(otab) - 1}, "
          f"ours {rtab[0]}..{sum(rtab) - 1}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
