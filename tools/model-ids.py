#!/usr/bin/env python3
"""Writes src/Code/Core/ModelIds.h, a #define for every model's ID, from the game's data files.

usage: model-ids.py [--obb PATH] [--patch PATH] [--game DIR] [--check]

Reads the game's data from its two OBBs, data/oob/com.rockstargames.gtasa/main.8.com.rockstargames.gtasa.obb and
patch.8.com.rockstargames.gtasa.obb (or --obb and --patch), as zip files, extracting nothing; or from DIR, a folder
holding the OBBs' trees extracted on top of each other (--game). A file is looked for as the game looks for it
(CFileMgr::Initialise adds the main OBB to the zip storage before the patch, and ZIPFile::FindFromStorage takes the
first archive that has the file): in the main OBB, then in the patch, with \\ made / and without case
(ZIPFile::Find's strcasecmp). OS_FileOpen tries the APK's assets before the zips, but the APK has none of these files.
The two OBBs share no file today: default.dat, gta.dat, default.ide, vehicles.ide, peds.ide and txdcut.ide are only
in the patch, the map IDEs only in the main OBB.

The level files are data/default.dat and then data/gta.dat, in the order the game loads them (CGame::Initialise loads
DATA\\DEFAULT.DAT's level before DATA\\GTA.DAT's), and every IDE file their IDE lines name, in their order. Their lines
are read as CFileLoader::LoadLevel reads them: a line starting with # is skipped, one starting with EXIT ends the
file, and one starting with IDE names an IDE file, from its fifth character on.

Each IDE section that gives a model an ID is read: objs, tobj, anim, weap, hier, cars and peds. The lines are read as
CFileLoader::LoadLine and LoadObjectTypes read them: control characters and commas are spaces, leading blanks are
dropped, a blank line or one starting with # is skipped; outside a section, a line whose first four characters name
one starts it (case and all, whatever follows); inside one, a line starting with end ends it. The first two fields
of a model line are its ID and name. Where the section's loader drops a line it can't scan (objs and tobj need four
fields, hier three, anim six), it's dropped here too. The other sections (path, 2dfx, txdp) give no IDs and are
skipped.

The header is committed, so building never needs the game's files or this tool: run it again only if what it writes
should change, and --check (which writes nothing, and fails if the committed header isn't what it would write) to see
that it's up to date.

Names: MODEL_ and the model's name in capitals, with anything but a letter, a digit or _ made a _. Model names are
compared without case, as CModelInfo::GetModelInfo does. Where two IDs give the same name, the lowest ID keeps it, and
the others get their ID after it (MODEL_NAME_1234), so the names don't depend on the order the files are read in. Where an
ID is defined twice, the last definition is the one kept, as the game's last AddXxxModel call for it replaces the
earlier one; the header says which earlier ones there were.

#defines, not an enum: a macro leaves nothing in a unit's DWARF, where an enum used in an expression would add a type
the original's compile unit doesn't have (CLAUDE.md's gotcha on enums, docs/workflow.md#naming).

The PC repository (gtasa-pc-matching) has the same tool for the PC 1.0 data, writing src/Game/Core/ModelIds.h as an
enum. When this was written (2026-11-30), both gave the same 14832 models, IDs, names and notes: Android's data adds,
drops and renumbers none.
"""
import argparse
import collections
import difflib
import os
import re
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_OBBS = os.path.join(ROOT, "data", "oob", "com.rockstargames.gtasa")
DEFAULT_MAIN = os.path.join(DEFAULT_OBBS, "main.8.com.rockstargames.gtasa.obb")
DEFAULT_PATCH = os.path.join(DEFAULT_OBBS, "patch.8.com.rockstargames.gtasa.obb")
HEADER = os.path.join(ROOT, "src", "Code", "Core", "ModelIds.h")
# the level files the game loads, in its order (CGame::Initialise)
LEVELS = ["DATA\\DEFAULT.DAT", "DATA\\GTA.DAT"]
# the IDE sections whose lines start with a model's ID and name
MODEL_SECTIONS = {"objs", "tobj", "anim", "weap", "hier", "cars", "peds"}
# the fields a section's loader needs before it adds the model (LoadObject, LoadTimeObject, LoadClumpObject and
# LoadAnimatedClumpObject return -1 on a shorter line; the others add it whatever they scanned)
MIN_FIELDS = {"objs": 4, "tobj": 4, "hier": 3, "anim": 6}
IDENTIFIER = re.compile(r"[^A-Za-z0-9_]")
INTEGER = re.compile(r"[-+]?[0-9]+")

Model = collections.namedtuple("Model", "id name ide section")


def normalise(path):
    """ZIPFile::Find's form of a path: / for \\, no ./ in front, no trailing spaces, compared without case"""
    path = path.replace("\\", "/").rstrip(" ")
    if path.startswith("./"):
        path = path[2:]
    return path.lower()


class Archives:
    """The OBBs as the game's zip storage: the main one first, then the patch"""

    def __init__(self, paths):
        self.archives = []
        for path in paths:
            archive = zipfile.ZipFile(path)
            names = {}
            for name in archive.namelist():
                names.setdefault(name.lower(), name)
            self.archives.append((archive, names))

    def read(self, path):
        for archive, names in self.archives:
            name = names.get(normalise(path))
            if name is not None:
                return archive.read(name)
        sys.exit(f"{path}: in none of the OBBs")


