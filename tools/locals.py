#!/usr/bin/env python3
"""Print an original function's parameters and locals from the DWARF, with their types, lines and blocks.

    python tools/locals.py lib/armeabi-v7a/libGTASA.so MANGLED_NAME... [--dwarf-order]

The original's DWARF keeps every function's parameters and local variables (`DW_TAG_formal_parameter`,
`DW_TAG_variable`) with the line each was declared on, nested in `DW_TAG_lexical_block`s: the names, the
declarations and the block structure of the source. Each variable's type is printed too (qualifiers such as
`volatile` change the code). Inlined calls are shown by name with their call line and code ranges, and their own
parameters and locals under them.

A function that was also inlined somewhere (and every inlined call) keeps its names, types and declaration lines
on an abstract DIE (`DW_AT_abstract_origin`); the concrete copy only lists the variables that got a location.
This follows the origins, so every local is printed with its declaration line, and the ones the concrete copy
doesn't list at all are marked `[abstract only]` (optimised out; `[no location]` when it lists them without
one). `DW_AT_const_value` locals print as `= const V`.

The DWARF's listing order of a scope's locals is the order of their first DBG_VALUE, not the declaration order.
Locals are printed sorted by declaration line (the order to declare them in); `#N` is each one's position in the
DWARF's listing. `--dwarf-order` keeps the listing order instead.
"""
import argparse
import re
import subprocess
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elfmodel  # noqa: E402

DIE = re.compile(r"^(0x[0-9a-f]+):(\s+)(DW_TAG_\w+|NULL)")
ATTR = re.compile(r"^\s+(DW_AT_\w+)\s+\((.*)$")
VARS = ("formal_parameter", "variable")


class Die:
    def __init__(self, off, depth, tag):
        self.off, self.depth, self.tag = off, depth, tag
        self.attrs, self.children, self.parent = {}, [], None

    def ref(self, attr):
        m = re.match(r"(0x[0-9a-f]+)", self.attrs.get(attr, ""))
        return int(m.group(1), 16) if m else None


def parse(text, dies):
    """Add the DIEs of an `llvm-dwarfdump --debug-info=OFF -c` dump to `dies` (offset -> Die), with their tree."""
    stack, cur, attr = [], None, None
    for line in text.splitlines():
        m = DIE.match(line)
        if m:
            depth = len(m.group(2)) // 2
            while stack and stack[-1].depth >= depth:
                stack.pop()
            attr = None
            if m.group(3) == "NULL":
                cur = None
                continue
            cur = Die(int(m.group(1), 16), depth, m.group(3)[7:])
            if stack:
                cur.parent = stack[-1]
                stack[-1].children.append(cur)
            dies.setdefault(cur.off, cur)
            stack.append(cur)
            continue
        a = ATTR.match(line)
        if cur is not None and a:
            attr = a.group(1)[6:]
            cur.attrs[attr] = a.group(2)
        elif cur is not None and attr and line.strip():
            cur.attrs[attr] += "\n" + line.strip()  # location lists and ranges continue on the next lines
    return dies


class Dwarf:
    def __init__(self, binary):
        self.binary, self.dies, self.starts = binary, {}, {}  # starts: CU offset -> {start address: subprogram}

    def dump(self, off):
        return subprocess.run(["llvm-dwarfdump", f"--debug-info={off:#x}", "-c", self.binary], capture_output=True,
                              text=True).stdout

    def get(self, off):
        if off is not None and off not in self.dies:
            parse(self.dump(off), self.dies)  # a reference outside the unit dumped first (rare)
        return self.dies.get(off)

    def lookup_dump(self, address):
        return subprocess.run(["llvm-dwarfdump", f"--lookup={address:#x}", self.binary], capture_output=True,
                              text=True).stdout

    def lookup(self, address):
        """The concrete subprogram DIE for an address (its whole compile unit is parsed).

        `llvm-dwarfdump --lookup` prints the innermost subprogram *or inlined call* covering the address: for a
        function whose first instruction comes from an inlined call it prints that `DW_TAG_inlined_subroutine`
        and not the function. So the function is the compile unit's subprogram starting at the address, or
        failing that the subprogram enclosing the DIE it printed."""
        out = self.lookup_dump(address)
        cu = re.search(r"^(0x[0-9a-f]+): DW_TAG_compile_unit", out, re.M)
        sub = re.search(r"^(0x[0-9a-f]+):\s+DW_TAG_(?:subprogram|inlined_subroutine)", out, re.M)
        if not cu or not sub:
            return None
        cu = int(cu.group(1), 16)
        if cu not in self.dies:
            parse(self.dump(cu), self.dies)
        if cu not in self.starts:
            self.starts[cu] = starts = {}
            stack = [self.dies[cu]]
            while stack:
                die = stack.pop()
                if die.tag == "subprogram":
                    for lo in self.lows(die):
                        starts.setdefault(lo, die)
                stack.extend(c for c in die.children if c.tag in ("subprogram", "namespace", "class_type",
                                                                    "structure_type", "union_type"))
        die = self.starts[cu].get(address)
        if die is not None:
            return die
        die = self.get(int(sub.group(1), 16))
        while die is not None and die.tag != "subprogram":
            die = die.parent
        return die

    @staticmethod
    def lows(die):
        """A concrete subprogram's start addresses (`DW_AT_low_pc`, or each of its `DW_AT_ranges`)."""
        if "low_pc" in die.attrs:
            return [int(first_line(die.attrs["low_pc"]), 16)]
        return [int(a, 16) for a in re.findall(r"\[(0x[0-9a-f]+), 0x[0-9a-f]+\)", die.attrs.get("ranges", ""))]

    def origin(self, die):
        """The abstract DIE a concrete one stands for, or None."""
        return self.get(die.ref("abstract_origin"))

    def attr(self, die, name):
        """An attribute, from the DIE or (failing that) along its abstract origin and specification chain."""
        seen = set()
        while die is not None and die.off not in seen:
            seen.add(die.off)
            if name in die.attrs:
                return die.attrs[name]
            die = self.get(die.ref("abstract_origin")) or self.get(die.ref("specification"))
        return None

    def name(self, die):
        for a in ("linkage_name", "name"):
            v = self.attr(die, a)
            if v:
                m = re.search(r'"(.*)"', v)
                return m.group(1) if m else v
        return ""


