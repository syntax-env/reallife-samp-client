#!/usr/bin/env python3
"""Show an original function's instructions grouped by the source line they came from (the DWARF line table).

    python tools/lines.py lib/armeabi-v7a/libGTASA.so MANGLED... [--obj our.o] [-c] [--cols]

Each run of instructions is printed under its `file:line` (lines from inlined headers keep their header's name), so
the source's statement order, the line a branch or a shared return belongs to, and how far apart the statements
were can be read off the original. `--obj` does the same for one of our objects (compiled with -g), to compare the
two line by line; `-c` prints only the line sequence (one line per run) instead of the instructions.

The runs come from the line table itself (`llvm-dwarfdump --debug-line`, one compile unit), every row of it:
`file:0` runs are the rows for line 0, code the compiler made up or merged from several lines (a shared tail,
spills, a hoisted load), which `llvm-objdump -l` folds into the line before. `--cols` groups by
`file:line:column` instead: columns tell the operand order of conditions and the nesting depth (see
docs/decompiling.md §4.11).
"""
import argparse
import bisect
import os
import posixpath
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elfmodel  # noqa: E402

ROW = re.compile(r"^\s*0x([0-9a-f]+)\s+(\d+)\s+(\d+)\s+(\d+)\s+\d+\s+\d+\s+\d+\s*(.*)$")


def objdump(path, start=None, stop=None, section=None):
    cmd = ["llvm-objdump", "-d", "--no-show-raw-insn"]
    if start is not None:
        cmd += [f"--start-address={start:#x}", f"--stop-address={stop:#x}"]
    if section:
        cmd += [f"--section={section}"]
    return subprocess.run(cmd + [path], capture_output=True, text=True).stdout


def symbol_range(path, symbol):
    """(start, stop, section name) of a function symbol in one of our objects, or None. Disassembling by address
    range rather than --disassemble-symbols keeps going past a tbb/tbh jump table (llvm-objdump stops at its $d)."""
    from elftools.elf.elffile import ELFFile
    with open(path, "rb") as f:
        elf = ELFFile(f)
        fn = next((s for s in elf.get_section_by_name(".symtab").iter_symbols() if s.name == symbol
                   and s["st_size"] and s["st_info"]["type"] == "STT_FUNC"), None)
        if fn is None:
            return None
        start = fn["st_value"] & ~1
        return start, start + fn["st_size"], elf.get_section(fn["st_shndx"]).name


def short(name):
    """A source path as the line markers show it: from the directory under Code/, `..`s resolved."""
    name = posixpath.normpath(name.replace("\\", "/"))
    while name.startswith("../"):
        name = name[3:]
    return name.split("Code/")[-1]


def table(text):
    """Parse `llvm-dwarfdump --debug-line [-v]` output: [(file names, [rows], [set_address offsets])], one per
    line table; each row is (address, file index, line, column, flags), with an `end_sequence` row closing each
    sequence."""
    out, dirs, files, rows, sets, cur = [], {}, {}, None, None, None
    for l in text.splitlines():
        if l.startswith("debug_line["):
            dirs, files, rows, sets = {}, {}, [], []
            out.append((files, rows, sets))
            continue
        m = re.match(r'^include_directories\[\s*(\d+)\] = "(.*)"', l)
        if m:
            dirs[int(m.group(1))] = m.group(2)
            continue
        m = re.match(r"^file_names\[\s*(\d+)\]:", l)
        if m:
            cur = int(m.group(1))
            continue
        m = re.match(r'^\s+name: "(.*)"', l)
        if m and cur is not None:
            files[cur] = m.group(1)
            continue
        m = re.match(r"^\s+dir_index: (\d+)", l)
        if m and cur is not None:
            d = dirs.get(int(m.group(1)))
            files[cur] = short(f"{d}/{files[cur]}" if d else files[cur])
            cur = None
            continue
        m = re.match(r"^(0x[0-9a-f]+): 00 DW_LNE_set_address", l)
        if m and rows is not None:
            sets.append((int(m.group(1), 16), len(rows)))
            continue
        m = ROW.match(l)
        if m and rows is not None:
            rows.append((int(m.group(1), 16), int(m.group(4)), int(m.group(2)), int(m.group(3)), m.group(5)))
    return out


