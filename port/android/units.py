#!/usr/bin/env python3
"""Generate CMake source lists and per-file flags for the modern Android NDK build of libGTASA.so."""
import csv
import os
import sys

root = os.path.abspath(sys.argv[1])
arch = sys.argv[2]  # "arm64" or "armv7"

units_csv = os.path.join(root, "config", "units-arm64.csv" if arch == "arm64" else "units.csv")
thirdparty_csv = os.path.join(root, "config", "thirdparty.csv")


def cmake_path(p):
    return p.replace("\\", "/")


def resolve(path):
    if os.path.isfile(path):
        return path
    folder, name = os.path.split(path)
    if os.path.isdir(folder):
        for entry in os.listdir(folder):
            if entry.lower() == name.lower():
                return os.path.join(folder, entry)
    return None


def load_thirdparty(path):
    rows = []
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            flags = []
            for tok in r["flags"].split():
                if tok.startswith("-I"):
                    inc = tok[2:]
                    if not os.path.isabs(inc):
                        inc = cmake_path(os.path.join(root, inc))
                    flags.append(f"-I{inc}")
                else:
                    flags.append(tok)
            rows.append((r["source"], os.path.join(root, "thirdparty", r["path"]), flags))
    return rows


def locate_thirdparty(rows, source):
    for prefix, base, flags in rows:
        if prefix.endswith("/"):
            if not source.startswith(prefix):
                continue
            want = os.path.join(base, source[len(prefix):])
        elif source == prefix:
            want = base
        else:
            continue
        found = resolve(want)
        if found:
            return found, flags
        return None
    return None


thirdparty = load_thirdparty(thirdparty_csv)
with open(units_csv, newline="") as f:
    units = [u for u in csv.DictReader(f) if u["area"] != "ndk" and u["source"]]

sources = []
cxx_c_files = []
per_file_flags = []

EXTRA_FLAGS = {
    "Code/jpeg/": [f"-I{cmake_path(os.path.join(root, 'thirdparty', 'jpeg-6b'))}"],
    "Code/Android/OSWrapperInt.cpp": [
        f"-I{cmake_path(os.path.join(root, 'src', 'OSWrapper', 'OS_AND', 'BUILD', 'jnilibs'))}",
        f"-I{cmake_path(os.path.join(root, 'thirdparty', 'nvidia-tegra'))}",
        f"-I{cmake_path(os.path.join(root, 'thirdparty'))}",
        "-DNDEBUG",
    ],
}

for u in units:
    source = u["source"]
    lib = locate_thirdparty(thirdparty, source) if u["area"] == "thirdparty" else None
    if lib:
        path, flags = lib
        cpath = cmake_path(path)
        sources.append(cpath)
        if u["language"] == "c++" and path.endswith((".c", ".C")):
            cxx_c_files.append(cpath)
        if flags:
            per_file_flags.append((cpath, flags))
    else:
        direct = os.path.join(root, "src", source)
        if not os.path.isfile(direct):
            if int(u["text_bytes"] or 0):
                sys.exit(f"units.py: missing source for {source}")
            continue
        cpath = cmake_path(direct)
        sources.append(cpath)
        if u["language"] == "c++" and direct.endswith((".c", ".C")):
            cxx_c_files.append(cpath)
        flags = ["-ffinite-math-only"]
        for prefix, extra in EXTRA_FLAGS.items():
            if source.startswith(prefix):
                flags.extend(extra)
        per_file_flags.append((cpath, flags))

print("set(GAME_SOURCES")
for p in sources:
    print(f'  "{p}"')
print(")")

if cxx_c_files:
    print("set_source_files_properties(")
    for p in cxx_c_files:
        print(f'  "{p}"')
    print("  PROPERTIES LANGUAGE CXX)")

for p, flags in per_file_flags:
    quoted = " ".join(f'"{fl}"' for fl in flags)
    print(f'set_property(SOURCE "{p}" APPEND PROPERTY COMPILE_OPTIONS {quoted})')
