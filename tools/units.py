#!/usr/bin/env python3
"""List the original objects (units) of libGTASA.so in link order, with their source files and .text ranges.

    units.py lib/armeabi-v7a/libGTASA.so [-o config/units.csv]

The symbol table has a FILE symbol per input object (ARM-Android-NVIDIA/OSWFinalRelease/General.o, NDK objects),
followed by that object's local symbols, in link order. The ARM mapping symbols among them ($t/$a/$d) mark where the
object's code lies in .text. Each object is paired with its DWARF compile unit by file name and, where names
repeat, by which compile unit's address ranges hold the object's code.

Columns: order, object, source (in the mirrored tree, see docs/source-layout.md), language, area, text_ranges
(start-end, end exclusive; an object can have two: its .text.startup and its .text), text_bytes, and flags.

    units.py lib/arm64-v8a/libGTASA.so [-o config/units-arm64.csv]

The arm64 binary has the same objects in the same order; this writes their arm64 code ranges (see arm64()).
"""
import argparse
import bisect
import collections
import csv
import os
import posixpath
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dwarf2h import PROJECT_ROOTS, norm_path  # noqa: E402

PROJECT_PREFIX = "ARM-Android-NVIDIA/OSWFinalRelease/"


def run(*cmd):
    return subprocess.run(cmd, check=True, capture_output=True, text=True, errors="replace").stdout


def objects(binary):
    """[(name, [mapping symbol addresses in .text])] in symbol-table order."""
    text_index = None
    for line in run("readelf", "-S", "-W", binary).splitlines():
        m = re.match(r"\s*\[\s*(\d+)\]\s+\.text\s", line)
        if m:
            text_index = m.group(1)
    out = []
    cur = None
    for line in run("readelf", "-s", "-W", binary).splitlines():
        f = line.split(None, 7)  # the name may contain spaces ("WidgetButtonVCShoot .o")
        if len(f) < 7 or not f[0].endswith(":"):
            continue
        if f[3] == "FILE":
            cur = (f[7] if len(f) > 7 else "", [])
            out.append(cur)
        elif cur is not None and f[4] == "LOCAL" and f[6] == text_index and len(f) > 7 and f[7][:2] in ("$t", "$a", "$d"):
            cur[1].append(int(f[1], 16) & ~1)
        elif f[4] != "LOCAL":
            cur = None  # globals follow the locals
    return out


def text_start(secs):
    return secs[".text"][0]


def compile_units(binary):
    """[{name, lang, ranges}] from the top-level compile unit DIEs."""
    text = run("llvm-dwarfdump", "--debug-info", "--recurse-depth=0", binary)
    cus = []
    for block in text.split("DW_TAG_compile_unit")[1:]:
        name = re.search(r'DW_AT_name\s+\("(.*)"\)', block)
        lang = re.search(r"DW_AT_language\s+\((\w+)\)", block)
        ranges = [(int(a, 16), int(b, 16)) for a, b in re.findall(r"\[(0x[0-9a-f]+), (0x[0-9a-f]+)\)", block)]
        low = re.search(r"DW_AT_low_pc\s+\((0x[0-9a-f]+)\)", block)
        high = re.search(r"DW_AT_high_pc\s+\((0x[0-9a-f]+)\)", block)
        if low and high and not ranges:
            ranges = [(int(low.group(1), 16), int(high.group(1), 16))]
        cus.append({"name": name.group(1).replace("\\\\", "\\") if name else "",
                    "lang": lang.group(1) if lang else "", "ranges": ranges})
    return cus


def variable_addresses(binary):
    """[[addresses of the variables each compile unit defines]], in compile unit order."""
    proc = subprocess.Popen(["llvm-dwarfdump", "--debug-info", binary], stdout=subprocess.PIPE, text=True,
                            errors="replace", bufsize=1 << 20)
    out = []
    for line in proc.stdout:
        if "DW_TAG_compile_unit" in line:
            out.append([])
        elif "DW_OP_addr 0x" in line and out:
            out[-1].append(int(line.split("DW_OP_addr ")[1].split(")")[0].split(",")[0], 16))
    proc.wait()
    return out


def dynamic_symbols(binary):
    """[(string offset, value, shndx)] of the defined dynamic symbols, read from .dynsym itself. ld.bfd adds names
    to .dynstr as it first meets each symbol, reading the objects in link order, so a name's offset says when."""
    import struct
    secs = {}
    for line in run("readelf", "-S", "-W", binary).splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)", line)
        if m:
            secs[m.group(1)] = (int(m.group(3), 16), int(m.group(4), 16))
    with open(binary, "rb") as f:
        off, size = secs[".dynsym"]
        f.seek(off)
        data = f.read(size)
    out = []
    for i in range(0, size, 16):
        name, value, _, _, _, shndx = struct.unpack_from("<IIIBBH", data, i)
        if shndx != 0 and name:
            out.append((name, value, shndx))
    return out


