#!/usr/bin/env python3
"""Why a loop's phis come out in another order: simulate the order in which clang 5's first SROA hands a function's
scalar locals to mem2reg (PromoteMemToReg), and search for alloca populations that give a wanted order.

    python tools/m2rorder.py SRC.cpp MANGLED [-I DIR ...] [--search A,B,...] [--split N:K] [-v]

How it works (LLVM 5, docs/symptoms/mem2reg-phi-order.md): SROA visits the entry block's allocas from the last to the
first and passes the promotable ones to mem2reg in that order. mem2reg walks the list; an alloca it can promote on a
quick path (a single store that dominates every load, or all uses in one block) is removed by moving the list's
*last* entry into its slot, which is processed next. Every other alloca gets its phis inserted at the *front* of
their blocks, so a block's phis end up in the reverse of the order these allocas were processed. The phi order of a
loop's variables therefore depends on how many quick-path allocas the function has, and where: a temporary, a local
with an initialiser or a dead local changes it, not just the declaration order.

The tool compiles SRC with the original flags (`-mllvm -print-after-all`), takes SROA's input and output for MANGLED,
prints each promotable alloca (by its DWARF name) and whether it takes the quick path, the simulated processing order,
and the real phi order SROA left in each block with more than one phi. With `--search A,B,...` (alloca numbers as
printed, in the processing order wanted, i.e. the reverse of the wanted phi order) it lists the small changes to the
alloca population that give that order: one alloca's quick path flipped, one or more quick-path / other allocas added
at a position, one deleted, and pairs of these. Those point at the source shape to look for (an initialiser on a
declaration, a temporary, a local the DWARF has and the source lacks, ...).

Limits: only the first SROA run is modelled (allocas that escape into calls, such as most aggregates, are promoted
after inlining in a separate batch, whose phis go in front of the first batch's); an aggregate SROA splits in its first
run (a copied temporary) needs `--split N:K` (its K parts, each assumed to take the quick path).
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def compile_dumps(src, mangled, incs):
    with tempfile.TemporaryDirectory() as tmp:
        cc = [os.path.join(HERE, "cc.sh"), src, os.path.join(tmp, "x.o"), "-Isrc"] + ["-I" + i for i in incs]
        r = subprocess.run(cc + ["-mllvm", "-print-after-all", "-mllvm", "-filter-print-funcs=" + mangled],
                           capture_output=True, text=True)
        dumps = re.split(r"^\*\*\* IR Dump After (.*) \*\*\*$", r.stderr, flags=re.M)
        subprocess.run(cc[:2] + [os.path.join(tmp, "x.ll"), "-S", "-emit-llvm", "-Xclang", "-disable-llvm-passes"]
                       + cc[3:], capture_output=True, check=True)
        module = open(os.path.join(tmp, "x.ll")).read()
    if len(dumps) < 5:
        sys.exit(f"no IR dumps for {mangled}:\n{r.stderr[-2000:]}")
    pre = dumps[2]  # after the first SimplifyCFG: SROA's input
    sroa = next(dumps[i + 1] for i in range(1, len(dumps), 2) if dumps[i] == "SROA")
    # names: the k-th alloca of the unoptimised function is the k-th alloca of SROA's input
    m = re.search(r"^define [^\n]*@" + re.escape(mangled) + r"\(.*?^}", module, re.M | re.S)
    names = []
    if m:
        var = dict(re.findall(r'^(!\d+) = !DILocalVariable\(name: "([^"]+)"', module, re.M))
        decl = dict(re.findall(r"llvm\.dbg\.declare\(metadata \S+ (%[\w.]+), metadata (!\d+)", m.group(0)))
        for a in re.findall(r"^  (%[\w.]+) = alloca", m.group(0), re.M):
            names.append(var.get(decl.get(a), "?"))
    return pre, sroa, names


def parse(text):
    blocks, cur = [], None
    for ln in text.split("\n"):
        if ln.startswith("define"):
            cur = ("entry", [])
            blocks.append(cur)
        elif re.match(r"; <label>:(\d+):", ln):
            cur = ("%" + re.match(r"; <label>:(\d+):", ln).group(1), [])
            blocks.append(cur)
        elif ln.startswith("}") and cur:
            break
        elif cur is not None and ln.startswith("  ") and ln.strip():
            s = re.sub(r", !.*$", "", ln.strip())
            if cur[1] and cur[1][-1].startswith("switch") and not cur[1][-1].endswith("]"):
                cur[1][-1] += " " + s
            else:
                cur[1].append(s)
    return blocks


def analyse(blocks):
    """The promotable scalar allocas in entry order and whether mem2reg takes its quick path for each."""
    bindex = {n: i for i, (n, _) in enumerate(blocks)}
    succ = [[bindex[x] for x in re.findall(r"label (%\d+)", ins[-1])] for _, ins in blocks]
    pred = [[] for _ in blocks]
    for i, ss in enumerate(succ):
        for s in ss:
            pred[s].append(i)
    order, seen, stack = [], {0}, [(0, iter(succ[0]))]
    while stack:
        v, it = stack[-1]
        for w in it:
            if w not in seen:
                seen.add(w)
                stack.append((w, iter(succ[w])))
                break
        else:
            order.append(v)
            stack.pop()
    rpo = order[::-1]
    rpon = {b: i for i, b in enumerate(rpo)}
    idom, changed = {0: 0}, True

    def intersect(x, y):
        while x != y:
            while rpon[x] > rpon[y]:
                x = idom[x]
            while rpon[y] > rpon[x]:
                y = idom[y]
        return x
    while changed:
        changed = False
        for b in rpo[1:]:
            ps = [p for p in pred[b] if p in idom]
            nd = ps[0]
            for p in ps[1:]:
                nd = intersect(p, nd)
            if idom.get(b) != nd:
                idom[b], changed = nd, True

    def dominates(x, y):
        while x != y:
            if y == 0:
                return False
            y = idom[y]
        return True

    allocas = [(m.group(1), m.group(2)) for s in blocks[0][1]
               for m in [re.match(r"(%\d+) = alloca (.*?)(, align \d+)?$", s)] if m]
    aset = {x for x, _ in allocas}
    use, bitcasts, escape = {x: [] for x in aset}, {}, set()
    for bi, (_, ins) in enumerate(blocks):
        for ii, s in enumerate(ins):
            if "llvm.dbg.declare" in s or " = alloca " in s or "llvm.lifetime" in s:
                continue
            m = re.match(r"(%\d+) = bitcast \S+ (%\d+) to i8\*$", s)
            if m and m.group(2) in aset:
                bitcasts[m.group(1)] = m.group(2)
                continue
            refs = re.findall(r"%\d+\b", s)
            m = re.match(r"%\d+ = load (volatile )?[^,]+, \S+ (%\d+)(, align \d+)?", s)
            if m and m.group(2) in aset:
                if m.group(1):
                    escape.add(m.group(2))
                use[m.group(2)].append(("L", bi, ii))
                refs = [r for r in refs if r != m.group(2)]
            m = re.match(r"store (volatile )?(.+?) (%\d+|[^,]+), (\S+) (%\d+)(, align \d+)?", s)
            if m and m.group(5) in aset:
                if m.group(1):
                    escape.add(m.group(5))
                use[m.group(5)].append(("S", bi, ii))
                refs.remove(m.group(5))
            for r in refs:
                escape.add(bitcasts.get(r, r))

    def scalar(t):
        return t.endswith("*") or not t.startswith(("%", "[", "<", "{"))

    def quick(x):
        us = use[x]
        st = [u for u in us if u[0] == "S"]
        if len(st) == 1 and all(k != "L" or (st[0][2] < i if b == st[0][1] else dominates(st[0][1], b))
                                for k, b, i in us):
            return True
        if len({b for _, b, _ in us}) <= 1:
            sts = [i for k, _, i in us if k == "S"]
            return all(not sts or any(s < i for s in sts) for k, _, i in us if k == "L")
        return False
    return [(x, t, quick(x)) for x, t in allocas if x not in escape and scalar(t)], [x for x, _ in allocas]


def run(seq):
    """seq: (name, quick) in entry order -> the names that get phis, in mem2reg's processing order."""
    lst, out, i = list(seq[::-1]), [], 0
    while i < len(lst):
        if lst[i][1]:
            lst[i] = lst[-1]
            lst.pop()
            continue
        out.append(lst[i][0])
        i += 1
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src")
    ap.add_argument("mangled")
    ap.add_argument("-I", dest="incs", action="append", default=[])
    ap.add_argument("--search", default="", help="alloca numbers in the wanted processing order")
    ap.add_argument("--split", default="", help="N:K,... the aggregate %%N is split into K quick-path parts")
    ap.add_argument("-v", action="store_true", help="print every alloca")
    a = ap.parse_args()

    pre, sroa, names = compile_dumps(a.src, a.mangled, a.incs or [os.path.dirname(a.src)])
    prom, all_allocas = analyse(parse(pre))
    name = {x: (names[k] if k < len(names) else "?") for k, x in enumerate(all_allocas)}
    splits = dict(("%" + y.split(":")[0], int(y.split(":")[1])) for y in a.split.split(",") if y)
    base = []
    for x in all_allocas:
        if x in splits:
            base += [(f"{x}.{k}", True) for k in range(splits[x])]
        else:
            base += [(p, q) for p, t, q in prom if p == x]
    if a.v:
        for x, t, q in prom:
            print(f"{x:>6} {name[x]:<24} {t:<28} {'quick path' if q else 'phis'}")
    order = run(base)
    print("processing order (phis go in the reverse order):", " ".join(f"{x}:{name.get(x, x)}" for x in order))
    # the real phi order after SROA, by block
    declvar = dict(re.findall(r"llvm\.dbg\.declare\(metadata \S+ (%\d+), metadata (!\d+)", pre))
    var2a = {v: k for k, v in declvar.items()}
    print("phis after SROA (block: allocas):")
    for blk in re.split(r"\n(?=; <label>:\d+:)", sroa):
        phis = re.findall(r"^  (%\d+) = phi ", blk, re.M)
        if len(phis) < 2:
            continue
        dv = dict(re.findall(r"dbg\.value\(metadata \S+ (%\d+), i64 0, metadata (!\d+)", blk))
        lab = re.match(r"; <label>:(\d+):", blk)
        shown = [var2a.get(dv.get(p), "?") for p in phis]
        print(f"  {lab.group(1) if lab else 'entry'}: " + " ".join(f"{x}:{name.get(x, x)}" for x in shown))
    if not a.search:
        return
    want = ["%" + w for w in a.search.split(",")]

    def good(seq):
        return [x for x in run(seq) if x in want] == want
    labels = [x for x, _ in base] + ["END"]
    found = []
    for i in range(len(base)):
        s2 = list(base)
        s2[i] = (base[i][0], not base[i][1])
        if good(s2):
            found.append(f"flip {base[i][0]}")
        if good(base[:i] + base[i + 1:]):
            found.append(f"delete {base[i][0]}")
    for i in range(len(base) + 1):
        for q in (True, False):
            for k in range(1, 9):
                if good(base[:i] + [("NEW", q)] * k + base[i:]):
                    found.append(f"add {k} {'quick-path' if q else 'other'} before {labels[i]}")
                    break
    for i in range(len(base)):
        for j in range(i + 1, len(base)):
            s2 = list(base)
            s2[i], s2[j] = (base[i][0], not base[i][1]), (base[j][0], not base[j][1])
            if good(s2):
                found.append(f"flip {base[i][0]} and {base[j][0]}")
    print("already in that order" if good(base) else "changes that give it:")
    for f in found:
        print("  " + f)


if __name__ == "__main__":
    main()