class Folder:
    """An extracted tree, whatever its files' case"""

    def __init__(self, path):
        self.path = path

    def read(self, path):
        current = self.path
        for part in normalise(path).split("/"):
            if not part:
                continue
            try:
                entries = os.listdir(current)
            except OSError:
                entries = []
            matches = sorted(entry for entry in entries if entry.lower() == part)
            if not matches:
                sys.exit(f"{path}: not found in {self.path}")
            current = os.path.join(current, matches[0])
        with open(current, "rb") as f:
            return f.read()


def lines(data):
    """CFileLoader::LoadLine's lines: control characters and commas made spaces, leading blanks dropped"""
    text = data.decode("latin-1")
    for line in text.split("\n"):
        line = "".join(" " if c < " " or c == "," else c for c in line)
        yield line.lstrip(" ")


def ide_files(source):
    for level in LEVELS:
        data = source.read(level)
        for line in lines(data):
            if line.startswith("#"):
                continue
            if line.startswith("EXIT"):
                break
            if line.startswith("IDE"):
                yield line[4:].rstrip(" ")


def models(source):
    for ide in ide_files(source):
        data = source.read(ide)
        section = None
        for line in lines(data):
            if not line or line.startswith("#"):
                continue
            if section is None:
                section = line[:4] if line[:4] in MODEL_SECTIONS | {"path", "2dfx", "txdp"} else None
                continue
            if line.startswith("end"):
                section = None
                continue
            if section not in MODEL_SECTIONS:
                continue
            fields = line.split()
            if len(fields) < MIN_FIELDS.get(section, 2):
                continue
            if len(fields) < 2 or not INTEGER.fullmatch(fields[0]):
                sys.exit(f"{ide}: a {section} line without an ID and a name: {line}")
            yield Model(int(fields[0]), fields[1], ide, section)


def source_name(ide):
    return ide.replace("\\", "/")


def generate(source):
    defined = {}
    replaced = collections.defaultdict(list)
    sources = []
    for model in models(source):
        if model.ide not in sources:
            sources.append(model.ide)
        if model.id in defined:
            replaced[model.id].append(defined[model.id])
        defined[model.id] = model
    ordered = [defined[key] for key in sorted(defined)]

    names = {}
    taken = set()
    for model in ordered:
        name = "MODEL_" + IDENTIFIER.sub("_", model.name).upper()
        if name in taken:
            name = f"{name}_{model.id}"
        if name in taken:
            sys.exit(f"{model.ide}: {name} for {model.id} is taken twice")
        taken.add(name)
        names[model.id] = name

    out = [
        "// Generated by tools/model-ids.py from the game's data files: don't edit, run the tool again instead.",
        "// Sources: data/default.dat, data/gta.dat and the IDE files they name, from the OBBs:",
    ]
    for ide in sources:
        out.append(f"//   {source_name(ide)}")
    out += [
        "//",
        "// Every model's ID, by the name its IDE gives it: MODEL_ and the name in capitals, anything but a letter, a",
        "// digit or _ made a _. A name two IDs share is the lowest's, and the others have their ID after it. An ID",
        "// defined twice is the last definition's, as the game keeps that one.",
        "// Only #defines, so including it adds no symbols and no DWARF; include it only where it's used.",
        "#pragma once",
    ]
    block = None
    for model in ordered:
        if (model.ide, model.section) != block:
            out.append("")
            block = (model.ide, model.section)
            out.append(f"// {source_name(model.ide)} ({model.section})")
        line = f"#define {names[model.id]} {model.id}"
        notes = []
        if model.name.upper() != names[model.id][len("MODEL_") :]:
            notes.append(model.name)
        for earlier in replaced.get(model.id, []):
            notes.append(f"replaces {earlier.name} of {source_name(earlier.ide)}")
        if notes:
            line += "  // " + "; ".join(notes)
        out.append(line)
    out.append("")
    return "\n".join(out), ordered


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--obb", default=DEFAULT_MAIN, help="the main OBB (data/oob/com.rockstargames.gtasa/main.8...)")
    parser.add_argument("--patch", default=DEFAULT_PATCH, help="the patch OBB (data/oob/com.rockstargames.gtasa/patch.8...)")
    parser.add_argument("--game", help="an extracted tree to read instead of the OBBs")
    parser.add_argument("--check", action="store_true", help="compare with the committed header and write nothing")
    args = parser.parse_args()
    if args.game:
        if not os.path.isdir(args.game):
            sys.exit(f"{args.game}: the game's data has to be there")
        source = Folder(args.game)
    else:
        for path in (args.obb, args.patch):
            if not os.path.isfile(path):
                sys.exit(f"{path}: the game's OBB has to be there")
        source = Archives([args.obb, args.patch])
    text, ordered = generate(source)
    count = f"{len(ordered)} models, IDs {ordered[0].id} to {ordered[-1].id}"
    relative = os.path.relpath(HEADER, ROOT)
    if args.check:
        try:
            with open(HEADER, "r", encoding="ascii", newline="") as f:
                committed = f.read()
        except OSError:
            committed = ""
        if committed != text:
            diff = difflib.unified_diff(committed.splitlines(), text.splitlines(), relative, "generated", lineterm="")
            for number, line in enumerate(diff):
                if number == 40:
                    print("...")
                    break
                print(line)
            sys.exit(f"{relative} isn't what model-ids.py writes: run it again")
        print(f"{relative}: up to date, {count}")
        return
    with open(HEADER, "w", encoding="ascii", newline="") as f:
        f.write(text)
    print(f"{relative}: {count}")


if __name__ == "__main__":
    main()
