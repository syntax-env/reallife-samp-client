#!/usr/bin/env python3
"""Map every function symbol in an ELF to the DWARF compile unit that covers it.

Prints a per-compile-unit summary (functions, bytes) as TSV, plus the functions
not covered by any compile unit (code linked in without debug info).
"""
import bisect
import sys

from elftools.elf.elffile import ELFFile
from elftools.elf.sections import SymbolTableSection


def cu_ranges(dwarf):
    range_lists = dwarf.range_lists()
    for cu in dwarf.iter_CUs():
        top = cu.get_top_DIE()
        name = top.attributes["DW_AT_name"].value.decode()
        attrs = top.attributes
        if "DW_AT_ranges" in attrs:
            base = attrs["DW_AT_low_pc"].value if "DW_AT_low_pc" in attrs else 0
            for r in range_lists.get_range_list_at_offset(attrs["DW_AT_ranges"].value, cu=cu):
                if hasattr(r, "begin_offset") and r.begin_offset != r.end_offset:
                    yield base + r.begin_offset, base + r.end_offset, name
        elif "DW_AT_low_pc" in attrs and "DW_AT_high_pc" in attrs:
            low = attrs["DW_AT_low_pc"].value
            high = attrs["DW_AT_high_pc"]
            end = high.value if high.form == "DW_FORM_addr" else low + high.value
            if end > low:
                yield low, end, name


def functions(elf):
    seen = set()
    for section in elf.iter_sections():
        if not isinstance(section, SymbolTableSection):
            continue
        for sym in section.iter_symbols():
            if sym["st_info"]["type"] != "STT_FUNC" or sym["st_size"] == 0 or sym["st_shndx"] == "SHN_UNDEF":
                continue
            addr = sym["st_value"] & ~1  # strip the Thumb bit
            if addr in seen:
                continue
            seen.add(addr)
            yield addr, sym["st_size"], sym.name


def main(path):
    with open(path, "rb") as f:
        elf = ELFFile(f)
        ranges = sorted(cu_ranges(elf.get_dwarf_info()))
        starts = [r[0] for r in ranges]
        per_cu = {}
        uncovered = []
        for addr, size, name in functions(elf):
            i = bisect.bisect_right(starts, addr) - 1
            if i >= 0 and ranges[i][0] <= addr < ranges[i][1]:
                n, b = per_cu.get(ranges[i][2], (0, 0))
                per_cu[ranges[i][2]] = (n + 1, b + size)
            else:
                uncovered.append((addr, size, name))

    for cu, (n, b) in sorted(per_cu.items()):
        print(f"CU\t{cu}\t{n}\t{b}")
    for addr, size, name in sorted(uncovered):
        print(f"NOCU\t{addr:#x}\t{size}\t{name}")


if __name__ == "__main__":
    main(sys.argv[1])
