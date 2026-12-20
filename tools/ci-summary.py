#!/usr/bin/env python3
"""Print build/report.json (objdiff's format, from `make report`) as Markdown, for a CI job summary.

    python3 tools/ci-summary.py [build/report.json] >> "$GITHUB_STEP_SUMMARY"
"""
import json
import sys

r = json.load(open(sys.argv[1] if len(sys.argv) > 1 else "build/report.json"))
m = r["measures"]
print(f"**{m['matched_code'] / m['total_code']:.2%}** matching: {m['matched_code']:,} of {m['total_code']:,} "
      f"bytes, {m['matched_functions']:,} of {m['total_functions']:,} functions\n")
print("| Area | Matching | Total |\n|---|---|---|")
for c in r["categories"]:
    print(f"| {c['name']} | {c['measures']['matched_code']:,} | {c['measures']['total_code']:,} |")
