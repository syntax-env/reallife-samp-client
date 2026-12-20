#!/usr/bin/env python3
"""Writes the CMake list of GTA:SA sources for the native iOS (arm64) build."""
import csv
import os
import sys

root = sys.argv[1]
SKIP = {
    "Code/Android/OSWrapperInt.cpp",
    "Code/Android/OpenALSoftInt.c",
}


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


with open(os.path.join(root, "config", "thirdparty.csv")) as f:
    thirdparty = list(csv.DictReader(f))
with open(os.path.join(root, "config", "units.csv")) as f:
    units = [row for row in csv.DictReader(f) if row["source"] and row["source"] not in SKIP]

sources, cxx = [], []
for unit in units:
    path = locate(unit["source"], thirdparty)
    if path is None:
        if int(unit["text_bytes"] or 0):
            sys.exit(f"units.py: no source for {unit['source']}")
        continue
    path = path.replace("\\", "/")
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
