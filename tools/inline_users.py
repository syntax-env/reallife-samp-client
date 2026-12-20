#!/usr/bin/env python3
"""For each inline function, the smallest original functions it was inlined into: test cases for its shape.

    python tools/inline_users.py lib/armeabi-v7a/libGTASA.so [filter] [-n 3] [--code [LINES]]

An inline function leaves no code of its own, so its source can only be checked through a function that inlined it.
The smallest such functions (by code size, fewest other inlines first) are the cheapest to reproduce: write one,
compile it with tools/cc.sh, and tools/funcdiff.py checks the inline's shape with it. filter selects inline
functions by a substring of their mangled name (e.g. 7CVector). Cached in build/.cache.
"""
import argparse
import collections
import os
import pickle
import re
import subprocess
import sys

DIE = re.compile(r"^0x[0-9a-f]+:(\s+)(DW_TAG_\w+)")
ATTR = re.compile(r"^\s+(DW_AT_\w+)\s+\((.*)\)\s*$")


def scan(binary):
    st = os.stat(binary)
    cache = os.path.join("build", ".cache",
                         f"inline_users-{os.path.basename(binary)}-{st.st_size}-{int(st.st_mtime)}.pickle")
    try:
        with open(cache, "rb") as f:
            return pickle.load(f)
    except (OSError, pickle.PickleError, EOFError):
        pass
    users = collections.defaultdict(set)  # inline linkage name -> {(function, size)}
    inlines_of = collections.defaultdict(set)  # function -> {inline names}
    proc = subprocess.Popen(["llvm-dwarfdump", "--debug-info", binary], stdout=subprocess.PIPE, text=True,
                            errors="replace", bufsize=1 << 20)
    func = None  # (depth, name, size) of the concrete subprogram being read
    cur = None  # (tag, depth, attrs) of the DIE being read

    def flush():
        nonlocal func
        if cur is None:
            return
        tag, depth, a = cur
        if tag == "DW_TAG_subprogram" and "DW_AT_low_pc" in a and "DW_AT_high_pc" in a:
            low = int(a["DW_AT_low_pc"], 16)
            hi = a["DW_AT_high_pc"]
            size = int(hi, 16) - (low if int(hi, 16) > low else 0)
            m = re.search(r'"([^"]+)"', a.get("DW_AT_specification", "") or a.get("DW_AT_abstract_origin", ""))
            name = a.get("DW_AT_linkage_name", "").strip('"') or (m.group(1) if m else None)
            func = (depth, name, size) if low and name else None
        elif tag == "DW_TAG_inlined_subroutine" and func:
            m = re.search(r'"([^"]+)"', a.get("DW_AT_abstract_origin", ""))
            if m:
                users[m.group(1)].add((func[1], func[2]))
                inlines_of[func[1]].add(m.group(1))

    for line in proc.stdout:
        m = DIE.match(line)
        if m:
            flush()
            depth = len(m.group(1))
            if func and depth <= func[0]:
                func = None
            cur = (m.group(2), depth, {})
            continue
        if cur is not None:
            m = ATTR.match(line)
            if m:
                cur[2][m.group(1)] = m.group(2)
    flush()
    proc.wait()
    out = ({k: sorted(v) for k, v in users.items()}, {k: len(v) for k, v in inlines_of.items()})
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    with open(cache, "wb") as f:
        pickle.dump(out, f, protocol=pickle.HIGHEST_PROTOCOL)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("filter", nargs="?", default="")
    ap.add_argument("-n", type=int, default=3, help="users to list per inline function")
    ap.add_argument("--code", type=int, nargs="?", const=40, default=0, metavar="LINES",
                    help="disassemble the smallest user (first LINES instructions)")
    args = ap.parse_args()
    funcs = {}
    if args.code:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import elfmodel
        funcs = {s.name: (s.value & ~1, s.size) for s in elfmodel.load(args.binary).symtab if s.type == "FUNC"}
    users, n_inlines = scan(args.binary)
    names = sorted(n for n in users if args.filter in n)
    dem = subprocess.run(["llvm-cxxfilt"], input="\n".join(names + [f for n in names for f, _ in users[n]]),
                         capture_output=True, text=True).stdout.split("\n")
    pretty = dict(zip(names + [f for n in names for f, _ in users[n]], dem))
    for n in names:
        best = sorted(users[n], key=lambda fs: (n_inlines.get(fs[0], 0), fs[1]))[:args.n]
        print(pretty.get(n, n))
        for f, size in best:
            print(f"    {size:5d} bytes, {n_inlines.get(f, 0)} inlines: {pretty.get(f, f)}  [{f}]")
        if args.code and best and best[0][0] in funcs:
            start, size = funcs[best[0][0]]
            out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", f"--start-address={start}",
                                  f"--stop-address={start + size}", args.binary], capture_output=True, text=True)
            for line in [l for l in out.stdout.splitlines()[6:] if l.strip()][:args.code]:
                print("        " + line.strip())


if __name__ == "__main__":
    sys.exit(main())
