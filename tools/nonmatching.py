#!/usr/bin/env python3
"""Keep one `nonmatching` issue per object with functions in config/nonmatching.csv.

    python tools/nonmatching.py [--create] [-n]

A function in config/nonmatching.csv is the original's size but doesn't match yet, so the build takes its bytes from
the original (docs/workflow.md). Its unit builds from `src/` and its chunk issue is usually closed, so each object
with rows gets its own issue, labelled `nonmatching` and titled `Nonmatching: <source>`, listing its functions and
their notes; it's claimed and parked like a chunk (tools/claims.py, tools/release.py) and closed when the object's
last row is gone. Without --create it lists the objects with rows and their issue, the objects with no issue yet, and
the open issues whose object has no rows left (to close). --create opens the missing issues (and the label); -n
prints what it would open. It reads with gh (-R Almamu/gtasa-android-matching); run it from a checkout of main.
"""
import argparse
import csv
import json
import re
import shutil
import subprocess
import sys

REPO = "Almamu/gtasa-android-matching"
LABEL = "nonmatching"
PREFIX = "Nonmatching: "
OBJECT = re.compile(r"^Object: `([^`]+)`", re.M)


def gh(*args, json_out=True):
    r = subprocess.run(["gh", *args, "-R", REPO], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"gh {' '.join(args)}: {r.stderr.strip()}")
    return json.loads(r.stdout) if json_out and r.stdout.strip() else r.stdout


def demangle(names):
    """Demangled names, where a demangler is on PATH (the devenv shell has llvm-cxxfilt)."""
    tool = shutil.which("llvm-cxxfilt") or shutil.which("c++filt")
    if not tool:
        return {n: n for n in names}
    r = subprocess.run([tool], input="\n".join(names), capture_output=True, text=True)
    out = r.stdout.splitlines()
    return dict(zip(names, out)) if r.returncode == 0 and len(out) == len(names) else {n: n for n in names}


def rows_by_object():
    with open("config/nonmatching.csv") as f:
        rows = {}
        for r in csv.DictReader(f):
            rows.setdefault(r["object"], []).append((r["function"], r["note"].strip()))
    return rows


def chunk_of(units):
    """{object: chunk issue number} from config/chunks.csv (units are units.csv's order numbers)."""
    order = {u["order"]: u["object"] for u in units}
    out = {}
    with open("config/chunks.csv") as f:
        for c in csv.DictReader(f):
            for o in c["units"].split():
                if c["issue"] and o in order:
                    out[order[o]] = c["issue"]
    return out


def body(obj, src, chunk, funcs, names):
    out = [f"Functions of `{src}` that are the original's size but don't match yet: the build takes their bytes from "
           "the original (`config/nonmatching.csv`). Each one's note says what differs and what was tried.", ""]
    for func, note in funcs:
        shown = names.get(func, func)
        out.append(f"- `{shown}`" + (f" (`{func}`)" if shown != func else "") + (f": {note}" if note else ""))
    out += ["", f"Object: `{obj}`" + (f" (from chunk #{chunk})" if chunk else ""), "",
            "To work on it: claim this issue with a comment, make a function match in "
            f"`src/{src}` and remove its row from `config/nonmatching.csv`. Title the pull request `#N: ...` and say "
            "`Part of #N`, or `Closes #N` when it removes the object's last row. `tools/release.py N` parks it with "
            "the rows that are left (docs/workflow.md#claims)."]
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--create", action="store_true", help="open the missing issues (and the label)")
    ap.add_argument("-n", "--dry-run", action="store_true", help="with --create: only print what it would open")
    args = ap.parse_args()

    with open("config/units.csv") as f:
        units = list(csv.DictReader(f))
    source = {u["object"]: u["source"] for u in units}
    chunks = chunk_of(units)
    rows = rows_by_object()
    issues = gh("issue", "list", "--state", "all", "--label", LABEL, "-L", "1000",
                "--json", "number,title,state,body") if LABEL in labels() else []
    by_obj = {}
    for i in issues:
        m = OBJECT.search(i["body"] or "")
        if m:
            # an open issue wins over a closed one for the same object
            if m.group(1) not in by_obj or i["state"] == "OPEN":
                by_obj[m.group(1)] = i

    missing = [o for o in rows if o not in by_obj or by_obj[o]["state"] != "OPEN"]
    done = [i for o, i in by_obj.items() if o not in rows and i["state"] == "OPEN"]
    if not args.create:
        for o in sorted(rows, key=lambda o: source.get(o, o)):
            i = by_obj.get(o)
            tag = f"#{i['number']}" if i and i["state"] == "OPEN" else "-"
            print(f"{tag:>6}  {len(rows[o])}  {source.get(o, o)}")
        for i in done:
            print(f"#{i['number']}: no rows left for its object; close it ({i['title']})")
        print(f"{len(rows)} object(s) with rows, {sum(len(v) for v in rows.values())} function(s); "
              f"{len(missing)} without an open issue (--create opens them), {len(done)} issue(s) to close")
        return 1 if missing or done else 0

    if LABEL not in labels() and not args.dry_run:
        gh("label", "create", LABEL, "--color", "C5DEF5", "--description",
           "Functions in config/nonmatching.csv: same size as the original, not matching yet", json_out=False)
    names = demangle(sorted({f for v in rows.values() for f, _ in v}))
    for o in sorted(missing, key=lambda o: source.get(o, o)):
        src = source.get(o) or o
        title = PREFIX + src
        text = body(o, src, chunks.get(o), rows[o], names)
        if args.dry_run:
            print(f"would open: {title} ({len(rows[o])} function(s))")
            continue
        url = gh("issue", "create", "--title", title, "--label", LABEL, "--body", text, json_out=False).strip()
        print(f"{url}  {title}")
    for i in done:
        print(f"#{i['number']}: no rows left for its object; close it ({i['title']})")
    return 0


def labels():
    return {l["name"] for l in gh("label", "list", "-L", "200", "--json", "name")}


if __name__ == "__main__":
    sys.exit(main())
