#!/usr/bin/env python3
"""Cut an LLVM IR module (.ll) down to one function's definition, for fast IR experiments.

    tools/irfunc.py IN.ll MANGLED OUT.ll

Every other function definition becomes a declaration; aliases of dropped functions and the use-list orders of
globals are dropped (they count uses in the deleted bodies), the function's own values' use-list orders are kept. Compiling OUT.ll for code generation only
(tools/cc.sh --ir OUT.ll out.o -Xclang -disable-llvm-passes) gives the function's code in a fraction of the whole
file's time; check once that it gives the same bytes as the whole module (docs/decompiling.md#5-working-from-the-ir).
A function that tail-calls another function of the same file doesn't: a call to a declaration isn't turned into a
tail call (`b`) as one to a definition is.
"""
import re
import sys

DEFINE = re.compile(r"define\b.*?@(\"[^\"]+\"|[\w.$]+)\(")
# a use-list order of anything but the function's own values (a global, a constant): its uses elsewhere are gone
GLOBAL_USELIST = re.compile(r"\s+uselistorder\s(?!.*\s%[\w.]+, \{)")
# Linkage and attributes a declaration can't have
DROP_WORDS = re.compile(
    r"\b(internal|private|linkonce_odr|weak_odr|linkonce|weak|available_externally|common|appending)\s+")
DROP_TAIL = re.compile(r"\s+(comdat(\(\$[^)]*\))?|section\s+\"[^\"]*\"|personality\s+.*?(?=\s+!|\s*\{|$)|"
                       r"prefix\s+\S+\s+\S+|prologue\s+\S+\s+\S+|![\w.]+\s+!\d+)")


def declare(define_line):
    line = define_line.rstrip()
    assert line.endswith("{"), line
    line = line[: -1].rstrip()
    line = DROP_WORDS.sub("", line[len("define "):])
    line = DROP_TAIL.sub("", line)
    return "declare " + line + "\n"


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__.strip())
    src, keep, dst = sys.argv[1:]
    out = []
    kept = False
    lines = open(src).readlines()
    defined = {m.group(1).strip('"') for m in (DEFINE.match(line) for line in lines) if m}
    dropped = defined - {keep}
    i = 0
    while i < len(lines):
        line = lines[i]
        m = DEFINE.match(line)
        if m:
            name = m.group(1).strip('"')
            end = i
            while lines[end].rstrip() != "}":
                end += 1
            if name == keep:
                # a global's use-list order (written in the last function using it) counts the deleted uses too
                out.extend(body for body in lines[i:end + 1] if not GLOBAL_USELIST.match(body))
                kept = True
            else:
                out.append(declare(line))
            i = end + 1
            continue
        if line.startswith("uselistorder"):
            i += 1
            continue
        m = re.match(r"@([\w.$]+) = .*\balias\b.*@([\w.$]+)", line)
        if m and m.group(2) in dropped:
            i += 1
            continue
        out.append(line)
        i += 1
    if not kept:
        sys.exit(f"irfunc.py: no definition of {keep} in {src}")
    open(dst, "w").writelines(out)


if __name__ == "__main__":
    main()
