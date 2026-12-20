#!/usr/bin/env python3
"""Check the virtual function tables of the hand-written headers against the original's vtables.

    python tools/vtables.py lib/armeabi-v7a/libGTASA.so src/Code/Core/Entity.h [more headers...] [-v]
    python tools/vtables.py lib/arm64-v8a/libGTASA.so src/Code/Core/Entity.h [more headers...] [-v]

For each class defined in the headers that has a vtable in the original (_ZTV<class>), a probe file that deletes an
instance is compiled with clang's -fdump-vtable-layouts, and each slot is compared with the function the original's
vtable points to (by method name and parameter count: the dump spells types as the source does). Pure virtual slots
are __cxa_pure_virtual in the original. Exits non-zero if any class differs.

Given the arm64 library (lib/arm64-v8a), the slots are 8 bytes, filled by its RELA relocations (R_AARCH64_ABS64 against
the function's symbol, or R_AARCH64_RELATIVE with the address in the addend), and the probe is compiled for arm64
(tools/cc.sh's GTASA_ARCH), so the headers' arm64 conditionals are the ones checked.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import elfmodel  # noqa: E402

CLASS = re.compile(r"^(?:class|struct)\s+(\w+)\b[^;]*$")


def mangle_class(name):
    return f"{len(name)}{name}"


def original_vtables(m):
    """{class: [slot names]} from the original's _ZTV symbols: each slot's function, as 'Class::method/argc'."""
    by_addr = {}
    for s in m.symtab:
        if s.type == "FUNC" and s.bind in ("GLOBAL", "WEAK", "LOCAL") and s.name:
            by_addr.setdefault(s.value & ~1, s.name)
    if m.arm64:
        return original_vtables64(m, by_addr)
    # most slots are filled at load time: R_ARM_ABS32 against the function's symbol, or R_ARM_RELATIVE with the
    # address in the word
    abs_targets = {off: name for off, typ, name, _ in m.relocs[".rel.dyn"] if typ == "R_ARM_ABS32" and name}
    out = {}
    names = [s for s in m.symtab if s.name.startswith("_ZTV") and s.type == "OBJECT" and s.size]
    for s in names:
        slots = []
        for a in range(s.value + 8, s.value + s.size, 4):
            word = m.u32(a)
            target = abs_targets.get(a) or by_addr.get(word & ~1)
            slots.append(target)
        out[s.name] = slots
    return out


def original_vtables64(m, by_addr):
    """original_vtables() for arm64: 8-byte slots after the offset to top and the RTTI pointer, filled by RELA
    relocations (the words in the file are zero): R_AARCH64_ABS64 against the function's symbol, R_AARCH64_RELATIVE
    with the function's address in the addend."""
    abs_targets, relative = {}, {}
    for off, typ, name, value in m.relocs[m.dynrel]:
        if typ == "R_AARCH64_ABS64" and name:
            abs_targets[off] = name
        elif typ == "R_AARCH64_RELATIVE":
            relative[off] = value
    out = {}
    for s in m.symtab:
        if not (s.name.startswith("_ZTV") and s.type == "OBJECT" and s.size):
            continue
        out[s.name] = [abs_targets.get(a) or by_addr.get(relative.get(a, m.u64(a)))
                       for a in range(s.value + 16, s.value + s.size, 8)]
    return out


def demangled(names):
    r = subprocess.run(["llvm-cxxfilt"], input="\n".join(n or "?" for n in names), capture_output=True, text=True)
    return r.stdout.split("\n")[:len(names)]


def key(sig):
    """'Class::method/argc' of a demangled or clang-printed signature."""
    sig = re.sub(r"\s*\[(complete|deleting)\]", "", sig).strip()
    m = re.search(r"([\w:~]+)\((.*)\)( const)?$", sig)
    if not m:
        return sig
    args = m.group(2).strip()
    argc = 0 if not args or args == "void" else args.count(",") + 1 - len(re.findall(r"<[^<>]*,[^<>]*>", args))
    return f"{m.group(1).split(' ')[-1]}/{argc}"


def include(header):
    """How a probe includes `header`: (the #include path, extra flags). clang.exe (tools/cc.sh, under wine) takes an
    #include "/home/..." for a relative path and doesn't find it, and long relative paths pass Windows' MAX_PATH: a
    header under src/ is included through -I src, as the units do, any other through its own directory."""
    path, src = os.path.abspath(header), os.path.join(ROOT, "src")
    if path.startswith(src + os.sep):
        return os.path.relpath(path, src), []
    return os.path.basename(path), ["-I" + os.path.dirname(path)]


