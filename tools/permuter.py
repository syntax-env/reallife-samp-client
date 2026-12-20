#!/usr/bin/env python3
"""Search the order of a block of statements for the one that matches a function, by hill climbing.

    python tools/permuter.py lib/armeabi-v7a/libGTASA.so FILE.cpp MANGLED_NAME [-n 400] [--seed 1] [-I DIR]
                             [--cases] [--exhaustive] [-j 8]

FILE.cpp holds the function, with the statements whose order is free between `// PERMUTE BEGIN` and
`// PERMUTE END` lines, one statement per line. Each candidate order is compiled with tools/cc.sh and scored by
the instructions that differ from the original (tools/funcdiff.py, plus the size difference); orders that don't
compile (a use before its definition) are skipped. Prints the best order found, and stops at a match.

`--cases` permutes a switch's cases instead of lines: the block is cut into groups at each `case`/`default` label
(a group is one or more labels and their statements), and every group must end in `break`, `return`, `continue` or
`goto`, so no order changes what the code does. Case order decides the literal pool order, compare order and tail
merging (docs/decompiling.md §4.1). `--exhaustive` tries every order instead of hill
climbing (up to 8 units: 40320 compiles), `-j` compiles that many at once.

Why order matters with the same arithmetic: without fast-math, LLVM's Reassociate pass still orders the operands
of every commutative operation by rank, lowest first (ties keep the source order), and the rank of a load or a call
is its position in the function. So where a value is loaded or computed decides operand order, and with it
registers and scheduling. See docs/headers.md.
"""
import argparse
import concurrent.futures
import itertools
import os
import random
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def split(path):
    lines = open(path).read().split("\n")
    try:
        a = next(i for i, l in enumerate(lines) if l.strip() == "// PERMUTE BEGIN")
        b = next(i for i, l in enumerate(lines) if l.strip() == "// PERMUTE END")
    except StopIteration:
        sys.exit(f"{path}: no // PERMUTE BEGIN / // PERMUTE END block")
    return lines[:a], lines[a + 1:b], lines[b + 1:]


CASE = re.compile(r"^\s*(case\b.*:|default\s*:)")
EXIT = re.compile(r"\b(break|return|continue|goto)\b[^;]*;\s*}*\s*(//.*)?$")


def case_groups(block):
    """Cut a switch body into groups at its case labels; consecutive labels stay in one group."""
    groups = []
    for line in block:
        if CASE.match(line) and (not groups or any(not CASE.match(x) and x.strip() for x in groups[-1])):
            groups.append([])
        if not groups:
            groups.append([])
        groups[-1].append(line)
    for g in groups:
        last = next((x for x in reversed(g) if x.strip() and x.strip() != "}"), "")
        if any(CASE.match(x) for x in g) and not EXIT.search(last):
            sys.exit(f"--cases: this group falls through, so its order matters:\n" + "\n".join(g))
    return groups


def score(binary, src, func, includes, tmp):
    os.makedirs(tmp, exist_ok=True)
    cpp, obj = os.path.join(tmp, "p.cpp"), os.path.join(tmp, "p.o")
    with open(cpp, "w") as f:
        f.write(src)
    r = subprocess.run([os.path.join(HERE, "cc.sh"), cpp, obj] + [f"-I{i}" for i in includes],
                       capture_output=True, cwd=ROOT)
    if r.returncode:
        return None
    out = subprocess.run([sys.executable, "-B", os.path.join(HERE, "funcdiff.py"), binary, obj, "-v", "-f", func],
                         capture_output=True, text=True, cwd=ROOT).stdout
    if out.startswith("OK"):
        return 0
    m = re.search(r"ours (\d+) bytes, original (\d+) bytes", out)
    if not m:
        return None
    diff = sum(1 for l in out.splitlines() if l.startswith("  !") and " bl" not in l)
    return diff + abs(int(m.group(1)) - int(m.group(2)))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("file")
    ap.add_argument("func")
    ap.add_argument("-n", type=int, default=400, help="candidates to try")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("-I", dest="includes", action="append", default=[os.path.join(ROOT, "src")])
    ap.add_argument("--cases", action="store_true", help="permute case groups instead of lines")
    ap.add_argument("--exhaustive", action="store_true", help="try every order (up to 8 units)")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 1, help="parallel compiles for --exhaustive")
    args = ap.parse_args()
    random.seed(args.seed)
    head, block, tail = split(args.file)
    # the source's own directory, for its quoted includes (a wip/ draft's headers are under src/)
    here = os.path.dirname(os.path.abspath(args.file))
    args.includes.append(here)
    rel = os.path.relpath(here, ROOT)
    if rel.startswith("wip" + os.sep):
        args.includes.append(os.path.join(ROOT, "src", rel[4:]))
    if args.cases:
        units = [tuple(g) for g in case_groups(block)]
        build = lambda order: "\n".join(head + [x for g in order for x in g] + tail)
        show = lambda order: "\n".join(x for g in order for x in g)
    else:
        units = block
        build = lambda order: "\n".join(head + list(order) + tail)
        show = lambda order: "\n".join(order)
    if args.exhaustive:
        return exhaustive(args, units, build, show)
    block = units
    with tempfile.TemporaryDirectory(prefix="permuter-") as tmp:
        best = list(block)
        best_score = score(args.binary, build(best), args.func, args.includes, tmp)
        if best_score is None:
            sys.exit("the file as given doesn't compile, or the function isn't in it")
        print(f"start: {best_score}")
        tried = {tuple(best)}
        for n in range(args.n):
            if best_score == 0:
                break
            cand = list(best)
            for _ in range(random.choice((1, 1, 1, 2, 3))):  # mostly single moves, sometimes a few
                i, j = random.sample(range(len(cand)), 2)
                if random.random() < 0.5:
                    cand[i], cand[j] = cand[j], cand[i]
                else:
                    cand.insert(j, cand.pop(i))
            if tuple(cand) in tried:
                continue
            tried.add(tuple(cand))
            s = score(args.binary, build(cand), args.func, args.includes, tmp)
            if s is not None and s <= best_score:
                if s < best_score:
                    print(f"{n}: {s}")
                best, best_score = cand, s
    print("MATCH" if best_score == 0 else f"best: {best_score} differing instructions")
    print(show(best))
    return 0 if best_score == 0 else 1


def exhaustive(args, units, build, show):
    if len(units) > 8:
        sys.exit(f"--exhaustive: {len(units)} units is too many orders; group them or use the hill climb")
    orders = list(itertools.permutations(range(len(units))))
    print(f"{len(orders)} orders of {len(units)} units, {args.j} at a time")
    best, best_score = None, None
    with tempfile.TemporaryDirectory(prefix="permuter-") as tmp:
        def run(n_order):
            n, order = n_order
            cand = [units[i] for i in order]
            return order, score(args.binary, build(cand), args.func, args.includes, os.path.join(tmp, str(n % args.j)))
        # one scratch directory per worker slot: chunks of j orders run together
        for c in range(0, len(orders), args.j):
            chunk = list(enumerate(orders[c:c + args.j]))
            with concurrent.futures.ThreadPoolExecutor(args.j) as ex:
                for order, s in ex.map(run, chunk):
                    if s is not None and (best_score is None or s < best_score):
                        best, best_score = order, s
                        print(f"{c}: {s}")
            if best_score == 0:
                break
    if best is None:
        sys.exit("no order compiled")
    print("MATCH" if best_score == 0 else f"best: {best_score} differing instructions")
    print(show([units[i] for i in best]))
    return 0 if best_score == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
