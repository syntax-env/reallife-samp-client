#!/usr/bin/env python3
"""Which globals a function of the original loads, in order: resolves each `ldr rX, [pc, #n]` ... `add rX, pc` pair.

    python tools/gotrefs.py lib/armeabi-v7a/libGTASA.so MANGLED_NAME

PIC code reaches a global through a literal word holding the distance from an `add rX, pc` to the global's GOT
entry (or to the global itself, for file-static data). This prints the symbol behind each such pair, which names
the statics a function stores to (and in what order) when reproducing it.

On the arm64 library (lib/arm64-v8a), it resolves each `adrp xN, page` ... `ldr xD, [xN, #lo12]` (a GOT slot) or
`add xD, xN, #lo12` (the global itself) instead.
"""
import argparse
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import elfmodel  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("func")
    args = ap.parse_args()
    m = elfmodel.load(args.binary)
    sym = next((s for s in m.symtab if s.name == args.func and s.size), None)
    if sym is None:
        sys.exit(f"{args.func}: not in {args.binary}")
    start = sym.value & ~1
    out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", f"--start-address={start}",
                          f"--stop-address={start + sym.size}", args.binary], capture_output=True, text=True).stdout
    got = {off: name for off, typ, name, _ in m.relocs[m.dynrel] if name}
    by_addr = {s.value & ~1: s.name for s in m.symtab if s.name and s.size}
    pending = {}
    for line in out.splitlines():
        ins = re.match(r"\s*([0-9a-f]+):\s+(\S+)\s+(.*)", line)
        if not ins:
            continue
        addr, op, operands = int(ins.group(1), 16), ins.group(2), ins.group(3)
        if m.arm64:
            page = re.match(r"(x\d+), 0x([0-9a-f]+)", operands)
            if op == "adrp" and page:
                pending[page.group(1)] = int(page.group(2), 16)
                continue
            use = re.match(r"([xw]\d+), \[?(x\d+), #(0x[0-9a-f]+|\d+)\]?$", operands)
            if op in ("ldr", "add") and use and use.group(2) in pending:
                target = pending[use.group(2)] + int(use.group(3), 0)
                name = got.get(target) if op == "ldr" else None
                print(f"{addr:x} {use.group(1)}: " + (name if name else f"{by_addr.get(target, hex(target))} (direct)"))
            continue
        lit = re.match(r"(r\d+|r12|lr), \[pc, #0x[0-9a-f]+\]\s+@ (0x[0-9a-f]+)", operands)
        if op.startswith("ldr") and lit:
            pending[lit.group(1)] = int(lit.group(2), 16)
            continue
        add = re.match(r"(r\d+|r12|lr), pc$", operands)
        if op == "add" and add and add.group(1) in pending:
            target = (addr + 4 + m.u32(pending.pop(add.group(1)))) & 0xffffffff
            name = got.get(target)
            print(f"{addr:x} {add.group(1)}: " + (name if name else f"{by_addr.get(target, hex(target))} (direct)"))


if __name__ == "__main__":
    sys.exit(main())
