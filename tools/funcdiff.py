#!/usr/bin/env python3
"""Compare the functions in a compiled object against the same functions in the original binary.

Bytes covered by relocations in the object (call targets, literal pool entries, ...) are masked, since they're only
filled in at link time. Everything else must be identical for a function to match.

    funcdiff.py lib/armeabi-v7a/libGTASA.so build/foo.o [build/bar.o ...] [-f name ...] [-v] [-q]
    funcdiff.py lib/armeabi-v7a/libGTASA.so --matching build/wip.txt > build/wip-matching.csv
    funcdiff.py lib/arm64-v8a/libGTASA.so build/arm64/cc/foo.o [-f name ...] [-v]
    funcdiff.py lib/arm64-v8a/libGTASA.so --counts build/arm64/decompiled.txt > build/arm64/counts.csv

The original's architecture (ARM or AArch64) picks how relocations are masked and how -v disassembles. On ARM a
relocated word or halfword is masked whole; on AArch64 only the instruction's field the relocation fills in (an
ADRP's page, an ADD's or LDR's low 12 bits, a BL's or B's target, a GOT slot), so the opcode and registers still
count (tools/report.py's arm64 report uses this comparison). On AArch64 a B or BL that leaves the function with no
relocation is masked too (see object_functions).

The original's function table is cached in build/.cache, since parsing it takes a while.

A static initializer is named after its source file (`_GLOBAL__sub_I_Vehicle.cpp`), so a scratch copy of a unit
compiled under another name emits `_GLOBAL__sub_I_Vehicle_v2.cpp`. When an object's static initializer isn't in the
original, it's compared with the one of the original object that holds the object's other functions (printed as
`... as _GLOBAL__sub_I_Vehicle.cpp`). Sources named as the original's (the build, `--list`, `--matching`) never
need it.
"""
import argparse
import csv
import os
import pickle
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from capstone import CS_ARCH_ARM, CS_ARCH_ARM64, CS_MODE_ARM, CS_MODE_THUMB, Cs
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection
from elftools.elf.sections import SymbolTableSection

# ARM relocation types that only patch 2 bytes; everything else we see in code patches 4
NARROW_RELOCS = {102, 103}  # R_ARM_THM_JUMP11, R_ARM_THM_JUMP8
SINIT = "_GLOBAL__sub_I_"

EM_AARCH64 = 183
# AArch64 relocation types -> (bytes patched, the bits of that little-endian field the linker fills in). Any other
# type in code is masked as a whole 4-byte word.
_ADRP, _LO12, _IMM26, _IMM19, _IMM14, _IMM16 = 0x60FFFFE0, 0x003FFC00, 0x03FFFFFF, 0x00FFFFE0, 0x0007FFE0, 0x001FFFE0
A64_RELOCS = {
    257: (8, (1 << 64) - 1), 258: (4, 0xFFFFFFFF), 259: (2, 0xFFFF),   # R_AARCH64_ABS64/32/16
    260: (8, (1 << 64) - 1), 261: (4, 0xFFFFFFFF), 262: (2, 0xFFFF),   # R_AARCH64_PREL64/32/16
    **{t: (4, _IMM16) for t in range(263, 273)},                        # R_AARCH64_MOVW_UABS/SABS_G*
    273: (4, _IMM19),                                                   # LD_PREL_LO19
    274: (4, _ADRP), 275: (4, _ADRP), 276: (4, _ADRP),                  # ADR_PREL_LO21, ADR_PREL_PG_HI21(_NC)
    277: (4, _LO12), 278: (4, _LO12),                                   # ADD_ABS_LO12_NC, LDST8_ABS_LO12_NC
    279: (4, _IMM14), 280: (4, _IMM19),                                 # TSTBR14, CONDBR19
    282: (4, _IMM26), 283: (4, _IMM26),                                 # JUMP26, CALL26
    284: (4, _LO12), 285: (4, _LO12), 286: (4, _LO12), 299: (4, _LO12),  # LDST16/32/64/128_ABS_LO12_NC
    309: (4, _IMM19),                                                   # GOT_LD_PREL19
    311: (4, _ADRP), 312: (4, _LO12),                                   # ADR_GOT_PAGE, LD64_GOT_LO12_NC
}


def is_aarch64(elf):
    return elf["e_machine"] in ("EM_AARCH64", EM_AARCH64)


A64_VENEER = "e843419@"


