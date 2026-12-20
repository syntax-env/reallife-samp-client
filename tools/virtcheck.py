#!/usr/bin/env python3
"""Check a hand-written header's in-class virtual functions against the original.

    python tools/virtcheck.py lib/armeabi-v7a/libGTASA.so src/Code/Event/Events.h [more headers...] [-v]

Compiles a probe that makes clang emit each class's vtable (by defining the class's virtual destructor, or else its
first virtual declared without a body, or else a constructor), and with it every virtual the header defines in the
class body. Then:

- a body for a function the original defines in a `.cpp` (`tools/defsites.py`: out of line, or inline at a `.cpp`
  line) is reported as an error: the original's copy of it is that definition, not a weak copy of an in-class virtual;
- the other virtuals are compared with the original's copies (`tools/funcdiff.py`). A `Clone` that calls a
  constructor the original defined out of line can't match here: the original inlined it in the `.cpp`.

The functions the probe defines itself (key functions, constructors) and destructors aren't reported. Given the
arm64 library (lib/arm64-v8a), the probe is compiled for arm64 (tools/cc.sh's GTASA_ARCH) and compared with it.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def include(header):
    """How a probe includes `header`: (the #include path, extra flags). clang.exe (tools/cc.sh, under wine) takes an
    #include "/home/..." for a relative path and doesn't find it, and long relative paths pass Windows' MAX_PATH: a
    header under src/ is included through -I src, as the units do, any other through its own directory."""
    path, src = os.path.abspath(header), os.path.join(ROOT, "src")
    if path.startswith(src + os.sep):
        return os.path.relpath(path, src), []
    return os.path.basename(path), ["-I" + os.path.dirname(path)]


def probe_source(header):
    """The probe's source and the names (Class::method) of the functions it defines."""
    text = open(header).read()
    lines, stubs = ['#include "%s"' % include(header)[0]], set()
    global unreached
    unreached = []
    for c in re.finditer(r"^(?:class|struct) (\w+)(?: : public [\w:<>]+)?\n\{\n(.*?)^\};", text, re.M | re.S):
        cls, body = c.group(1), c.group(2)
        if "virtual" not in body:
            continue
        if re.search(r"^    virtual ~" + cls + r"\(\);", body, re.M):
            lines.append(f"{cls}::~{cls}() {{}}")
            stubs.add(f"{cls}::~{cls}")
            continue
        key = None
        for l in body.split("\n"):
            k = re.match(r"^    virtual (.+?)\b(\w+)\((.*)\)( const)?;  // vtable \d+$", l)
            if k and "= 0" not in l and "~" not in l and not re.search(rf"\b{cls}::{k.group(2)}\(", text):
                key = k  # declared without a body, and not defined (inline) further down the header either
                break
        if key:
            ret, name, args, const = key.groups()
            ret = ret.strip()
            lines.append(f"{ret} {cls}::{name}({args}){const or ''} {{ {'' if ret == 'void' else 'for (;;) {}'} }}")
            stubs.add(f"{cls}::{name}")
            continue
        ctor = re.search(r"^    (?:explicit )?" + cls + r"\((.*)\);$", body, re.M)
        if ctor:
            lines.append(f"{cls}::{cls}({ctor.group(1)}) {{}}")
            stubs.add(f"{cls}::{cls}")
        elif not re.search(r"^    (?:explicit )?" + cls + r"\(", body, re.M):
            # every virtual has a body and no constructor is declared: create one to emit the vtable
            lines.append(f"void probe_{cls}() {{ delete new {cls}; }}")
        else:
            unreached.append(cls)
    return "\n".join(lines) + "\n", stubs


def demangle(names):
    out = subprocess.run(["llvm-cxxfilt"], input="\n".join(names), capture_output=True, text=True).stdout.split("\n")
    return dict(zip(names, out))


def qualified(demangled):
    m = re.match(r"([\w:<>, ]+?::~?\w+)\(", demangled)
    return m.group(1) if m else demangled


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("headers", nargs="+")
    ap.add_argument("-v", action="store_true", help="list every virtual checked")
    args = ap.parse_args()
    # the probe compiles for the binary's architecture (tools/cc.sh's GTASA_ARCH), unless GTASA_ARCH is set
    with open(args.binary, "rb") as f:
        os.environ.setdefault("GTASA_ARCH", "arm64" if f.read(5)[4:] == b"\x02" else "armv7")
    errors = differ = ok = 0
    with tempfile.TemporaryDirectory() as tmp:
        for header in args.headers:
            rel = os.path.relpath(os.path.abspath(header), os.path.join(ROOT, "src"))
            src, stubs = probe_source(header)
            for cls in unreached:
                print(f"?? {rel}: {cls}'s vtable can't be emitted by the probe (its constructors are defined inline)")
            cpp, obj = os.path.join(tmp, "probe.cpp"), os.path.join(tmp, "probe.o")
            open(cpp, "w").write(src)
            r = subprocess.run([os.path.join(HERE, "cc.sh"), cpp, obj, "-I" + os.path.join(ROOT, "src"),
                                *include(header)[1]],
                               capture_output=True, text=True)
            if r.returncode:
                print(f"{rel}: the probe doesn't compile\n{r.stderr[:2000]}")
                errors += 1
                continue
            nm = subprocess.run(["llvm-nm", "--defined-only", obj], capture_output=True, text=True).stdout
            emitted = {l.split()[-1] for l in nm.splitlines() if l.split()[-2] in "TtWw"}
            dem = demangle(sorted(emitted))
            # destructors are left out: the probe defines the declared ones and the compiler the implicit ones
            ours = {n for n, d in dem.items()
                    if qualified(d) not in stubs and "::" in d and not re.search(r"D[012]Ev$", n)}
            sites = subprocess.run([sys.executable, "-B", os.path.join(HERE, "defsites.py"), args.binary, rel],
                                   capture_output=True, text=True).stdout
            # defined in a .cpp: "out-of-line", or "inline" at a .cpp line (inlined in that unit too)
            out_of_line = {f[2] for f in (l.split("\t") for l in sites.splitlines())
                           if len(f) >= 3 and re.search(r"\.(cpp|c):\d+$", f[0])}
            for n in sorted(ours & out_of_line):
                print(f"!! {rel}: {dem[n]} is defined in a .cpp in the original; declare it only")
                errors += 1
            diff = subprocess.run([sys.executable, "-B", os.path.join(HERE, "funcdiff.py"), args.binary, obj],
                                  capture_output=True, text=True).stdout
            for line in diff.splitlines():
                m = re.match(r"^(OK|XX|\?\?) (\S+?)(?::| \()", line)
                if not m or m.group(2) not in ours - out_of_line:
                    continue
                if m.group(1) == "OK":
                    ok += 1
                    if args.v:
                        print(f"OK {rel}: {dem[m.group(2)]}")
                else:
                    differ += 1
                    print(f"{m.group(1)} {rel}: {dem[m.group(2)]}{line[line.index(':'):] if ':' in line else ''}")
    print(f"{ok} in-class virtuals match, {differ} differ; {errors} errors")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
