#!/usr/bin/env python3
"""Writes the CMake list of the game's sources from config/units.csv and config/thirdparty.csv.

Units with neither code nor a source file are skipped; thirdparty.csv's mappings are followed, and case is resolved
because units.csv has the original's Windows spellings. patches/<source>.patch is applied to a copy of a unit in the
build directory: the few changes that can't live in platform/ stay out of src/, whose line tables the matching build
compares, and a patch that stops applying fails the configure rather than going stale.
"""
import csv
import os
import shutil
import subprocess
import sys

root, build = sys.argv[1:3]
here = os.path.dirname(os.path.abspath(__file__))
# replaced by platform/OSWrapperLinux.cpp, and by the system's OpenAL
SKIP = {"Code/Android/OSWrapperInt.cpp", "Code/Android/OpenALSoftInt.c"}


def resolve(path):
    if os.path.exists(path):
        return path
    folder, name = os.path.split(path)
    if os.path.isdir(folder):
        for entry in os.listdir(folder):
            if entry.lower() == name.lower():
                return os.path.join(folder, entry)
    return None


def locate(source, thirdparty):
    direct = os.path.join(root, "src", source)
    if os.path.exists(direct):
        return direct
    for row in thirdparty:
        mapped = row["source"]
        if source == mapped:
            return resolve(os.path.join(root, "thirdparty", row["path"]))
        if mapped.endswith("/") and source.startswith(mapped):
            return resolve(os.path.join(root, "thirdparty", row["path"], source[len(mapped):]))
    return None


with open(os.path.join(root, "config/thirdparty.csv")) as f:
    thirdparty = list(csv.DictReader(f))
with open(os.path.join(root, "config/units.csv")) as f:
    units = [row for row in csv.DictReader(f) if row["source"] and row["source"] not in SKIP]


def apply_patch(source, path):
    """The patched copy's path; its includes still resolve from the original's folder (-iquote, printed below)."""
    patch = os.path.join(here, "patches", source + ".patch")
    if not os.path.exists(patch):
        return path, None
    copy = os.path.join(build, "patched", source)
    os.makedirs(os.path.dirname(copy), exist_ok=True)
    shutil.copyfile(path, copy)
    if subprocess.run(["patch", "-s", "-p1", copy, patch]).returncode:
        sys.exit(f"units.py: {patch} doesn't apply")
    return copy, os.path.dirname(path)


sources, cxx, patched = [], [], []
for unit in units:
    path = locate(unit["source"], thirdparty)
    if path is None:
        if int(unit["text_bytes"] or 0):
            sys.exit(f"units.py: no source for {unit['source']}")
        continue
    path, folder = apply_patch(unit["source"], path)
    if folder:
        patched.append((path, folder))
    sources.append(path)
    if unit["language"] == "c++" and path.endswith((".c", ".C")):
        cxx.append(path)

print("set(GAME_SOURCES")
for path in sources:
    print(f'  "{path}"')
print(")")
if cxx:
    print("set_source_files_properties(")
    for path in cxx:
        print(f'  "{path}"')
    print("  PROPERTIES LANGUAGE CXX)")
for path, folder in patched:
    print(f'set_property(SOURCE "{path}" APPEND PROPERTY COMPILE_OPTIONS -iquote "{folder}")')