def first_line(v):
    return (v or "").split("\n")[0].rstrip(")").strip()


def type_name(v):
    m = re.search(r'"(.*)"', v or "")
    return m.group(1) if m else ""


def rel_ranges(die, start):
    """`+lo..+hi` for a block or inlined call, relative to the function's start."""
    if "low_pc" in die.attrs and "high_pc" in die.attrs:
        lo, hi = int(first_line(die.attrs["low_pc"]), 16), int(first_line(die.attrs["high_pc"]), 16)
        return f"+{lo - start:#x}..+{hi - start:#x}"
    if "ranges" in die.attrs:
        rs = re.findall(r"\[(0x[0-9a-f]+), (0x[0-9a-f]+)\)", die.attrs["ranges"])
        return " ".join(f"+{int(a, 16) - start:#x}..+{int(b, 16) - start:#x}" for a, b in rs)
    return ""


class Printer:
    """Prints one scope (the function or an inlined call) at a time. With an abstract DIE, the abstract tree is the
    skeleton (it has every declared variable and block); the concrete one adds locations, the listing order, code
    ranges and the inlined calls, matched to the abstract blocks through its variables' origins."""

    def __init__(self, dwarf, start, dwarf_order):
        self.d, self.start, self.dwarf_order, self.out = dwarf, start, dwarf_order, []

    def line(self, die):
        v = first_line(self.d.attr(die, "decl_line"))
        return int(v) if v.isdigit() else None

    def low(self, die):
        """A block's or inlined call's first address (for ordering), or None."""
        r = re.findall(r"\[(0x[0-9a-f]+), (0x[0-9a-f]+)\)", die.attrs.get("ranges", ""))
        if r:
            return min(int(a, 16) for a, _ in r)
        return int(first_line(die.attrs["low_pc"]), 16) if "low_pc" in die.attrs else None

    def var(self, die, depth, concrete, rank):
        """One parameter or local: `die` names it, `concrete` is the concrete DIE listing it (or None)."""
        kind = "param" if die.tag == "formal_parameter" else "local"
        ty = type_name(self.d.attr(die, "type"))
        art = " (artificial)" if self.d.attr(die, "artificial") else ""
        notes = []
        const = self.d.attr(concrete or die, "const_value")
        if const is not None:
            notes.append(f"= const {first_line(const)}")
        elif concrete is None:
            notes.append("[abstract only]")
        elif "location" not in concrete.attrs:
            notes.append("[no location]")
        if rank is not None:
            notes.append(f"#{rank}")
        self.out.append(f"{self.line(die) or '?':>6}{'  ' * depth}{kind} {self.d.name(die) or '?'}"
                        + (f": {ty}" if ty else "") + art + (f"  {' '.join(notes)}" if notes else ""))

    def variables(self, dies, depth, info):
        """Parameters in their listing (signature) order, then the locals by declaration line.
        `info` maps a naming DIE's offset to (concrete DIE or None, rank or None)."""
        params = [v for v in dies if v.tag == "formal_parameter"]
        locs = [v for v in dies if v.tag == "variable"]
        if not self.dwarf_order:
            locs.sort(key=lambda v: (self.line(v) or 1 << 30, info[v.off][1] or 1 << 30))
        for v in params + locs:
            self.var(v, depth, *info[v.off])

    def scope(self, concrete, abstract, depth):
        if abstract is None:
            return self.plain(concrete, depth)
        # walk the concrete tree: which abstract variable each concrete one stands for, which abstract block
        # each concrete block is (the parent of its variables' origins), where inlined calls and blocks without
        # variables go
        info, ranges, extras = {}, {}, {}

        def walk(c, a):
            vs = [v for v in c.children if v.tag in VARS]
            locs = [v for v in vs if v.tag == "variable"]
            for v in vs:
                o = v.ref("abstract_origin")
                info[o if o is not None else v.off] = (v, locs.index(v) + 1 if v in locs else None)
            for ch in c.children:
                if ch.tag == "inlined_subroutine":
                    extras.setdefault(a.off, []).append(ch)
                elif ch.tag == "lexical_block":
                    b = self.block_origin(ch)
                    if b is None:
                        extras.setdefault(a.off, []).append(ch)
                    else:
                        ranges.setdefault(b.off, []).append(ch)
                        walk(ch, b)

        walk(concrete, abstract)
        self.abstract_block(abstract, depth, info, ranges, extras, top=True)

    def abstract_block(self, a, depth, info, ranges, extras, top=False):
        if not top:
            span = " ".join(rel_ranges(c, self.start) for c in ranges.get(a.off, [])) or "[no code: abstract only]"
            self.out.append(f"{'':6}{'  ' * depth}{{  {span}")
        inner = depth if top else depth + 1
        vs = [v for v in a.children if v.tag in VARS]
        for v in vs:
            info.setdefault(v.off, (None, None))
        self.variables(vs, inner, info)
        items = [("a", b) for b in a.children if b.tag == "lexical_block"] + [("c", c) for c in extras.get(a.off, [])]

        def where(item):
            k, d = item
            lows = [self.low(c) for c in ranges.get(d.off, [])] if k == "a" else [self.low(d)]
            lows = [x for x in lows if x is not None]
            return min(lows) if lows else 1 << 40

        for k, d in sorted(items, key=where):
            if k == "a":
                self.abstract_block(d, inner, info, ranges, extras)
            elif d.tag == "inlined_subroutine":
                self.inlined(d, inner)
            else:
                self.block(d, inner)
        if not top:
            self.out.append(f"{'':6}{'  ' * depth}}}")

    def plain(self, c, depth):
        """A scope with no abstract DIE: the concrete tree names everything itself. Its blocks and inlined calls
        go in address order: the DWARF lists a scope's inlined calls after its blocks (an inlined call at the
        top of a function comes after the block that holds the rest of it)."""
        vs = [v for v in c.children if v.tag in VARS]
        locs = [v for v in vs if v.tag == "variable"]
        self.variables(vs, depth, {v.off: (v, locs.index(v) + 1 if v in locs else None) for v in vs})
        scopes = [ch for ch in c.children if ch.tag in ("inlined_subroutine", "lexical_block")]
        for ch in sorted(scopes, key=lambda ch: 1 << 40 if self.low(ch) is None else self.low(ch)):
            if ch.tag == "inlined_subroutine":
                self.inlined(ch, depth)
            else:
                self.block(ch, depth)

    def block_origin(self, c):
        """The abstract block a concrete one stands for: the parent of its variables' (or nested blocks')
        origins. None for a block without variables (it only holds inlined calls)."""
        o = self.d.get(c.ref("abstract_origin"))
        if o is not None:
            return o
        for v in c.children:
            if v.tag in VARS:
                o = self.d.get(v.ref("abstract_origin"))
                if o is not None and o.parent is not None:
                    return o.parent
        return None

    def block(self, c, depth):
        self.out.append(f"{'':6}{'  ' * depth}{{  {rel_ranges(c, self.start)}")
        self.plain(c, depth + 1)
        self.out.append(f"{'':6}{'  ' * depth}}}")

    def inlined(self, c, depth):
        call = first_line(c.attrs.get("call_line"))
        self.out.append(f"{call or '?':>6}{'  ' * depth}inlined {self.d.name(c)}  ({rel_ranges(c, self.start)})")
        self.scope(c, self.d.origin(c), depth + 1)


