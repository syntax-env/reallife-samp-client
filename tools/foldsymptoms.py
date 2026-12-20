#!/usr/bin/env python3
"""Fold the symptom files staged in docs/symptoms/ into docs/decompiling.md §4's tables.

    python tools/foldsymptoms.py [--dry-run]

Each staged file (docs/symptoms/*.md but README.md) has a `Family: 4.x` line naming its section of §4, a
`**Symptom:**` paragraph and a `**Try:**` paragraph (more paragraphs may follow the Try; see docs/symptoms/README.md).
Each becomes a row (Symptom | Try, one line, `|` escaped) at the end of its family's table, is added to the README's
"Folded files" index and is deleted. A file with no Family line, an unknown family, or no Symptom/Try is refused:
the script lists them and changes nothing. `--dry-run` prints what it would do. A maintainer runs it now and then
(past ~20 staged files, say) as one pull request; reordering rows by likelihood stays a hand edit.
"""
import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOC = os.path.join(ROOT, "docs", "decompiling.md")
SYM = os.path.join(ROOT, "docs", "symptoms")
README = os.path.join(SYM, "README.md")


def slug(title):
    """GitHub's anchor for a heading."""
    return re.sub(r"[^\w\- ]", "", title.strip().lower()).replace(" ", "-")


def esc(s):
    return re.sub(r"(?<!\\)\|", r"\\|", s)


def cap(s):
    return s[0].upper() + s[1:] if s and s[0].islower() else s


def families(lines):
    """{'4.N': (title, index of the table's last row)} for §4's sections."""
    out, cur = {}, None
    in4 = False
    for i, l in enumerate(lines):
        if l.startswith("## "):
            in4 = l.startswith("## 4. ")
            cur = None
            continue
        m = re.match(r"^### (4\.\d+) (.*)$", l)
        if in4 and m:
            cur = m.group(1)
            out[cur] = [m.group(2), None]
            continue
        if cur and l.startswith("| ") and not l.startswith("| Symptom |"):
            out[cur][1] = i
    return {k: (t, last) for k, (t, last) in out.items()}


def parse(path, known):
    """(family, row) or an error string."""
    text = open(path).read()
    m = re.search(r"^Family:\s*(\S+)\s*$", text, re.M)
    if not m:
        return "no `Family: 4.x` line"
    fam = m.group(1)
    if fam not in known:
        return f"unknown family {fam} (known: {', '.join(sorted(known, key=lambda k: int(k.split('.')[1])))})"
    body = re.sub(r"^Family:.*$", "", text, flags=re.M)
    body = "\n".join(l for l in body.split("\n") if not l.startswith("# "))
    m = re.search(r"\*\*Symptom:\*\*\s*(.*?)\s*\*\*Try:\*\*\s*(.*)$", body, re.S)
    if not m:
        return "no **Symptom:** and **Try:** paragraphs"
    sym, tr = (" ".join(x.split()) for x in m.groups())
    if not sym or not tr:
        return "an empty **Symptom:** or **Try:**"
    return fam, f"| {esc(cap(sym))} | {esc(cap(tr))} |"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--dry-run", action="store_true", help="print what would be done, change nothing")
    args = ap.parse_args()

    lines = open(DOC).read().split("\n")
    fams = families(lines)
    if not fams:
        sys.exit(f"{DOC}: no `### 4.N` sections found")
    staged = sorted(f for f in os.listdir(SYM) if f.endswith(".md") and f != "README.md")
    if not staged:
        print("nothing staged in docs/symptoms/")
        return 0
    parsed, bad = [], []
    for f in staged:
        r = parse(os.path.join(SYM, f), fams)
        if isinstance(r, str):
            bad.append((f, r))
        else:
            parsed.append((f, *r))
    if bad:
        print("refusing: fix these files first (nothing was changed)", file=sys.stderr)
        for f, why in bad:
            print(f"  docs/symptoms/{f}: {why}", file=sys.stderr)
        return 1

    # rows go after each family's last row; insert from the bottom so earlier indices stay valid
    by_fam = {}
    for f, fam, row in parsed:
        by_fam.setdefault(fam, []).append((f, row))
    for fam in sorted(by_fam, key=lambda k: fams[k][1], reverse=True):
        title, last = fams[fam]
        if last is None:
            sys.exit(f"{DOC}: §{fam} has no table")
        lines[last + 1:last + 1] = [row for _, row in by_fam[fam]]
    readme = open(README).read().rstrip("\n").split("\n")
    index = [f"| `{f}` | [{fam} {fams[fam][0]}](../decompiling.md#{slug(fam + ' ' + fams[fam][0])}) |"
             for f, fam, _ in parsed]

    for f, fam, row in parsed:
        print(f"docs/symptoms/{f} -> §{fam} {fams[fam][0]}")
        if args.dry_run:
            print(f"    {row[:160]}{'...' if len(row) > 160 else ''}")
    if args.dry_run:
        print(f"dry run: {len(parsed)} file(s) would be folded")
        return 0
    with open(DOC, "w") as out:
        out.write("\n".join(lines))
    with open(README, "w") as out:
        out.write("\n".join(readme + index) + "\n")
    for f, _, _ in parsed:
        os.remove(os.path.join(SYM, f))
    print(f"folded {len(parsed)} file(s) into docs/decompiling.md and listed them in docs/symptoms/README.md")
    return 0


if __name__ == "__main__":
    sys.exit(main())