def a64_erratum_fixes(veneers, word_at):
    """{address: the instruction word the original had there} for ld.bfd's Cortex-A53 erratum 843419 fixes: the linker
    moved an instruction after an ADRP into a veneer (an `e843419@...` symbol: that instruction, then a branch back)
    and put a branch to the veneer in its place. Our objects have the instruction in place, so the original's code is
    compared with it put back. veneers: the veneers' addresses; word_at(address): the 32-bit word there."""
    def target(at, word):
        if word >> 26 != 0b000101:  # B imm26
            return None
        off = word & 0x3FFFFFF
        return at + 4 * (off - (1 << 26) if off & (1 << 25) else off)

    out = {}
    for v in veneers:
        back = target(v + 4, word_at(v + 4))
        if back is not None and target(back - 4, word_at(back - 4)) == v:
            out[back - 4] = word_at(v)
    return out


def apply_fixes(code, addr, fixes):
    """code (the original's bytes at addr) with a64_erratum_fixes' instructions put back."""
    hits = [a for a in fixes if addr <= a < addr + len(code)]
    if not hits:
        return code
    code = bytearray(code)
    for a in hits:
        code[a - addr:a - addr + 4] = fixes[a].to_bytes(4, "little")
    return bytes(code)


def symbols(elf):
    for section in elf.iter_sections():
        if isinstance(section, SymbolTableSection):
            yield from section.iter_symbols()


def original_functions(elf):
    """name -> list of bytes for every sized function symbol in the linked binary."""
    sections = [s for s in elf.iter_sections() if s["sh_addr"] and s["sh_type"] == "SHT_PROGBITS"]
    fixes = {}
    if is_aarch64(elf):
        datas = [(s["sh_addr"], s.data()) for s in sections]

        def word_at(a):
            for base, d in datas:
                if base <= a < base + len(d):
                    return int.from_bytes(d[a - base:a - base + 4], "little")
            return 0
        fixes = a64_erratum_fixes([sym["st_value"] for sym in symbols(elf) if sym.name.startswith(A64_VENEER)],
                                  word_at)
    funcs = {}
    seen = set()
    for sym in symbols(elf):
        if sym["st_info"]["type"] != "STT_FUNC" or sym["st_size"] == 0 or sym["st_shndx"] == "SHN_UNDEF":
            continue
        addr = sym["st_value"] & ~1
        if (sym.name, addr) in seen:
            continue
        seen.add((sym.name, addr))
        for s in sections:
            if s["sh_addr"] <= addr < s["sh_addr"] + s["sh_size"]:
                start = addr - s["sh_addr"]
                code = s.data()[start:start + sym["st_size"]]
                funcs.setdefault(sym.name, []).append(apply_fixes(code, addr, fixes) if fixes else code)
                break
    return funcs


def load_original(path):
    st = os.stat(path)
    with open(path, "rb") as f:
        a64 = f.read(20)[18:20] == EM_AARCH64.to_bytes(2, "little")
    tag = "-a64v1" if a64 else ""  # the AArch64 table has the erratum fixes undone (a64_erratum_fixes)
    cache = os.path.join("build", ".cache", f"{os.path.basename(path)}-{st.st_size}-{int(st.st_mtime)}{tag}.pickle")
    try:
        with open(cache, "rb") as f:
            return pickle.load(f)
    except (OSError, pickle.PickleError, EOFError):
        pass
    with open(path, "rb") as f:
        funcs = original_functions(ELFFile(f))
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    with open(cache, "wb") as f:
        pickle.dump(funcs, f)
    return funcs