def describe(dwarf, die, start, dwarf_order):
    p = Printer(dwarf, start, dwarf_order)
    abstract = dwarf.origin(die)
    f = first_line(dwarf.attr(die, "decl_file")).strip('"').replace("\\", "/").split("/")[-1]
    p.out.append(f"{first_line(dwarf.attr(die, 'decl_line')):>6}  function ({f}"
                 + ("; names and lines from its abstract DIE)" if abstract else ")"))
    p.scope(die, abstract, 2)
    return "\n".join(p.out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("names", nargs="+")
    ap.add_argument("--dwarf-order", action="store_true", help="keep the DWARF's listing order of the locals")
    args = ap.parse_args()
    m = elfmodel.load(args.binary)
    addr = {s.name: s.value & ~1 for s in m.symtab if s.type == "FUNC" and s.size}
    dwarf = Dwarf(args.binary)
    for n in args.names:
        if n not in addr:
            print(f"{n}: not in the symbol table")
            continue
        die = dwarf.lookup(addr[n])
        print(f"== {n}")
        if die is None:
            print("  (no DWARF)")
            continue
        print("  line  (locals by declaration line; #N: position in the DWARF's listing, which isn't the "
              "declaration order)" if not args.dwarf_order else "  line  (locals in the DWARF's listing order)")
        print(describe(dwarf, die, addr[n], args.dwarf_order))


if __name__ == "__main__":
    sys.exit(main())
