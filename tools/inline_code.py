#!/usr/bin/env python3
"""Disassemble the code an inline function left inside its users, from the DWARF's inlined-subroutine ranges.

    python tools/inline_code.py lib/armeabi-v7a/libGTASA.so MANGLED_NAME... [-n 3] [--context 2]

An inline function has no code of its own, but each place it was inlined is a DW_TAG_inlined_subroutine with the
address ranges its instructions ended up at (DW_AT_low_pc/high_pc or DW_AT_ranges). This prints the first N such
copies, smallest first, with a few instructions of context around each range: often enough to read the inline's
body (constants, field offsets, store order) without reproducing a large user. Instructions the optimizer moved out
of the range, or shared with the caller, don't show; compare a few copies. Streams `llvm-dwarfdump --debug-info`
(about a minute for the whole file).
"""
import argparse
import re
import subprocess
import sys

DIE = re.compile(r"^0x[0-9a-f]+:(\s+)(DW_TAG_\w+)")
ATTR = re.compile(r"^\s+(DW_AT_\w+)\s+\((.*?)\)?\s*$")
RANGE = re.compile(r"\[(0x[0-9a-f]+), (0x[0-9a-f]+)\)")


def copies(binary, names):
    """{name: [(caller, [(lo, hi)...])]} for each inlined copy of the names."""
    proc = subprocess.Popen(["llvm-dwarfdump", "--debug-info", binary], stdout=subprocess.PIPE, text=True,
                            errors="replace", bufsize=1 << 20)
    out, func, cur, in_ranges = {n: [] for n in names}, None, None, False

    def flush():
        if cur and cur[0] == "DW_TAG_inlined_subroutine" and cur[2].get("origin") in out:
            r = cur[2].get("ranges") or ([cur[2]["lo"]] if "lo" in cur[2] else [])
            r = [(lo, hi) for lo, hi in r if lo and hi > lo]  # drop empty ranges (code optimized away)
            if r:
                out[cur[2]["origin"]].append((func, r))

    for line in proc.stdout:
        m = DIE.match(line)
        if m:
            flush()
            in_ranges = False
            cur = (m.group(2), len(m.group(1)), {})
            continue
        if cur is None:
            continue
        if in_ranges:
            r = RANGE.search(line)
            if r:
                cur[2].setdefault("ranges", []).append((int(r.group(1), 16), int(r.group(2), 16)))
            if line.rstrip().endswith("))") or not r:
                in_ranges = False
            continue
        a = ATTR.match(line)
        if not a:
            continue
        key, val = a.group(1), a.group(2).split(")")[0] if a.group(1) != "DW_AT_abstract_origin" else a.group(2)
        if cur[0] == "DW_TAG_subprogram":
            # a concrete function: low_pc first, then its name or what it specifies
            if key == "DW_AT_low_pc":
                cur[2]["concrete"] = True
            elif cur[2].get("concrete") and key in ("DW_AT_linkage_name", "DW_AT_specification",
                                                    "DW_AT_abstract_origin", "DW_AT_name"):
                n = re.search(r'"([^"]+)"', a.group(2))
                if n and not cur[2].get("named"):
                    func, cur[2]["named"] = n.group(1), True
            continue
        if key == "DW_AT_abstract_origin":
            o = re.search(r'"([^"]+)"', val)
            cur[2]["origin"] = o.group(1) if o else None
        elif key == "DW_AT_low_pc":
            cur[2]["low"] = int(val, 16)
        elif key == "DW_AT_high_pc":
            hi = int(val, 16)
            low = cur[2].get("low", 0)
            cur[2]["lo"] = (low, hi if hi > low else low + hi)
        elif key == "DW_AT_ranges":
            cur[2]["ranges"] = [(int(x, 16), int(y, 16)) for x, y in RANGE.findall(line)]
            in_ranges = not line.rstrip().endswith("))")
    flush()
    proc.wait()
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("names", nargs="+", help="inline functions' mangled names")
    ap.add_argument("-n", type=int, default=3, help="copies to show")
    ap.add_argument("--context", type=int, default=2, help="instructions to show around each range")
    args = ap.parse_args()
    for name, found in copies(args.binary, args.names).items():
        show(args, name, found)


def show(args, name, found):
    if not found:
        print(f"{name}: no inlined copies with address ranges")
        return
    found.sort(key=lambda c: sum(hi - lo for lo, hi in c[1]))
    print(f"{len(found)} inlined copies of {name}")
    for caller, ranges in found[:args.n]:
        print(f"== in {caller}: " + ", ".join(f"[{lo:#x}, {hi:#x})" for lo, hi in ranges))
        lo, hi = min(r[0] for r in ranges), max(r[1] for r in ranges)
        pad = 4 * args.context
        dis = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", f"--start-address={max(lo - pad, 0)}",
                              f"--stop-address={hi + pad}", args.binary], capture_output=True, text=True).stdout
        for line in dis.splitlines():
            m = re.match(r"\s*([0-9a-f]+):", line)
            if not m:
                continue
            addr = int(m.group(1), 16)
            inside = any(a <= addr < b for a, b in ranges)
            print(("  > " if inside else "    ") + line.strip()[:110])


if __name__ == "__main__":
    sys.exit(main())