def object_functions(elf):
    """name -> (bytes, mask) for every sized function symbol in a relocatable object. The mask holds, per byte, the
    bits the linker fills in (0xff for a byte it overwrites whole); first_difference ignores them."""
    a64 = is_aarch64(elf)
    relocs = {}
    for section in elf.iter_sections():
        if isinstance(section, RelocationSection):
            target = section["sh_info"]
            for r in section.iter_relocations():
                if a64:
                    width, bits = A64_RELOCS.get(r["r_info_type"], (4, 0xFFFFFFFF))
                else:
                    width = 2 if r["r_info_type"] in NARROW_RELOCS else 4
                    bits = (1 << (8 * width)) - 1
                relocs.setdefault(target, []).append((r["r_offset"], width, bits))

    funcs = {}
    for sym in symbols(elf):
        if sym["st_info"]["type"] != "STT_FUNC" or sym["st_size"] == 0 or not isinstance(sym["st_shndx"], int):
            continue
        data = elf.get_section(sym["st_shndx"]).data()
        start = sym["st_value"] & ~1
        size = sym["st_size"]
        mask = bytearray(size)
        for offset, width, bits in relocs.get(sym["st_shndx"], []):
            for k, i in enumerate(range(offset, offset + width)):
                if start <= i < start + size:
                    mask[i - start] |= (bits >> (8 * k)) & 0xFF
        if a64:
            # The assembler resolves a call or tail call to a local function of the same section itself (no
            # relocation), so its offset depends on the size of the functions between them, which an earlier
            # mismatch in the object changes: a B/BL whose target is outside the function is masked like a relocated
            # one. Its target isn't checked, so a call to the wrong local function would still match
            for i in range(0, size - 3, 4):
                word = int.from_bytes(data[start + i:start + i + 4], "little")
                if word & 0x7C000000 == 0x14000000 and not mask[i]:
                    imm = word & _IMM26
                    if not 0 <= i + 4 * (imm - (1 << 26) if imm & (1 << 25) else imm) < size:
                        for k in range(4):
                            mask[i + k] |= (_IMM26 >> (8 * k)) & 0xFF
        funcs[sym.name] = (data[start:start + size], mask)
    return funcs


def renamed_initializers(original, names, theirs):
    """{our name: the original's} for an object's static initializer named after another file than the original
    object's (a scratch copy compiled as foo_v2.cpp): the original's of the object holding the other functions in
    `names`. {} when there's none or no telling which."""
    lost = [n for n in names if n.startswith(SINIT) and n not in theirs]
    if not lost:
        return {}
    import elfmodel
    sinit = elfmodel.load(original).static_initializer([n for n in names if n in theirs])
    return {n: sinit for n in lost} if sinit else {}


def first_difference(ours, mask, theirs):
    for i in range(min(len(ours), len(theirs))):
        if (ours[i] ^ theirs[i]) & ~mask[i] & 0xFF:
            return i
    return None if len(ours) == len(theirs) else min(len(ours), len(theirs))


ARM64 = False  # main() sets it from the original's machine: how show_diff disassembles


def disassemble(code):
    cs = Cs(CS_ARCH_ARM64, CS_MODE_ARM) if ARM64 else Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    cs.skipdata = True  # literal pools: without it, capstone stops at the first one
    return [f"{i.address:5x}: {i.bytes.hex():<9} {i.mnemonic} {i.op_str}" for i in cs.disasm(bytes(code), 0)]


def show_diff(ours, theirs, width=60):
    a, b = disassemble(ours), disassemble(theirs)
    print(f"    {'ours':<{width}} original")
    for i in range(max(len(a), len(b))):
        left = a[i] if i < len(a) else ""
        right = b[i] if i < len(b) else ""
        marker = " " if left.split(" ", 2)[1:] == right.split(" ", 2)[1:] else "!"
        print(f"  {marker} {left:<{width}} {right}")


def compare_function(code, mask, candidates):
    """None if the code matches one of the original's functions of that name, else (best candidate, difference)."""
    diffs = [first_difference(code, mask, c) for c in candidates]
    if None in diffs:
        return None
    best = max(range(len(candidates)), key=lambda i: diffs[i])
    return candidates[best], diffs[best]


def per_object(theirs, paths):
    """One line per object: OK, or which of its functions differ. A line "path<TAB>names" lists functions the
    build takes from the original (config/nonmatching.csv): they're reported, not counted as matching."""
    bad = 0
    taken_total = 0
    for line in paths:
        path, _, taken = line.partition("\t")
        taken = taken.split()
        with open(path, "rb") as f:
            ours = object_functions(ELFFile(f))
        wrong = [n for n, (code, mask) in sorted(ours.items())
                 if n not in taken and (not theirs.get(n) or compare_function(code, mask, theirs[n]) is not None)]
        taken_total += len(taken)
        if taken:
            print(f"   {path}: {', '.join(taken)} taken from the original (config/nonmatching.csv)")
        if wrong:
            bad += 1
            print(f"XX {path}: {len(ours) - len(wrong)}/{len(ours)} functions match; differ: {' '.join(wrong[:8])}"
                  + (" ..." if len(wrong) > 8 else ""))
        else:
            print(f"OK {path}: {len(ours) - len(taken)} functions" + (f" (+{len(taken)} from the original)" if taken else ""))
    print(f"\n{len(paths) - bad}/{len(paths)} objects match" +
          (f"; {taken_total} functions taken from the original" if taken_total else ""))
    return 1 if bad else 0


