#!/usr/bin/env python3
"""Where each compile unit's debug info is in the original's debug sections, to split them per object.

    python tools/dwarflayout.py lib/armeabi-v7a/libGTASA.so

ld concatenates each debug section's inputs in link order, so every compile unit (one per object) owns a
contiguous slice of each section. The slices start at:

- .debug_info: the unit's header; .debug_abbrev: its abbr_offset; .debug_line: DW_AT_stmt_list;
  .debug_macinfo: DW_AT_macro_info;
- .debug_loc and .debug_ranges: the lowest location / range list offset any of its DIEs uses;
- .debug_pubnames / .debug_pubtypes: the sets that name the unit;
- .debug_frame: the CIE and FDEs, by the address each FDE describes (owner from the caller).

.debug_str is merged (deduplicated) by ld, so it isn't sliced: see split.py. Cached in build/.cache.
"""
import os
import pickle
import re
import struct
import subprocess
import sys

CU_RE = re.compile(r"^(0x[0-9a-f]+): Compile Unit: length = (0x[0-9a-f]+).*abbr_offset = (0x[0-9a-f]+)")
OFFSET_ATTR = re.compile(r"^\s+(DW_AT_\w+)(?: \[\w+\])?\s+\((0x[0-9a-f]+)(:|\)|$)")
STRP = re.compile(r"\.debug_str\[0x([0-9a-f]+)\]")


def compile_units(binary):
    """[{info, length, abbrev, line, macinfo, loc, ranges, strp}] in .debug_info order (loc/ranges: lowest offset
    used; strp: the .debug_str offsets it uses)."""
    proc = subprocess.Popen(["llvm-dwarfdump", "--debug-info", "-v", binary], stdout=subprocess.PIPE, text=True,
                            errors="replace", bufsize=1 << 20)
    cus = []
    cur = None
    for line in proc.stdout:
        if line.startswith("0x"):
            m = CU_RE.match(line)
            if m:
                cur = {"info": int(m.group(1), 16), "length": int(m.group(2), 16) + 4, "abbrev": int(m.group(3), 16),
                       "line": None, "macinfo": None, "loc": None, "ranges": None, "name": None, "strp": set()}
                cus.append(cur)
            continue
        if cur is None or "DW_AT_" not in line:
            continue
        if "debug_str[" in line:
            cur["strp"].add(int(STRP.search(line).group(1), 16))
        m = OFFSET_ATTR.match(line)
        if not m:
            if cur["name"] is None and "DW_AT_name" in line:
                cur["name"] = line.split('= "', 1)[-1].rsplit('")', 1)[0] if "debug_str[" in line \
                    else line.split('("', 1)[-1].rsplit('")', 1)[0]
            continue
        attr, value, tail = m.group(1), int(m.group(2), 16), m.group(3)
        if attr == "DW_AT_stmt_list":
            cur["line"] = value if cur["line"] is None else cur["line"]
        elif attr == "DW_AT_macro_info":
            cur["macinfo"] = value if cur["macinfo"] is None else cur["macinfo"]
        elif attr == "DW_AT_ranges":
            cur["ranges"] = value if cur["ranges"] is None else min(cur["ranges"], value)
        elif tail == ":":  # a location list: "DW_AT_location (0x000b19ff: ..."
            cur["loc"] = value if cur["loc"] is None else min(cur["loc"], value)
    proc.wait()
    return cus


def sections(binary):
    out = {}
    for line in subprocess.run(["readelf", "-S", "-W", binary], capture_output=True, text=True).stdout.splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+[0-9a-f]+\s+([0-9a-f]+)\s+([0-9a-f]+)", line)
        if m:
            out[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    return out


def pub_sets(data, off, size):
    """[(offset, debug_info offset)] of the sets in a .debug_pubnames / .debug_pubtypes section."""
    out, p = [], 0
    while p < size:
        length, _, info = struct.unpack_from("<IHI", data, off + p)
        out.append((p, info))
        p += length + 4
    return out


def frame_entries(data, off, size):
    """[(offset, 'cie' or address)] of the entries in a .debug_frame section."""
    out, p = [], 0
    while p < size:
        length, cie_id = struct.unpack_from("<II", data, off + p)
        if length == 0:
            out.append((p, "zero"))
            p += 4
            continue
        if cie_id == 0xFFFFFFFF:
            out.append((p, "cie"))
        else:
            out.append((p, struct.unpack_from("<I", data, off + p + 8)[0]))
        p += length + 4
    return out


def layout(binary):
    st = os.stat(binary)
    arch = os.path.basename(os.path.dirname(os.path.abspath(binary)))  # armeabi-v7a, arm64-v8a: one cache each
    cache = os.path.join("build", ".cache", f"dwarflayout-{arch}-{os.path.basename(binary)}-{st.st_size}-"
                                            f"{int(st.st_mtime)}.pickle")
    try:
        with open(cache, "rb") as f:
            return pickle.load(f)
    except (OSError, pickle.PickleError, EOFError):
        pass
    with open(binary, "rb") as f:
        data = f.read()
    secs = sections(binary)
    out = {"cus": compile_units(binary), "sections": secs}
    for name in (".debug_pubnames", ".debug_pubtypes"):
        if name in secs:
            out[name] = pub_sets(data, *secs[name])
    if ".debug_frame" in secs:
        out[".debug_frame"] = frame_entries(data, *secs[".debug_frame"])
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    with open(cache, "wb") as f:
        pickle.dump(out, f, protocol=pickle.HIGHEST_PROTOCOL)
    return out


if __name__ == "__main__":
    lay = layout(sys.argv[1])
    cus = lay["cus"]
    print(f"{len(cus)} compile units")
    for key in ("abbrev", "line", "macinfo", "loc", "ranges"):
        vals = [c[key] for c in cus if c[key] is not None]
        inv = sum(1 for a, b in zip(vals, vals[1:]) if b < a)
        print(f"  {key}: {len(vals)} units have one, {inv} out of order")
    for name in (".debug_pubnames", ".debug_pubtypes", ".debug_frame"):
        print(f"  {name}: {len(lay.get(name, []))} entries")
