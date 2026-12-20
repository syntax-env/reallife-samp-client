#!/usr/bin/env python3
"""Compare the enum types and named constants in our object's DWARF with the original's compile unit for it.

    python tools/cuenums.py lib/armeabi-v7a/libGTASA.so build/cc/<object>.o [more objects] [--all] [--brief]
        [--no-locals] [--all-locals]
    python tools/cuenums.py lib/arm64-v8a/libGTASA.so build/arm64/cc/<object>.o ...

A compile unit's DWARF lists the enum types and the constants (`DW_AT_const_value`) its source used, so the
original's list for a unit is an oracle for naming (`docs/workflow.md#naming`): our objects (`build/cc`, compiled
with `-g` and not yet grafted; `build/obj` carries the original's DWARF) are compared with the original's compile
unit of the same source (found by name through `tools/dwarflayout.py`'s cached list of compile units; only that
unit is dumped, so a run takes under a second per object; the first run on a binary builds the cache, ~10 s). The
arm64 binary works the same way with `build/arm64/cc`'s objects, but name from armv7's lists: arm64's also differ
where that build emitted other code (an inline method kept out of line brings its class's enums).

For each object it prints, split into `only in the original`, `only in ours` and `differ` (`--all` adds `shared`):

- `enums`: enum types, keyed by their qualified name (`CPlayerInfo::ePlayerState`) or, for an anonymous one, by
  its scope and first enumerator (`enum {STRFLAG_DONTDELETE,...}`), with the header and line that declare them and
  their enumerators (`NAME=value`), so a number in our source can be mapped to the original's name. `differ`: one
  enum on both sides with other enumerators or values, or an enum only one side has under its key that shares
  enumerator names with one only the other side has (renamed, or anonymous on one side): both are printed with
  the names only one side has.
- `constants`: file-, namespace- and class-scope constants (`static const`/`constexpr` variables and members whose
  DWARF has a `DW_AT_const_value`: `Bmx.cpp`'s `static TweakFloat BMX_SPRINT_BOOST = 0.25f`), with value (a float's
  bits as a float) and declaration. `differ`: another value.
- `local constants`: function-scope `const` locals (and `static const` ones) with a constant value: a
  `DW_AT_const_value`, or a location list that is one constant throughout (`DW_OP_constu 0x3e800000,
  DW_OP_stack_value`, LLVM's form for a `const float` local). Keyed by function and name (overloads share a key),
  inlined copies counted once. One only one side has gets a note when the other side declares the local with no
  constant value (`CPhysical::ApplyFriction`'s `TEST_BIKE_FRICTION_*`: plain `float`s in the original). `differ`:
  another value (`TWEAK_FRICTION_SPARK_DIRECTION` 0.1f in the original, 0.2f in ours, same code: the original
  folded it into an expression). `--all-locals` takes every local with a constant value (also plain locals LLVM
  folded: noisy), `--no-locals` none.

How to read it (what the naming waves learned, `docs/journal/2026-11-05-1237-script-units-enum-oracle.md`):

- **Only in the original**: the original's source used that enum or constant in an expression or a declared entity
  where ours doesn't: a number our source still spells as a literal (find it by value in the unit), a name ours
  spells differently (`TASK_PRIMARY_*` for `TASK_PRIORITY_*`; check `differ`), or a member or parameter of that type
  in a class the original's headers declare and ours don't (yet).
- **Only in ours**: debug info the original lacks: a name the original's source didn't write there. Make it a
  `#define` with the same name (macros leave no DWARF), or go back to the number with a comment.
- **Case labels don't put an enum into the DWARF**; only expressions (`x == B`, an argument, an assignment) and
  declared entities (a member, local or parameter of the enum type) do. A unit whose DWARF lacks an enum may still
  have spelled its case labels (array bounds, enumerator initialisers) with it: name those only with other evidence.
  An enum appears only where something uses it, so its absence rules out expression uses, not every use.
- **Tweak floats** (`TweakFloat`, `const float`; file-scope statics or function-scope locals) appear only where
  something uses them, and locals only while their value stays constant; a function whose draft writes the literal
  shows the name in `only in the original`.
- Class-scope constants come with their class: a class our headers define more fully (or less) than the original's
  adds (or drops) its `static const` members, so check those against the class, not the unit's code.

Exit status 0; `--brief` prints one line per object (counts only in the original / only in ours / differing).
"""
import argparse
import csv
import os
import posixpath
import re
import struct
import subprocess
import sys
import textwrap

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dwarflayout  # noqa: E402
from dwarf2h import PROJECT_ROOTS, SYSTEM_ROOTS  # noqa: E402
from locals import first_line, parse, type_name  # noqa: E402
from units import tree_path  # noqa: E402

