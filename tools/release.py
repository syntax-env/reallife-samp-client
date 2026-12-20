#!/usr/bin/env python3
"""Release (park) a chunk claim, telling the next person where each of its units stands.

    python tools/release.py N [--note "why it's parked"] [--post]

Run it whenever you stop working on chunk issue N with work left: out of turns, a snag, the end of a session
(docs/workflow.md#claims). It reads the issue's unit table and, for each unit, says whether it builds from `src/`
(with its `config/nonmatching.csv` functions), waits in `wip/` (with the first comment of the draft, which says
what's left, and its matching function count from `build/wip-matching.csv` if `make report` has run) or isn't
started. For a nonmatching issue (`Nonmatching: <source>`, tools/nonmatching.py) it lists the object's rows left in
`config/nonmatching.csv` with their notes instead. Without --post it prints the comment; with --post it posts it on the issue, which ends the claim: anyone
may claim the chunk right away. Run it from an up-to-date checkout of main, after the last pull request merged.
"""
import argparse
import csv
import json
import os
import re
import subprocess
import sys

REPO = "Almamu/gtasa-android-matching"
UNIT = re.compile(r"^\|[^|]*\|\s*`([^`]+)`\s*\|")
ARM64_UNIT = re.compile(r"^\|\s*`([^`]+)`\s*\|")  # the arm64 issues' table has the source first
OBJECT = re.compile(r"^Object: `([^`]+)`", re.M)
MAX_COMMENT_LINES = 12


def gh(*args, json_out=True):
    r = subprocess.run(["gh", *args, "-R", REPO], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"gh {' '.join(args)}: {r.stderr.strip()}")
    return json.loads(r.stdout) if json_out else r.stdout


def first_comment(path):
    """The leading // comment of a wip/ draft, which says what's left."""
    lines = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if not line.startswith("//"):
                break
            lines.append(line[2:].rstrip())
    if len(lines) > MAX_COMMENT_LINES:
        lines = lines[:MAX_COMMENT_LINES] + [f" ... ({len(lines) - MAX_COMMENT_LINES} more lines in the file)"]
    return lines


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("issue", type=int)
    ap.add_argument("--note", default="", help="why it's parked: the snag, or what you'd try next")
    ap.add_argument("--post", action="store_true", help="post the comment (otherwise only print it)")
    args = ap.parse_args()

    issue = gh("issue", "view", str(args.issue), "--json", "title,body,state")
    if issue["title"].startswith("Nonmatching: "):
        return release_nonmatching(args, issue)
    if issue["title"].startswith("Match on arm64: "):
        return release_arm64(args, issue)
    if not issue["title"].startswith("Decompile"):
        sys.exit(f"#{args.issue} isn't a chunk issue: {issue['title']}")
    units = [m.group(1) for line in issue["body"].splitlines() if (m := UNIT.match(line))]
    if not units:
        sys.exit(f"#{args.issue}: no unit table in the issue body")

    with open("config/units.csv") as f:
        objects = {u["source"]: u["object"] for u in csv.DictReader(f) if u["source"]}
    with open("config/nonmatching.csv") as f:
        taken = {}
        for r in csv.DictReader(f):
            taken.setdefault(r["object"], []).append(r["function"])
    matching = {}
    if os.path.isfile("build/wip-matching.csv"):
        with open("build/wip-matching.csv") as f:
            for r in csv.DictReader(f):
                matching[r["object"]] = matching.get(r["object"], 0) + 1

    out = ["Released.", ""]
    if args.note:
        out += [args.note.strip(), ""]
    out.append("Where each unit stands (anyone may claim this chunk now):")
    out.append("")
    left = 0
    for src in units:
        obj = objects.get(src, "")
        if os.path.isfile(os.path.join("src", src)):
            nm = taken.get(obj, [])
            out.append(f"- `{src}`: builds from `src/`"
                       + (f", {len(nm)} function(s) from the original (`config/nonmatching.csv`)" if nm else ""))
        elif os.path.isfile(os.path.join("wip", src)):
            left += 1
            count = f", {matching[obj]} matching function(s)" if obj in matching else ""
            out.append(f"- `{src}`: draft in `wip/`{count}. Its first comment:")
            out.append("  ```")
            out += [f"  {line}" for line in first_comment(os.path.join("wip", src))]
            out.append("  ```")
        else:
            left += 1
            out.append(f"- `{src}`: not started")
    out += ["", "To continue: claim the issue, start from each `wip/` file's first comment, and say `Part of #"
            f"{args.issue}` in the pull request (docs/workflow.md#claims)."]
    body = "\n".join(out) + "\n"
    if not left:
        print(f"#{args.issue}: every unit builds from src/; close the issue instead of releasing it", file=sys.stderr)
    if args.post:
        print(gh("issue", "comment", str(args.issue), "--body", body, json_out=False).strip())
    else:
        sys.stdout.write(body)


def release_nonmatching(args, issue):
    m = OBJECT.search(issue["body"] or "")
    if not m:
        sys.exit(f"#{args.issue}: no Object line in the issue body")
    with open("config/nonmatching.csv") as f:
        rows = [r for r in csv.DictReader(f) if r["object"] == m.group(1)]
    if not rows:
        sys.exit(f"#{args.issue}: no rows left in config/nonmatching.csv; close the issue instead of releasing it")
    out = ["Released.", ""]
    if args.note:
        out += [args.note.strip(), ""]
    out.append(f"Functions still in `config/nonmatching.csv` for `{m.group(1)}` (anyone may claim this issue now):")
    out.append("")
    out += [f"- `{r['function']}`: {r['note'].strip()}" for r in rows]
    out += ["", f"To continue: claim the issue and say `Part of #{args.issue}` in the pull request "
            "(docs/workflow.md#claims)."]
    body = "\n".join(out) + "\n"
    if args.post:
        print(gh("issue", "comment", str(args.issue), "--body", body, json_out=False).strip())
    else:
        sys.stdout.write(body)


def release_arm64(args, issue):
    units = [m.group(1) for line in issue["body"].splitlines() if (m := ARM64_UNIT.match(line))]
    if not units:
        sys.exit(f"#{args.issue}: no unit table in the issue body")
    with open("config/units-arm64.csv") as f:
        objects = {r["source"]: r["object"] for r in csv.DictReader(f)}
    with open("config/nonmatching-arm64.csv") as f:
        listed = {r["object"] for r in csv.DictReader(f)}
    left = [u for u in units if objects.get(u) in listed]
    if not left:
        sys.exit(f"#{args.issue}: no units left in config/nonmatching-arm64.csv; close the issue instead of releasing "
                 "it")
    out = ["Released.", ""]
    if args.note:
        out += [args.note.strip(), ""]
    out.append("Units still in `config/nonmatching-arm64.csv` (anyone may claim this issue now):")
    out.append("")
    out += [f"- `{u}`" for u in left]
    out += ["", f"To continue: claim the issue and say `Part of #{args.issue}` in the pull request "
            "(docs/workflow.md#claims)."]
    body = "\n".join(out) + "\n"
    if args.post:
        print(gh("issue", "comment", str(args.issue), "--body", body, json_out=False).strip())
    else:
        sys.stdout.write(body)


if __name__ == "__main__":
    main()
