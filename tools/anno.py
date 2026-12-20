#!/usr/bin/env python3
"""Disassemble functions with what each instruction refers to: GOT slots, call targets, strings, float constants.

    python tools/anno.py lib/armeabi-v7a/libGTASA.so MANGLED... [--obj our.o] [-l]
    python tools/anno.py lib/armeabi-v7a/libGTASA.so --words ADDR N     # N words at ADDR: hex, int, float
    python tools/anno.py lib/armeabi-v7a/libGTASA.so --ptrs ADDR N      # N pointers at ADDR, each described
    python tools/anno.py lib/arm64-v8a/libGTASA.so MANGLED...           # the same for the arm64 library

For the original, PC-relative literals are followed to what they address (`-> GOT->CWorld::Players`, a string, a
data symbol), calls and tail calls through the PLT get their symbol, and `vldr`/`adr` constants are shown. With
`--obj`, the same function in one of our objects is shown with its relocations instead. `-l` adds the source line
each run of instructions came from (the DWARF line table, as tools/lines.py reads it). Literal pool words are
printed as `.word`, from the mapping symbols, rather than decoded as code.

On the arm64 library, `adrp` + `add`/`ldr` pairs are followed instead (tools/armdis.py), and `--ptrs` reads 8-byte
pointers, taking each from its dynamic relocation (the file holds 0 where a RELA relocation fills it in).
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import armdis  # noqa: E402


def show(title, start, size, items, lines):
    print(f"== {title} @ {start:#x} ({size} bytes)")
    for it in items:
        if it.addr in lines:
            print(f"    ; {lines[it.addr]}")
        note = f"  {it.note}" if it.note else ""
        print(f"  {it.offset:5x}: {it.mnemonic:8s} {it.op_str:34s}{note}".rstrip())


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("names", nargs="*")
    ap.add_argument("--obj", help="show the functions from this object instead of the original")
    ap.add_argument("-l", "--lines", action="store_true", help="mark the source line of each run")
    ap.add_argument("--words", nargs=2, metavar=("ADDR", "N"), help="dump N words at ADDR of the original")
    ap.add_argument("--ptrs", nargs=2, metavar=("ADDR", "N"), help="describe N pointers at ADDR of the original")
    args = ap.parse_args()

    orig = armdis.Original(args.binary)
    if args.words or args.ptrs:
        a0, n = int((args.words or args.ptrs)[0], 0), int((args.words or args.ptrs)[1])
        if args.ptrs and orig.m.arm64:
            relocs = {off: v for off, _, _, v in orig.m.relocs[".rela.dyn"]}
            for i in range(n):
                v = relocs.get(a0 + 8 * i, orig.m.u64(a0 + 8 * i))
                print(f"[{i}] {v:#018x} {orig.describe(v) or ''}")
            return 0
        for i in range(n):
            b = orig.m.read(a0 + 4 * i, 4)
            v = int.from_bytes(b, "little")
            if args.words:
                print(f"[{i}] {v:#010x} {struct.unpack('<i', b)[0]} {struct.unpack('<f', b)[0]!r}")
            else:
                print(f"[{i}] {v:#010x} {orig.describe(v) or ''}")
        return 0
    if not args.names:
        ap.error("give function names, --words or --ptrs")
    obj = armdis.Object(args.obj) if args.obj else None
    status = 0
    for name in args.names:
        try:
            if obj:
                start, size, items = obj.function(name)
                lines = armdis.line_map(args.obj, start, size, symbol=name) if args.lines else {}
                # objdump on an object prints section offsets: the same addresses as the items'
            else:
                start, size, items = orig.function(name)
                lines = armdis.line_map(args.binary, start, size) if args.lines else {}
        except KeyError as e:
            print(e.args[0])
            status = 1
            continue
        show(f"{name}{' (ours)' if obj else ''}", start, size, items, lines)
    return status


if __name__ == "__main__":
    sys.exit(main())