SCOPES = ("namespace", "class_type", "structure_type", "union_type", "subprogram")
LOCAL_SCOPES = ("subprogram", "lexical_block", "inlined_subroutine")


def unescape(s):
    return s.replace("\\\\", "\\")


def string(v):
    """The string of an attribute's text (`("...")`), escapes undone."""
    m = re.search(r'"(.*)"', v or "")
    return unescape(m.group(1)) if m else ""


class Unit:
    """One compile unit's DIEs, from an `llvm-dwarfdump --debug-info` dump."""

    def __init__(self, text):
        self.dies = parse(text, {})
        self.cu = next((d for d in self.dies.values() if d.tag == "compile_unit"), None)
        self.comp_dir = string(self.cu.attrs.get("comp_dir")) if self.cu is not None else ""

    def get(self, off):
        return self.dies.get(off) if off is not None else None

    def chain(self, die):
        """The DIE, then its abstract origin and specification, recursively."""
        seen = set()
        while die is not None and die.off not in seen:
            seen.add(die.off)
            yield die
            die = self.get(die.ref("abstract_origin")) or self.get(die.ref("specification"))

    def attr(self, die, name):
        for d in self.chain(die):
            if name in d.attrs:
                return d.attrs[name]
        return None

    def root(self, die):
        """The last DIE of the chain: the abstract or declaring DIE, whose parent is the declaring scope."""
        last = die
        for last in self.chain(die):
            pass
        return last

    def base_type(self, die):
        """A variable's type with typedefs and qualifiers stripped (`TweakFloat` is `float`), for its value."""
        t = next((self.get(d.ref("type")) for d in self.chain(die) if "type" in d.attrs), None)
        seen = set()
        while t is not None and t.off not in seen and t.tag in ("typedef", "const_type", "volatile_type"):
            seen.add(t.off)
            t = self.get(t.ref("type"))
        return self.name(t) if t is not None and t.tag == "base_type" else ""

    def is_const(self, die):
        """Whether a variable's type is `const` (through typedefs: `TweakFloat` is `const float`)."""
        t = next((self.get(d.ref("type")) for d in self.chain(die) if "type" in d.attrs), None)
        seen = set()
        while t is not None and t.off not in seen:
            seen.add(t.off)
            if t.tag == "const_type":
                return True
            if t.tag not in ("typedef", "volatile_type"):
                return False
            t = self.get(t.ref("type"))
        return False

    def name(self, die):
        return string(self.attr(die, "name")) if self.attr(die, "name") else ""

    def scope(self, die):
        """`A::B::` for the namespaces, classes and functions around a DIE (following a function's specification to
        its class); `(anonymous struct)` for an unnamed one."""
        parts = []
        p = die.parent
        while p is not None and p.tag != "compile_unit":
            if p.tag in SCOPES:
                if p.tag == "subprogram":
                    r = self.root(p)
                    parts.append(self.name(p) or "(function)")
                    parts.extend(reversed(self.scope(r).split("::")[:-1]))
                    break
                parts.append(self.name(p) or f"(anonymous {p.tag.split('_')[0]})")
            p = p.parent
        return "".join(f"{s}::" for s in reversed(parts) if s)

    def decl(self, die):
        f = string(self.attr(die, "decl_file")) or (self.attr(die, "decl_file") or "").strip("()")
        line = first_line(self.attr(die, "decl_line"))
        return f"{self.path(f)}:{line}" if f else ""

    def path(self, p):
        """A declaring file as the source tree spells it: `Code/Core/Crime.h`, `thirdparty/...`, `<cmath>`'s
        include name for system headers."""
        p = posixpath.normpath(unescape(p).replace("\\", "/"))
        low = p.lower()
        for root, out in PROJECT_ROOTS:
            if low.startswith(root):
                return out + p[len(root):]
        for root in SYSTEM_ROOTS:
            if low.startswith(root):
                return "<" + p[len(root):] + ">"
        if self.comp_dir:
            cd = posixpath.normpath(self.comp_dir.replace("\\", "/")).lower().rstrip("/") + "/"
            if low.startswith(cd):
                p = p[len(cd):]
                return p[4:] if p.startswith("src/") else p
        m = re.search(r"/(?:sources/cxx-stl/[^/]+|sysroot/usr|sources/android/support)/include/(.*)", p)
        if m:
            return "<" + re.sub(r"^arm-linux-androideabi/|^aarch64-linux-android/", "", m.group(1)) + ">"
        return p


