#!/usr/bin/env python3
"""Where each function was defined: inline in a header (and at which line) or in a source file.

    python tools/defsites.py lib/armeabi-v7a/libGTASA.so Code/Maths/ [--all]

The DWARF declares a class's member functions inside the class; a definition is a separate DW_TAG_subprogram that
points at its declaration (DW_AT_specification) and carries the definition's own file and line. A function
defined in a header was inline there; one defined in a .cpp wasn't. Free functions carry their definition's file
and line directly. Prints, per file matching the filter, its definitions in line order:

    Code/Maths/Vector.h:45  inline  _ZNK7CVector9MagnitudeEv  (12 units)

"inline" means the definition is in a header (or marked DW_AT_inline), "out-of-line" a source file. --all also lists
declarations matching the filter that no unit defines. Cached in build/.cache.
"""
import argparse
import collections
import os
import pickle
import re
import subprocess
import sys

DIE = re.compile(r"^(0x[0-9a-f]+):\s+(DW_TAG_\w+)")
ATTR = re.compile(r"^\s+(DW_AT_\w+)\s+\((.*)\)\s*$")
PREFIX = re.compile(r"^.*?GTASANew/")
IN_CLASS = "<in class>"


def norm(path):
    """The path relative to the game's tree (Code/Maths/Vector.h), with the AndNSight/.. detour and backslashes
    removed."""
    path = path.replace("\\", "/")
    path = PREFIX.sub("", path)
    parts = []
    for p in path.split("/"):
        if p == "..":
            if parts:
                parts.pop()
        elif p and p != ".":
            parts.append(p)
    return "/".join(parts)


def scan(binary):
    st = os.stat(binary)
    cache = os.path.join("build", ".cache", f"defsites2-{os.path.basename(binary)}-{st.st_size}-{int(st.st_mtime)}.pickle")
    try:
        with open(cache, "rb") as f:
            return pickle.load(f)
    except (OSError, pickle.PickleError, EOFError):
        pass
    decls = {}  # linkage name -> (file, line) of its declaration
    defs = collections.defaultdict(lambda: collections.Counter())  # linkage -> Counter((file, line, inline))
    proc = subprocess.Popen(["llvm-dwarfdump", "--debug-info", binary], stdout=subprocess.PIPE, text=True,
                            errors="replace", bufsize=1 << 20)
    cur = None

    def flush(d):
        if not d or d["tag"] != "DW_TAG_subprogram":
            return
        a = d["attrs"]
        if "DW_AT_specification" in a:
            m = re.search(r'"([^"]+)"', a["DW_AT_specification"])
            if m:
                inline = "DW_AT_inline" in a
                if "DW_AT_decl_file" in a:
                    where = (norm(a["DW_AT_decl_file"].strip('"')), int(a.get("DW_AT_decl_line", "0")))
                else:  # defined where it's declared: in the class body
                    where = (IN_CLASS, 0)
                defs[m.group(1)][where + (inline,)] += 1
        elif "DW_AT_linkage_name" in a and "DW_AT_decl_file" in a:
            name = a["DW_AT_linkage_name"].strip('"')
            where = (norm(a["DW_AT_decl_file"].strip('"')), int(a.get("DW_AT_decl_line", "0")))
            if "DW_AT_declaration" in a:
                decls.setdefault(name, where)
            else:  # a free function's definition
                defs[name][where + ("DW_AT_inline" in a,)] += 1
    for line in proc.stdout:
        m = DIE.match(line)
        if m:
            flush(cur)
            cur = {"tag": m.group(2), "attrs": {}}
            continue
        if cur is not None:
            m = ATTR.match(line)
            if m:
                cur["attrs"][m.group(1)] = m.group(2)
    flush(cur)
    proc.wait()
    for name, sites in defs.items():  # in-class definitions take their declaration's place
        for (f, line, inline), n in list(sites.items()):
            if f == IN_CLASS and name in decls:
                del sites[(f, line, inline)]
                sites[decls[name] + (True,)] += n
    out = (decls, {k: dict(v) for k, v in defs.items()})
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    with open(cache, "wb") as f:
        pickle.dump(out, f, protocol=pickle.HIGHEST_PROTOCOL)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("filter", help="path prefix or substring of the files to list (Code/Maths/)")
    ap.add_argument("--all", action="store_true", help="also list declarations nothing defines")
    args = ap.parse_args()
    decls, defs = scan(args.binary)
    rows = []
    for name, sites in defs.items():
        (f, line, inline), n = max(sites.items(), key=lambda kv: kv[1])
        decl = decls.get(name)
        if args.filter in f or (decl and args.filter in decl[0]):
            kind = "inline" if inline or not f.endswith((".cpp", ".c", ".C")) else "out-of-line"
            rows.append((f, line, kind, name, sum(sites.values())))
    if args.all:
        defined = set(defs)
        for name, (f, line) in decls.items():
            if args.filter in f and name not in defined:
                rows.append((f, line, "undefined", name, 0))
    for f, line, kind, name, n in sorted(rows):
        print(f"{f}:{line}\t{kind}\t{name}\t({n} units)")


if __name__ == "__main__":
    sys.exit(main())