def row_list(path, start, stop, symbol=None):
    """The line table's rows covering [start, stop) of the original (or `symbol` in one of our objects), as
    [(address, 'file:line:column')] in address order; where several rows share an address, the last one holds."""
    if symbol is None:
        out = subprocess.run(["llvm-dwarfdump", f"--lookup={start:#x}", path], capture_output=True, text=True).stdout
        m = re.search(r"DW_AT_stmt_list\s+\((0x[0-9a-f]+)\)", out)
        if not m:
            return []
        files, seq, _ = table(subprocess.run(["llvm-dwarfdump", f"--debug-line={m.group(1)}", path],
                                             capture_output=True, text=True).stdout)[0]
    else:
        # an object's sequences all start at 0: take the one whose DW_LNE_set_address is relocated against the
        # function's section
        from elftools.elf.elffile import ELFFile
        from elftools.elf.relocation import RelocationSection
        with open(path, "rb") as f:
            elf = ELFFile(f)
            symtab = elf.get_section_by_name(".symtab")
            fn = next((s for s in symtab.iter_symbols() if s.name == symbol and s["st_size"]
                       and s["st_info"]["type"] == "STT_FUNC"), None)
            if fn is None:
                return []
            start, stop = fn["st_value"] & ~1, (fn["st_value"] & ~1) + fn["st_size"]
            relocs = {}
            for sec in elf.iter_sections():
                if isinstance(sec, RelocationSection) and sec.name in (".rel.debug_line", ".rela.debug_line"):
                    for r in sec.iter_relocations():
                        s = symtab.get_symbol(r["r_info_sym"])
                        base = s["st_value"] & ~1 if s["st_info"]["type"] != "STT_SECTION" else 0
                        relocs[r["r_offset"]] = (s["st_shndx"], base)
        files, rows, sets = table(subprocess.run(["llvm-dwarfdump", "--debug-line", "-v", path],
                                                 capture_output=True, text=True).stdout)[0]
        seq = []
        for (off, first), (_, last) in zip(sets, sets[1:] + [(None, len(rows))]):
            target = next((relocs[o] for o in range(off, off + 8) if o in relocs), None)
            if target and target[0] == fn["st_shndx"]:
                seq = [(r[0] + target[1],) + r[1:] for r in rows[first:last]]
                break
    out = []
    for addr, file, line, col, flags in seq:
        if not start <= addr < stop or "end_sequence" in flags:
            continue
        loc = f"{files.get(file, '?')}:{line}:{col}"
        if out and out[-1][0] == addr:
            out[-1] = (addr, loc)
        else:
            out.append((addr, loc))
    return out


def runs(path, start=None, stop=None, symbol=None, cols=False):
    """(location, [(address, instruction)]) in address order for [start, stop) of the original (or `symbol` in one
    of our objects): every instruction under the line-table row that covers it, as 'file:line' with the path
    shortened ('file:line:column' with `cols`). Instructions before the first row are under '?'."""
    rows = row_list(path, start, stop, symbol)
    addrs = [a for a, _ in rows]
    out = []
    section = None
    if symbol:
        r = symbol_range(path, symbol)
        if r is None:
            return []
        start, stop, section = r
    for l in objdump(path, start, stop, section).splitlines():
        m = re.match(r"^\s+([0-9a-f]+):\s+(.*)$", l)
        if not m:
            continue
        k = bisect.bisect_right(addrs, int(m.group(1), 16)) - 1
        loc = rows[k][1] if k >= 0 else "?"
        if not cols and loc != "?":
            loc = loc.rsplit(":", 1)[0]
        ins = re.sub(r"\s*@ imm = #-?0x[0-9a-f]+$", "", m.group(2)).strip().replace("\t", " ")
        if out and out[-1][0] == loc:
            out[-1][1].append((m.group(1), ins))
        else:
            out.append((loc, [(m.group(1), ins)]))
    return out


def show(title, rs, compact):
    print(f"== {title}")
    for loc, ins in rs:
        if compact:
            print(f"  {loc}  ({len(ins)})")
            continue
        print(f"; {loc}")
        for addr, i in ins:
            print(f"    {addr}: {i}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("names", nargs="+")
    ap.add_argument("--obj", help="also show this object's copy of each function")
    ap.add_argument("-c", action="store_true", help="only the sequence of lines")
    ap.add_argument("--cols", action="store_true", help="group by line and column")
    args = ap.parse_args()
    model = elfmodel.load(args.binary)
    funcs = {s.name: (s.value & ~1, s.size) for s in model.symtab if s.type == "FUNC"}
    for name in args.names:
        if name not in funcs:
            print(f"{name}: not in the symbol table")
            continue
        addr, size = funcs[name]
        show(f"{name} (original)", runs(args.binary, addr, addr + size, cols=args.cols), args.c)
        if args.obj:
            show(f"{name} (ours)", runs(args.obj, symbol=name, cols=args.cols), args.c)


if __name__ == "__main__":
    main()
