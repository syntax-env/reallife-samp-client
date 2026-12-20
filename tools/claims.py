#!/usr/bin/env python3
"""List the claimed chunk issues with their last activity, and flag the stale claims.

    python tools/claims.py [--stale-days 7] [--stale | --available]

A claim is a comment containing "Claimed" (or "claiming") on an open issue whose title starts with "Decompile" (a
chunk) or "Nonmatching:" (an object's functions in config/nonmatching.csv, tools/nonmatching.py); a later "Released"
comment ends it (docs/workflow.md#claims). An issue's last activity is the latest of its comments
and of the pull requests titled `#N: ...` (or, before 2026-10-20, ending in `(#N)`), opened, updated or merged. A
claim is stale when there's been no activity for more than --stale-days and no such pull request is open: anyone
may then ask on the issue and, after 2 days without an answer, take the chunk. `--stale` lists only those. It only
reads, with gh (-R Almamu/gtasa-android-matching). `--available` lists the open chunks nobody holds instead: parked
ones (released with tools/release.py, whose last comment says where each unit stands) first, then never-claimed ones.
Nonmatching issues are listed with their "Nonmatching:" prefix.
"""
import argparse
import datetime
import json
import re
import subprocess
import sys

REPO = "Almamu/gtasa-android-matching"
KINDS = ("Decompile ", "Nonmatching: ", "Match on arm64: ")
CLAIM = re.compile(r"\bclaim(ed|ing)\b", re.I)
RELEASE = re.compile(r"\breleas(ed|ing)\b", re.I)


def gh(*args):
    r = subprocess.run(["gh", *args, "-R", REPO], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"gh {' '.join(args)}: {r.stderr.strip()}")
    return json.loads(r.stdout)


def when(s):
    return datetime.datetime.fromisoformat(s.replace("Z", "+00:00")) if s else None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--stale-days", type=int, default=7, help="days without activity before a claim is stale")
    ap.add_argument("--stale", action="store_true", help="only the stale claims")
    ap.add_argument("--available", action="store_true", help="the open chunks nobody holds: parked, then unclaimed")
    args = ap.parse_args()

    issues = gh("issue", "list", "--state", "open", "--search", "Decompile in:title", "-L", "1000",
                "--json", "number,title,comments")
    issues += gh("issue", "list", "--state", "open", "--label", "nonmatching", "-L", "1000",
                 "--json", "number,title,comments")
    issues += gh("issue", "list", "--state", "open", "--label", "arm64", "-L", "1000",
                 "--json", "number,title,comments")
    prs = gh("pr", "list", "--state", "all", "-L", "2000", "--json", "number,title,state,updatedAt,mergedAt")
    by_issue = {}
    for p in prs:
        # "#N: ..." since 2026-10-20; earlier pull requests ended their title with "(#N)"
        m = re.match(r"#(\d+):", p["title"]) or re.search(r"\(#(\d+)\)\s*$", p["title"])
        if m:
            by_issue.setdefault(int(m.group(1)), []).append(p)

    now = datetime.datetime.now(datetime.timezone.utc)
    rows, free = [], []
    for i in issues:
        if not i["title"].startswith(KINDS):
            continue
        # chunks by their directory or file; nonmatching issues keep their prefix
        name = i["title"][len("Decompile "):] if i["title"].startswith("Decompile ") else i["title"]
        claimant, claimed_at, released_at = None, None, None
        for c in i["comments"]:  # in order: the last claim or release wins
            if RELEASE.search(c["body"]):
                claimant, claimed_at, released_at = None, None, c["createdAt"]
            elif CLAIM.search(c["body"]):
                claimant, claimed_at, released_at = (c.get("author") or {}).get("login", "?"), c["createdAt"], None
        if not claimant:
            free.append((i["number"], when(released_at), name))
            continue
        times = [when(c["createdAt"]) for c in i["comments"]]
        open_prs = []
        for p in by_issue.get(i["number"], []):
            times.append(when(p["mergedAt"]) or when(p["updatedAt"]))
            if p["state"] == "OPEN":
                open_prs.append(p["number"])
        last = max(t for t in times if t)
        days = (now - last).days
        stale = days > args.stale_days and not open_prs
        rows.append((i["number"], claimant, last, days, open_prs, stale, name))

    if args.available:
        free.sort(key=lambda r: (r[1] is None, r[0]))
        print(f"{'issue':>6}  {'parked on':<10}  chunk")
        for n, released, title in free:
            print(f"{'#' + str(n):>6}  {released:%Y-%m-%d}  {title[:70]}" if released else
                  f"{'#' + str(n):>6}  {'-':<10}  {title[:70]}")
        print(f"{len(free)} open chunk, nonmatching or arm64 issue(s) nobody holds: {sum(r[1] is not None for r in free)} parked (their last "
              "comment says where each unit stands), the rest never claimed or released without a note")
        return 0
    rows.sort(key=lambda r: (not r[5], -r[3]))
    shown = [r for r in rows if r[5] or not args.stale]
    print(f"{'issue':>6}  {'claimant':<14} {'last activity':<11} {'days':>4}  {'open PRs':<10} {'':5}  chunk")
    for n, who, last, days, open_prs, stale, title in shown:
        prs_s = ",".join(f"#{p}" for p in open_prs) or "-"
        print(f"{'#' + str(n):>6}  {who:<14} {last:%Y-%m-%d}  {days:>4}  {prs_s:<10} {'STALE' if stale else '':5}  "
              f"{title[:60]}")
    print(f"{len(rows)} claimed chunk(s), {sum(r[5] for r in rows)} stale (no activity for more than "
          f"{args.stale_days} days and no open pull request)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