def dump_layout(header, cls, tmp, virtuals=()):
    """clang's layout of cls's vtable: computed for a delete through a pointer (a virtual destructor) or, failing
    that, for the address of one of its virtual functions."""
    probes = [f"void probe({cls} *p) {{ delete p; }}"] + [f"void probe() {{ (void)&{cls}::{v}; }}" for v in virtuals]
    # a protected virtual's address can only be taken through a derived class
    probes += [f"struct Probe : {cls} {{ void probe() {{ (void)&Probe::{v}; }} }};\nvoid use(Probe *p) {{ p->probe(); }}"
               for v in virtuals[:1]]
    m = None
    inc, flags = include(header)
    for probe in probes:
        src = os.path.join(tmp, "p.cpp")
        with open(src, "w") as f:
            f.write(f'#include "{inc}"\n{probe}\n')
        r = subprocess.run([os.path.join(HERE, "cc.sh"), src, os.path.join(tmp, "p.o"), "-I" + os.path.join(ROOT, "src"),
                            *flags,
                            "-Xclang", "-fdump-vtable-layouts"], capture_output=True, text=True)
        m = re.search(rf"^Vtable for '{cls}' \(\d+ entries\)\.\n(.*?)(?:\n\n|\Z)", r.stdout + r.stderr, re.S | re.M)
        if m:
            break
    if not m:
        return None
    slots = []
    for line in m.group(1).splitlines():
        e = re.match(r"\s+(\d+) \| (.*)$", line)
        if e and "offset_to_top" not in e.group(2) and "RTTI" not in e.group(2):
            slots.append(e.group(2))
    return slots


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("headers", nargs="+")
    ap.add_argument("-v", action="store_true")
    args = ap.parse_args()
    m = elfmodel.load(args.binary)
    # the probes compile for the binary's architecture (tools/cc.sh's GTASA_ARCH), unless GTASA_ARCH is set
    os.environ.setdefault("GTASA_ARCH", "arm64" if m.arm64 else "armv7")
    vt = original_vtables(m)
    bad = checked = 0
    with tempfile.TemporaryDirectory() as tmp:
        for h in args.headers:
            lines = open(h).read().splitlines()
            for n, line in enumerate(lines):
                c = CLASS.match(line.strip())
                if not c:
                    continue
                cls = c.group(1)
                body = []
                for l in lines[n + 1:]:
                    if l.startswith("};"):
                        break
                    body.append(l)
                virtuals = [v.group(1) for l in body for v in [re.search(r"virtual [^(]*?(\w+)\(", l)] if v
                            and not v.group(1).startswith("~")]
                orig = vt.get(f"_ZTV{mangle_class(cls)}")
                if orig is None:
                    continue
                ours = dump_layout(h, cls, tmp, virtuals)
                if ours is None and not virtuals and not any("virtual" in l for l in body):
                    if args.v:  # no virtuals of its own: its vtable is its base's layout, checked with the base
                        print(f"-- {cls}: no virtual functions of its own (its base's layout)")
                    continue
                if ours is None:
                    print(f"?? {cls}: no layout (not dynamic in our header?)")
                    bad += 1
                    continue
                checked += 1
                theirs = demangled(orig)
                diffs = []
                for i in range(max(len(ours), len(theirs))):
                    o = ours[i] if i < len(ours) else "(none)"
                    t = theirs[i] if i < len(theirs) else "(none)"
                    if "pure" in o and "__cxa_pure_virtual" in t:
                        continue
                    if i >= len(ours) and i < len(orig) and not orig[i]:
                        continue  # the word after the last slot (no symbol, no relocation)
                    if "~" in o and "~" in t:
                        continue  # a trivial destructor is an alias of its base's: same address, the base's name
                    if i < len(orig) and orig[i] is None and i < len(ours):
                        pass  # unresolved: reported below
                    if key(o).split("::")[-1] != key(t).split("::")[-1]:
                        diffs.append((i, o, t))
                if diffs:
                    bad += 1
                    print(f"XX {cls}: {len(diffs)} slots differ ({len(ours)} ours, {len(theirs)} original)")
                    for i, o, t in diffs[:6 if not args.v else None]:
                        print(f"     {i:3d}: ours {o}  |  original {t}")
                elif args.v:
                    print(f"OK {cls}: {len(ours)} slots")
    print(f"{checked - bad}/{checked} vtables match")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