def matching(theirs, lines):
    """For "path<TAB>object" lines (the compiled wip/ drafts, build/wip.txt), print the CSV of each object's functions
    that match the original's: the progress report counts them. An empty object is a draft that didn't compile."""
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(["object", "function"])
    for line in lines:
        path, _, obj = line.partition("\t")
        if not os.path.getsize(path):
            continue
        with open(path, "rb") as f:
            ours = object_functions(ELFFile(f))
        for n, (code, mask) in sorted(ours.items()):
            if theirs.get(n) and compare_function(code, mask, theirs[n]) is None:
                out.writerow([obj, n])
    return 0


def counts(theirs, lines):
    """For a list of objects (one path per line; a tab and anything after it ignored), print a CSV row per object:
    its sized functions, how many match, how many have no function of that name in the original (a parameter type
    that mangles differently, `j` against `y` for a u_native), and the same in bytes; the total goes to stderr."""
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(["object", "functions", "matching", "not_in_original", "bytes", "matching_bytes"])
    tot = [0] * 5
    for line in lines:
        path = line.partition("\t")[0]
        if not os.path.getsize(path):
            continue
        with open(path, "rb") as f:
            ours = object_functions(ELFFile(f))
        row = [len(ours), 0, 0, 0, 0]
        for n, (code, mask) in ours.items():
            row[3] += len(code)
            if not theirs.get(n):
                row[2] += 1
            elif compare_function(code, mask, theirs[n]) is None:
                row[1] += 1
                row[4] += len(code)
        out.writerow([path] + row)
        tot = [a + b for a, b in zip(tot, row)]
    print(f"{tot[1]}/{tot[0]} functions match ({tot[4]}/{tot[3]} bytes); {tot[2]} not in the original",
          file=sys.stderr)
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("original", help="original linked binary (libGTASA.so)")
    parser.add_argument("objects", nargs="*", help="our compiled objects")
    parser.add_argument("--list", help="a file naming one object per line: report per object (used by make)")
    parser.add_argument("--matching", help="a file of compiled wip/ drafts (build/wip.txt): print their matching "
                        "functions as CSV (used by make report)")
    parser.add_argument("--counts", help="a file naming one object per line: print each object's function and "
                        "matching counts as CSV, and the total")
    parser.add_argument("-f", "--function", action="append", help="only compare these functions (mangled names)")
    parser.add_argument("-v", "--verbose", action="store_true", help="show a disassembly diff for mismatches")
    parser.add_argument("-q", "--quiet", action="store_true", help="only print mismatches and the summary")
    args = parser.parse_args()

    global ARM64
    with open(args.original, "rb") as f:
        ARM64 = is_aarch64(ELFFile(f))
    theirs = load_original(args.original)
    if args.counts:
        return counts(theirs, [x for x in open(args.counts).read().splitlines() if x])
    if args.matching:
        return matching(theirs, [x for x in open(args.matching).read().splitlines() if x])
    if args.list:
        return per_object(theirs, [x for x in open(args.list).read().splitlines() if x] + args.objects)
    ours, renamed = {}, {}
    for path in args.objects:
        with open(path, "rb") as f:
            funcs = object_functions(ELFFile(f))
        ours.update(funcs)
        renamed.update(renamed_initializers(args.original, funcs, theirs))

    names = args.function or sorted(ours)
    matched = 0
    matched_bytes = total_bytes = 0
    for name in names:
        if name not in ours:
            print(f"?  {name}: not in object")
            continue
        code, mask = ours[name]
        total_bytes += len(code)
        candidates = theirs.get(renamed.get(name, name))
        alias = f" as {renamed[name]}" if name in renamed else ""
        if not candidates:
            print(f"?  {name}: not in original")
            continue
        diffs = [first_difference(code, mask, c) for c in candidates]
        if None in diffs:
            matched += 1
            matched_bytes += len(code)
            if not args.quiet:
                print(f"OK {name}{alias} ({len(code)} bytes)")
            continue
        best = max(range(len(candidates)), key=lambda i: diffs[i])
        print(f"XX {name}{alias}: ours {len(code)} bytes, original {len(candidates[best])} bytes, "
              f"first difference at +{diffs[best]:#x}")
        if args.verbose:
            show_diff(code, candidates[best])

    print(f"\n{matched}/{len(names)} functions match ({matched_bytes}/{total_bytes} bytes)")
    return 0 if matched == len(names) else 1


if __name__ == "__main__":
    sys.exit(main())