def float_text(x, single=True):
    """The shortest decimal that reads back as the same float (`0.06f`, not `0.0599999987f`)."""
    if x != x or x in (float("inf"), float("-inf")):
        return repr(x)
    fixed = x == 0 or 1e-5 <= abs(x) < 1e9
    t = repr(x)
    for p in range(0 if fixed else 1, 20):
        t = f"{x:.{p}f}" if fixed else f"{x:.{p}g}"
        back = float(t)
        if (struct.unpack("<f", struct.pack("<f", back))[0] if single else back) == x:
            break
    if "e" not in t and "." not in t:
        t += ".0"
    return t + ("f" if single else "")


def value(v, ty):
    """A `DW_AT_const_value` as text: integers in decimal (hex too when large), a float's bits also as a float."""
    v = first_line(v).strip("(")
    m = re.match(r"<0x[0-9a-f]+>\s*(.*)", v)
    if m:  # a block: little-endian bytes
        bs = bytes(int(b, 16) for b in m.group(1).split())
        if "double" in ty and len(bs) == 8:
            return float_text(struct.unpack('<d', bs)[0], False)
        if "float" in ty and len(bs) == 4:
            return float_text(struct.unpack('<f', bs)[0])
        return v
    try:
        n = int(v, 0)
    except ValueError:
        return v
    if "float" in ty and "double" not in ty:
        return float_text(struct.unpack('<f', struct.pack('<I', n & 0xFFFFFFFF))[0])
    if "double" in ty:
        return float_text(struct.unpack('<d', struct.pack('<Q', n & 0xFFFFFFFFFFFFFFFF))[0], False)
    return f"{n} ({n:#x})" if abs(n) >= 0x10000 else str(n)


def constant_location(loc):
    """The value of a location list whose every entry is one constant (`DW_OP_constu 0x3e800000, DW_OP_stack_value`:
    LLVM's location for a `const float` local it didn't give a `DW_AT_const_value`), as `(N)`, or None."""
    entries = re.findall(r"\): (.*?)\)?$", loc, re.M)
    vals = {m.group(1) for m in (re.fullmatch(r"DW_OP_const[us] (\S+), DW_OP_stack_value", e.strip()) for e in entries)
            if m}
    if entries and len(vals) == 1 and all("DW_OP_stack_value" in e and "DW_OP_piece" not in e for e in entries):
        return f"({vals.pop()})"
    return None


def wrap(text):
    return textwrap.wrap(text, width=118, initial_indent=" " * 6, subsequent_indent=" " * 8, break_long_words=False,
                         break_on_hyphens=False)


class Enum:
    def __init__(self, key, scope, decl, items):
        self.key, self.scope, self.decl, self.items = key, scope.rstrip(":"), decl, items  # items: [(name, value)]

    def text(self, only=None):
        return " ".join(f"{n}={v}" for n, v in self.items if only is None or n in only)


class Const:
    def __init__(self, key, decl, ty, values):
        self.key, self.decl, self.ty, self.values = key, decl, ty, values

    def text(self):
        return f"{self.ty} = {', '.join(sorted(self.values))}"


