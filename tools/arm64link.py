#!/usr/bin/env python3
"""Which units the arm64 build can link from source: each one alone, grafted onto its piece and linked with every
other unit's piece, must give the original byte for byte.

    python tools/arm64link.py [OBJECT...] [-j N] [--write]

Needs the arm64 pieces split from the original, with their code (`make orig-data ARCH=arm64`, with lib/, writes
them into build/orig-split/arm64; the ones `make split ARCH=arm64` unpacks from orig/ have none) and the compiled units (`make compile ARCH=arm64`). Each unit with
an arm64 object is grafted (tools/graft.py) into build/arm64/check and linked with that split's link.sh in a
directory of links to the pieces; about a second per unit, N at a time (default: all cores). It prints the units
that don't link and the sections that differ. --write rewrites config/nonmatching-arm64.csv: one row per unit that
doesn't link (an empty function: the whole unit comes from its piece), keeping the notes of the rows that stay.
Then `make ARCH=arm64` links the others from source and must come out identical (units that only fail together
would show there).
"""
import argparse
import concurrent.futures
import csv
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elf64  # noqa: E402

BIN = "lib/arm64-v8a/libGTASA.so"
SPLIT = "build/orig-split/arm64"
CC = "build/arm64/cc"
CHECK = "build/arm64/check"
LIST = "config/nonmatching-arm64.csv"


def differing_sections(original, data):
    """Names of the sections whose header or bytes differ."""
    try:
        new = elf64.ElfFile("relinked", data)
    except ValueError:
        return ["(not an ELF64 file)"]
    out = []
    by_name = {s.name: s for s in new.sections}
    for s in original.sections[1:]:
        t = by_name.get(s.name)
        if t is None or (s.addr, s.size, s.offset) != (t.addr, t.size, t.offset) or \
                original.section_data(s) != new.section_data(t):
            out.append(s.name)
    return out or ["(headers)"]


def worker_dir(k, objects):
    """A directory of links to every piece, for one worker."""
    d = os.path.abspath(os.path.join(CHECK, f"w{k}"))
    shutil.rmtree(d, ignore_errors=True)
    for rel in objects + ["late_commons.o"]:
        path = os.path.join(d, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        os.symlink(os.path.abspath(os.path.join(SPLIT, "obj", rel)), path)
    return d


def check(args):
    k, obj, objects = args
    d = os.path.abspath(os.path.join(CHECK, f"w{k}"))
    if not os.path.isdir(d):
        worker_dir(k, objects)
    grafted = os.path.abspath(os.path.join(CHECK, "obj", obj))
    r = subprocess.run([sys.executable, "-B", "tools/graft.py", os.path.join(CC, obj), os.path.join(SPLIT, "obj", obj),
                        grafted], capture_output=True, text=True)
    if r.returncode:
        return obj, ["graft failed: " + r.stderr.strip().splitlines()[-1] if r.stderr.strip() else "graft failed"]
    link = os.path.join(d, obj)
    os.remove(link)
    os.symlink(grafted, link)
    out = os.path.join(CHECK, f"w{k}.so")
    try:
        r = subprocess.run([os.path.join(SPLIT, "link.sh"), d, out], capture_output=True, text=True)
        if r.returncode:
            return obj, ["link failed: " + (r.stderr.strip().splitlines() or [""])[-1]]
        with open(out, "rb") as f:
            data = f.read()
        with open(BIN, "rb") as f:
            orig = f.read()
        if data == orig:
            return obj, []
        return obj, differing_sections(elf64.ElfFile(BIN, orig), data)
    finally:
        os.remove(link)
        os.symlink(os.path.abspath(os.path.join(SPLIT, "obj", obj)), link)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("objects", nargs="*", help="units to check (their object paths; default: every compiled one)")
    ap.add_argument("-j", "--jobs", type=int, default=os.cpu_count())
    ap.add_argument("--units", default="config/units-arm64.csv")
    ap.add_argument("--write", action="store_true", help=f"rewrite {LIST} with the units that don't link")
    args = ap.parse_args()
    with open(args.units) as f:
        units = [u for u in csv.DictReader(f) if u["area"] != "ndk"]
    objects = [u["object"] for u in units]
    todo = args.objects or [o for o in objects if os.path.isfile(os.path.join(CC, o))]
    os.makedirs(CHECK, exist_ok=True)
    jobs = max(1, min(args.jobs, len(todo)))
    for k in range(jobs):
        worker_dir(k, objects)
    # in batches of one unit per worker directory (a directory holds one unit at a time)
    results = {}
    batches = [todo[i:i + jobs] for i in range(0, len(todo), jobs)]
    with concurrent.futures.ProcessPoolExecutor(jobs) as ex:
        for batch in batches:
            for obj, diff in ex.map(check, [(k, obj, objects) for k, obj in enumerate(batch)]):
                results[obj] = diff
    bad = {o: d for o, d in results.items() if d}
    for o in todo:
        if results[o]:
            print(f"{o}: {', '.join(results[o])}")
    print(f"{len(todo) - len(bad)} of {len(todo)} units link from source")
    if args.write:
        notes = {}
        if os.path.isfile(LIST):
            with open(LIST) as f:
                for r in csv.DictReader(f):
                    notes[r["object"], r["function"]] = r["note"]
        rows = [(o, "", notes.get((o, ""), "differs: " + " ".join(bad[o]))) for o in objects if o in bad]
        if args.objects:  # only the given units were checked: keep the others' rows
            rows += [(o, fn, n) for (o, fn), n in notes.items() if o not in results]
            rows.sort(key=lambda r: objects.index(r[0]) if r[0] in objects else len(objects))
        with open(LIST, "w", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(["object", "function", "note"])
            w.writerows(rows)
        print(f"wrote {LIST}: {len(rows)} rows")
    shutil.rmtree(CHECK, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