def sections(binary):
    """{name: (address, size)} of the allocated sections."""
    out = {}
    for line in run("readelf", "-S", "-W", binary).splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)", line)
        if m and int(m.group(2), 16):
            out[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    return out


def tree_path(cu_name):
    """C:/Projects/GTASANew/Code/AndNSight/../Core\\General.cpp -> Code/Core/General.cpp"""
    p = cu_name.replace("\\", "/")
    if not re.match(r"[A-Za-z]:/", p) and not p.startswith("/"):
        p = "C:/Projects/GTASANew/Code/AndNSight/" + p
    p = norm_path(p)
    for root, out in PROJECT_ROOTS:
        if p.lower().startswith(root):
            return out + p[len(root):]
    return None


# Progress areas (docs/progress-tracking.md). Third-party code with upstream source isn't counted; unity builds that
# mix it with counted code are "mixed" and get split per function when reporting.
AREA_RULES = [
    ("Code/Android/OSWrapperInt.cpp", "platform"),  # War Drum's OS wrapper and NVIDIA helpers, one unity build
    ("Code/Android/OpenALSoftInt.c", "thirdparty"),  # OpenAL Soft 1.15.1 (upstream) plus alConfigMob.c (counted)
    ("Code/Android/MPG123.c", "thirdparty"),
    ("Code/jpeg/jpeg.cpp", "game"),                 # glue, not libjpeg
    ("Code/jpeg/", "thirdparty"),
    ("RWMBR/SDK/tool/png/rtpng.cpp", "renderware"),  # glue, not libpng
    ("RWMBR/SDK/tool/png/", "thirdparty"),
    ("OSWrapper/", "platform"),
    ("Code/", "game"),
    ("RWMBR/", "renderware"),
]


MIXED = {"Code/Android/OSWrapperInt.cpp", "Code/Android/OpenALSoftInt.c"}


def area(path):
    if path is None:
        return "ndk"
    for prefix, a in AREA_RULES:
        if path == prefix or path.startswith(prefix) and prefix.endswith("/"):
            return a
    return "other"


def arm64(binary, out, units_csv="config/units.csv"):
    """config/units-arm64.csv: armv7's objects (the same 715 compile units, in the same link order), with the arm64
    binary's code ranges. The arm64 symbol table keeps every object's own FILE symbol (its source as the compiler was
    given it) and LLVM's numbered mapping symbols ($x.N) at the start of each of its code sections, so an object's
    code ranges are the runs of its $x symbols, cut by the other objects' and by ld's erratum veneer sections (its
    own unnumbered $x). The link order is checked against .debug_info's (each object's $d there)."""
    import elf64
    f = elf64.ElfFile(binary)
    with open(units_csv) as fh:
        rows = list(csv.DictReader(fh))
    by_src = {r["source"]: r for r in rows if r["source"]}
    secname = {s.index: s.name for s in f.sections}
    files = [s for s in f.symtab if s.type == 4]
    owner, problems = {}, []
    for k, s in enumerate(files):
        if s.name == "crtbegin_so.c":
            owner[k] = rows[0]
        elif s.name:
            src = tree_path(s.name)
            if src not in by_src:
                problems.append(f"FILE {s.name}: no unit for {src}")
            else:
                owner[k] = by_src[src]
    marks, info = [], []
    for s in f.symtab:
        if s.obj is None or s.bind != 0 or not s.name.startswith("$"):
            continue
        name = secname.get(s.shndx)
        r = owner.get(s.obj)
        if name == ".text":
            marks.append((s.value, r["order"] if r else None))  # None: ld's veneer sections
        elif name == ".debug_info" and r:
            info.append((s.value, int(r["order"])))
    info.sort()
    if [o for _, o in info] != sorted(o for _, o in info):
        problems.append(".debug_info's order isn't config/units.csv's")
    text = f.sec[".text"]
    marks.sort(key=lambda x: x[0])
    runs = []
    for a, o in marks:
        if not runs or runs[-1][1] != o:
            runs.append([a, o])
    ranges = collections.defaultdict(list)
    for (a, o), nxt in zip(runs, runs[1:] + [[text.end, None]]):
        if o is not None:
            ranges[o].append((a, nxt[0]))
    present = {r["order"] for r in owner.values()}
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    n = 0
    with open(out, "w", newline="") as fh:
        w = csv.writer(fh, lineterminator="\n")
        w.writerow(["order", "object", "source", "language", "area", "text_ranges", "text_bytes", "flags"])
        for r in rows:
            if r["area"] == "ndk" and r["order"] not in present:
                continue  # no NDK library code in the arm64 link (crtend_so.o has no symbols of its own)
            rs = sorted(ranges.get(r["order"], []))
            w.writerow([r["order"], r["object"], r["source"], r["language"], r["area"],
                        " ".join(f"{a:#x}-{b:#x}" for a, b in rs), sum(b - a for a, b in rs), r["flags"]])
            n += 1
    print(f"{n} objects -> {out}")
    for p in problems:
        print("  " + p)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("-o", "--out", default="config/units.csv")
    args = ap.parse_args()
    with open(args.binary, "rb") as fh:
        if fh.read(5) == b"\x7fELF\x02":
            return arm64(args.binary, args.out if args.out != "config/units.csv" else "config/units-arm64.csv")

    objs = objects(args.binary)
    cus = compile_units(args.binary)
    for cu, addrs in zip(cus, variable_addresses(args.binary)):
        cu["vars"] = addrs
    secs = sections(args.binary)
    by_stem = collections.defaultdict(list)
    for cu in cus:
        stem = posixpath.splitext(posixpath.basename(cu["name"].replace("\\", "/")))[0].lower()
        by_stem[stem].append(cu)

    rows, problems = [], []
    used = set()
    for order, (name, maps) in enumerate(objs):
        project = name.startswith(PROJECT_PREFIX)
        stem = posixpath.splitext(posixpath.basename(name))[0].lower()
        cands = [c for c in by_stem.get(stem, []) if id(c) not in used] if project else []
        if project and not cands and name.endswith(".obj"):
            # Visual Studio names the second of two same-named sources MemoryMgr1.obj
            cands = [c for c in by_stem.get(stem.rstrip("0123456789"), []) if id(c) not in used]
        if len(cands) > 1 and maps:
            def held(c):
                return sum(1 for a in maps if any(lo <= a < hi for lo, hi in c["ranges"]))
            cands.sort(key=held, reverse=True)
        cu = cands[0] if cands else None
        flags = []
        if project and cu is None:
            problems.append(f"no compile unit for {name}")
            flags.append("nocu")
        if project and len(cands) > 1 and not maps:
            flags.append("ambiguous")
            problems.append(f"{name}: {len(cands)} compile units with that name and no code to tell them apart")
        if cu is not None:
            used.add(id(cu))
        src = tree_path(cu["name"]) if cu else None
        if src in MIXED:
            flags.append("mixed")  # unity build of counted and uncounted code: split per function when reporting
        rows.append({"symtab": order, "object": name, "source": src or "", "vars": cu["vars"] if cu else [],
                     "cu_index": cus.index(cu) if cu else None,
                     "language": {"DW_LANG_C_plus_plus": "c++", "DW_LANG_C99": "c", "DW_LANG_C89": "c"}.get(
                         cu["lang"], cu["lang"]) if cu else "",
                     "area": area(src) if project else "ndk",
                     "ranges": [], "flags": flags})

    # Text ranges. The linker places every object's .text.startup (static constructors) first, then every object's
    # .text, each in link order; so an object can have two ranges. A run of one object's mapping symbols, in
    # address order, is one range, ending where the next object's starts.
    text = [l for l in run("readelf", "-S", "-W", args.binary).splitlines() if " .text " in l][0].split()
    i = text.index(".text")
    text_end = int(text[i + 2], 16) + int(text[i + 4], 16)
    marks = sorted((a, order) for order, (_, maps) in enumerate(objs) for a in maps)
    runs = []
    for a, order in marks:
        if not runs or runs[-1][1] != order:
            runs.append([a, order])
    for (start, order), nxt in zip(runs, runs[1:] + [[text_end, None]]):
        rows[order]["ranges"].append((start, nxt[0]))

    # Link order. The symbol table lists objects with static constructors first, so it isn't the link order; the
    # addresses are. Main .text starts with crtbegin_so's code (its first range is in the .text.startup region).
    main_start = rows[0]["ranges"][-1][0] if rows[0]["object"] == "crtbegin_so.c" else text_start(secs)
    data_secs = [n for n in (".data", ".bss", ".rodata", ".data.rel.ro") if n in secs]

    def first_in(r, sec):
        lo, size = secs[sec]
        a = [x for x in r["vars"] if lo <= x < lo + size]
        return min(a) if a else None

    for r in rows:
        main = [a for a, _ in r["ranges"] if a >= main_start]
        r["key"] = min(main) if main else None
    placed = sorted((r for r in rows if r["key"] is not None), key=lambda r: r["key"])
    # Objects without code: .dynstr has each name where the linker first met it, reading objects in link order, so
    # an object's place is where its own names are (the last of them: an earlier object may already have used
    # some). Code objects give the scale, and their positions must increase in link order.
    syms = dynamic_symbols(args.binary)
    ranges_of = [(a, b, id(r)) for r in placed for a, b in r["ranges"]]
    ranges_of.sort()
    starts = [a for a, _, _ in ranges_of]
    pos = {}
    for name, value, _ in syms:
        i = bisect.bisect_right(starts, value & ~1) - 1
        if i >= 0 and ranges_of[i][0] <= value & ~1 < ranges_of[i][1]:
            k = ranges_of[i][2]
            pos[k] = max(pos.get(k, -1), name)
    by_addr = collections.defaultdict(list)
    for name, value, _ in syms:
        by_addr[value].append(name)
    for r in rows:
        if r["key"] is None and r["vars"]:
            names = [n for a in r["vars"] for n in by_addr.get(a, ())]
            if names:
                pos[id(r)] = max(names)
    # (code objects' positions aren't strictly increasing: an object whose names others used first sits earlier)
    index = {id(p): i for i, p in enumerate(placed)}
    # objects without code go after the object whose data precedes theirs (in the first data section they use),
    # and before the one whose data follows; within that, where .dynstr says
    unplaced = []
    anchored = collections.defaultdict(list)
    for r in rows:
        if r["key"] is not None:
            continue
        for sec in data_secs:
            a = first_in(r, sec)
            if a is None:
                continue
            before = [p for p in placed if first_in(p, sec) is not None and first_in(p, sec) < a]
            after = [p for p in placed if first_in(p, sec) is not None and first_in(p, sec) > a]
            anchor = max(before, key=lambda p: first_in(p, sec)) if before else None
            limit = min(after, key=lambda p: first_in(p, sec)) if after else None
            lo = index[id(anchor)] if anchor is not None else -1
            hi = index[id(limit)] if limit is not None else len(placed)
            if id(r) in pos:
                # before the first object in the window whose names come after this one's (an object whose names
                # all appeared earlier, because others used them, doesn't count against it)
                later = [i for i in range(lo + 1, hi) if id(placed[i]) in pos and pos[id(placed[i])] > pos[id(r)]]
                if later:
                    anchor = placed[min(later) - 1]
                elif hi > 0:
                    anchor = placed[hi - 1]
            anchored[id(anchor)].append((a, r))
            break
        else:
            r["flags"].append("unplaced")  # no code and no variables: contributes nothing, position unknown
            unplaced.append(r)
    linked = []
    for i, p in enumerate(placed):
        linked.append(p)
        if i == 0:  # crtbegin_so is always first on the link line; data before anyone else's goes after it
            linked += [r for _, r in sorted(anchored.get(id(None), []), key=lambda x: x[0])]
        linked += [r for _, r in sorted(anchored.get(id(p), []), key=lambda x: x[0])]
    linked += unplaced
    # cross-check: in each data section, the objects' data should follow the same order
    for sec in data_secs:
        firsts = [first_in(r, sec) for r in linked]
        seq = [a for a in firsts if a is not None]
        bad = sum(1 for x, y in zip(seq, seq[1:]) if y < x)
        if bad:
            problems.append(f"{sec}: {bad} objects' variables out of link order")
    # The link order itself: ld concatenates .debug_info in link order, so the compile units' order is it, for every
    # game object (all 715 have one). The placement above (code, data, .dynstr) must agree, and does for every
    # object it can place; the 59 without code or variables can only be placed this way.
    by_cu = sorted((r for r in rows if r["cu_index"] is not None), key=lambda r: r["cu_index"])
    ndk = [r for r in linked if r["cu_index"] is None]
    head = [r for r in ndk if r["object"] == "crtbegin_so.c"]
    tail = [r for r in ndk if r["object"] != "crtbegin_so.c"]
    placed_order = [r for r in linked if r["cu_index"] is not None and "unplaced" not in r["flags"]]
    cu_rank = {id(r): i for i, r in enumerate(by_cu)}
    seq = [cu_rank[id(r)] for r in placed_order]
    bad = sum(1 for x, y in zip(seq, seq[1:]) if y < x)
    if bad:
        problems.append(f"{bad} objects placed by code/data/.dynstr disagree with .debug_info's order")
    for r in by_cu:
        if "unplaced" in r["flags"]:
            r["flags"].remove("unplaced")
    linked = head + by_cu + tail
    for i, r in enumerate(linked):
        r["order"] = i
    rows = linked

    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    with open(args.out, "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["order", "object", "source", "language", "area", "text_ranges", "text_bytes", "flags"])
        for r in rows:
            w.writerow([r["order"], r["object"], r["source"], r["language"], r["area"],
                        " ".join(f"{a:#x}-{b:#x}" for a, b in r["ranges"]),
                        sum(b - a for a, b in r["ranges"]), " ".join(r["flags"])])
    counts = collections.Counter(r["area"] for r in rows)
    print(f"{len(rows)} objects ({', '.join(f'{n} {a}' for a, n in counts.most_common())}) -> {args.out}")
    for p in problems:
        print("  " + p)


if __name__ == "__main__":
    main()