def collect(u, locals_mode):
    """({key: Enum}, {key: Const} for file and class scope, {key: Const} for function scope)."""
    enums, consts, local_consts = {}, {}, {}
    local_types = {}  # every function-scope variable's key: its type
    for die in u.dies.values():
        if die.tag == "enumeration_type":
            items = [(u.name(c), value(c.attrs.get("const_value", ""), ""))
                     for c in die.children if c.tag == "enumerator"]
            if not items and "declaration" in die.attrs:
                continue
            nm = u.name(die)
            key = u.scope(die) + (nm if nm else "enum {" + (items[0][0] if items else "") + ",...}")
            if key in enums and enums[key].items != items:
                key += f" @{u.decl(die)}"
            enums.setdefault(key, Enum(key, u.scope(die), u.decl(die), items))
        elif die.tag in ("variable", "member") and ("const_value" in die.attrs or "location" in die.attrs):
            cv = die.attrs.get("const_value")
            r = u.root(die)
            ty = type_name(u.attr(die, "type"))
            base = u.base_type(die)
            in_function = False
            p = r.parent
            while p is not None and p.tag != "compile_unit":
                if p.tag in LOCAL_SCOPES:
                    in_function = True
                    break
                p = p.parent
            if not in_function:
                if cv is None:
                    continue
                key = u.scope(r) + u.name(r)
                consts.setdefault(key, Const(key, u.decl(r), ty, set())).values.add(value(cv, base))
                continue
            if locals_mode == "none" or die.tag != "variable":
                continue
            local_types.setdefault(u.scope(r) + u.name(r), ty)
            if locals_mode == "const" and not u.is_const(die):
                continue
            cv = cv if cv is not None else constant_location(die.attrs.get("location", ""))
            if cv is None:
                continue
            key = u.scope(r) + u.name(r)
            local_consts.setdefault(key, Const(key, u.decl(r), ty, set())).values.add(value(cv, base))
    for die in u.dies.values():  # the other function-scope variables, for `only in` notes
        if die.tag == "variable" and locals_mode != "none":
            r = u.root(die)
            p = r.parent
            while p is not None and p.tag not in LOCAL_SCOPES + ("compile_unit",):
                p = p.parent
            if p is not None and p.tag in LOCAL_SCOPES:
                local_types.setdefault(u.scope(r) + u.name(r), type_name(u.attr(die, "type")))
    return enums, consts, local_consts, local_types


def dump(binary, offset=None):
    cmd = ["llvm-dwarfdump"] + ([f"--debug-info={offset:#x}", "-c"] if offset is not None else ["--debug-info"])
    return subprocess.run(cmd + [binary], capture_output=True, text=True, errors="replace").stdout


def source_of(obj, ours):
    """Our object's source as config/units.csv spells it (`Code/Control/script6.cpp`), from its compile unit's name
    or, failing that, its path under build/cc or build/arm64/cc."""
    name = posixpath.normpath(string(ours.cu.attrs.get("name")).replace("\\", "/")) if ours.cu is not None else ""
    if name.startswith("src/"):
        return name[4:]
    if name.startswith("Code/") or name.startswith("OSWrapper/") or name.startswith("RWMBR/"):
        return name
    rel = os.path.relpath(os.path.abspath(obj), os.path.abspath("build"))
    rel = re.sub(r"^(arm64/)?cc/", "", rel)
    with open("config/units.csv") as f:
        for row in csv.DictReader(f):
            if row["object"] == rel:
                return row["source"]
    return name or None


class Original:
    def __init__(self, binary):
        self.binary = binary
        self.cus = {}
        for c in dwarflayout.layout(binary)["cus"]:
            src = tree_path(c["name"] or "")
            if src:
                self.cus.setdefault(src.lower(), c["info"])

    def unit(self, source):
        off = self.cus.get(source.lower())
        if off is None:
            return None, None
        return off, Unit(dump(self.binary, off + 11))  # the unit's DIE follows its 11-byte (DWARF32 v4) header


def compare(orig, ours, args, out):
    lines, counts = [], [0, 0, 0]
    oe, oc, ol, otypes = collect(orig, args.locals)
    ue, uc, ul, utypes = collect(ours, args.locals)

    # enums: by key, then the leftovers paired by shared enumerator names
    only_o = [k for k in oe if k not in ue]
    only_u = [k for k in ue if k not in oe]
    differ = [(oe[k], ue[k]) for k in oe if k in ue and oe[k].items != ue[k].items]
    shared = [k for k in oe if k in ue and oe[k].items == ue[k].items]
    names_u = {k: {n for n, _ in ue[k].items} for k in only_u}
    for k in list(only_o):
        names = {n for n, _ in oe[k].items}
        best = max(only_u, key=lambda j: len(names & names_u[j]), default=None)
        if best is not None and names & names_u[best]:
            differ.append((oe[k], ue[best]))
            only_o.remove(k)
            only_u.remove(best)

    def section(title, items):
        if items:
            lines.append(f"  {title}:")
            lines.extend(items)

    def enum_lines(keys, table):
        res = []
        for k in sorted(keys):
            e = table[k]
            res.append(f"    {e.key}  {e.decl}")
            res.extend(wrap(e.text()))
        return res

    def differ_lines(pairs):
        res = []
        for o, u in sorted(pairs, key=lambda p: p[0].key):
            od, ud = dict(o.items), dict(u.items)
            res.append(f"    {o.key}  {o.decl}" + (f"  /  ours: {u.key}  {u.decl}" if u.key != o.key else
                                                     f"  /  ours: {u.decl}"))
            if set(od) - set(ud):
                res.extend(wrap("only in the original: " + o.text(set(od) - set(ud))))
            if set(ud) - set(od):
                res.extend(wrap("only in ours: " + u.text(set(ud) - set(od))))
            vals = [n for n in od if n in ud and od[n] != ud[n]]
            if vals:
                res.extend(wrap("values: " + " ".join(f"{n}={od[n]}/ours:{ud[n]}" for n in vals)))
            if not vals and set(od) == set(ud):
                if o.items != u.items:
                    res.append("      same enumerators in another order")
                elif o.scope != u.scope:
                    res.append(f"      same enumerators; the original declares it in {o.scope or 'the file scope'}, "
                               f"ours in {u.scope or 'the file scope'}")
                else:
                    res.append("      same enumerators under another name")
        return res

    lines.append(f"  enums: {len(oe)} in the original, {len(ue)} in ours, {len(shared)} the same")
    section("only in the original", enum_lines(only_o, oe))
    section("only in ours", enum_lines(only_u, ue))
    section("differ", differ_lines(differ))
    if args.all:
        section("shared", [f"    {k}  {oe[k].decl}" for k in sorted(shared)])
    counts[0] += len(only_o)
    counts[1] += len(only_u)
    counts[2] += len(differ)

    for title, o, u in (("constants", oc, uc), ("local constants", ol, ul)):
        if title == "local constants" and args.locals == "none":
            continue
        so = sorted(k for k in o if k not in u)
        su = sorted(k for k in u if k not in o)
        dv = sorted(k for k in o if k in u and o[k].values != u[k].values)
        same = sorted(k for k in o if k in u and o[k].values == u[k].values)
        lines.append(f"  {title}: {len(o)} in the original, {len(u)} in ours, {len(same)} the same")
        def note(k, types, side):
            if title != "local constants" or k not in types:
                return ""
            return f"  ({side} has it as `{types[k]}` with no constant value)"

        section("only in the original", [f"    {k}: {o[k].text()}  {o[k].decl}{note(k, utypes, 'ours')}" for k in so])
        section("only in ours", [f"    {k}: {u[k].text()}  {u[k].decl}{note(k, otypes, 'the original')}"
                                 for k in su])
        section("differ", [f"    {k}: {o[k].text()} / ours {u[k].text()}  {o[k].decl}" for k in dv])
        if args.all:
            section("shared", [f"    {k}: {o[k].text()}" for k in same])
        counts[0] += len(so)
        counts[1] += len(su)
        counts[2] += len(dv)
    out.extend(lines)
    return counts


def main():
    ap = argparse.ArgumentParser(description=(__doc__ or "").split("\n\n")[0],
                                 epilog="See the module docstring (or docs/workflow.md#naming) for how to read it.")
    ap.add_argument("binary", help="lib/armeabi-v7a/libGTASA.so or lib/arm64-v8a/libGTASA.so")
    ap.add_argument("objects", nargs="+", help="our objects (build/cc/... or build/arm64/cc/...)")
    ap.add_argument("--all", action="store_true", help="also list the enums and constants both have")
    ap.add_argument("--brief", action="store_true", help="one line per object with the counts")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--no-locals", dest="locals", action="store_const", const="none",
                   help="leave out function-scope constants")
    g.add_argument("--all-locals", dest="locals", action="store_const", const="all",
                   help="every local with a constant value, not just const ones")
    ap.set_defaults(locals="const")
    args = ap.parse_args()

    orig = Original(args.binary)
    for obj in args.objects:
        ours = Unit(dump(obj))
        if ours.cu is None:
            print(f"== {obj}: no DWARF llvm-dwarfdump can read (pass build/cc's objects, not build/obj's or pieces)")
            continue
        if re.match(r"[A-Za-z]:[/\\]Projects", string(ours.cu.attrs.get("name"))):
            print(f"== {obj}: carries the original's DWARF (a grafted object or a piece): compare build/cc's")
            continue
        src = source_of(obj, ours)
        off, ounit = orig.unit(src) if src else (None, None)
        if ounit is None or ounit.cu is None:
            print(f"== {obj}: no compile unit for {src} in {args.binary}")
            continue
        out = []
        counts = compare(ounit, ours, args, out)
        if args.brief:
            print(f"{src}: {counts[0]} only in the original, {counts[1]} only in ours, {counts[2]} differ")
            continue
        print(f"== {src} ({obj}; the original's unit at {off:#x})")
        print("\n".join(out))


if __name__ == "__main__":
    main()
