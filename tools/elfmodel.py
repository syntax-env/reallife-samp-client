#!/usr/bin/env python3
"""A model of the original libGTASA.so for splitting it into its original objects and relinking it.

    python tools/elfmodel.py lib/armeabi-v7a/libGTASA.so      # prints a summary

Built from readelf/llvm-dwarfdump output and config/units.csv, and cached in build/.cache. Holds:

- sections, the dynamic symbol table (in order), .symtab with each object's local symbols, dynamic relocations;
- owner(address): which original object an address belongs to. Code comes from units.csv; data from the variables
  each compile unit defines (DWARF) and each object's local symbols, filling the gaps between known addresses;
- the code's ARM/Thumb/data layout from the mapping symbols, and the calls each object makes through the PLT.

The arm64 binary (lib/arm64-v8a) loads too, with config/units-arm64.csv's code ranges: sections, symbols, its RELA
relocations (`.rela.dyn`, `.rela.plt`), the A64/data layout (`$x`/`$d`), the PLT and calls, for the per-function
tools (armdis.py's users, locals.py, the static initializer lookup). Data ownership past the DWARF's variables and
local symbols (`_refine_data_ownership`) and the GOT and PC-relative reference scans are armv7's (Thumb) only;
tools/split64.py models the arm64 split.
"""
import bisect
import collections
import csv
import os
import pickle
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import units as units_mod  # noqa: E402


def run(*cmd):
    return subprocess.run(cmd, check=True, capture_output=True, text=True, errors="replace").stdout


class Section:
    __slots__ = ("index", "name", "type", "addr", "offset", "size", "flags")

    def __init__(self, index, name, type_, addr, offset, size, flags):
        self.index, self.name, self.type, self.addr, self.offset, self.size, self.flags = \
            index, name, type_, addr, offset, size, flags

    @property
    def end(self):
        return self.addr + self.size

    def __repr__(self):
        return f"<{self.name} {self.addr:#x}-{self.end:#x}>"


class Symbol:
    __slots__ = ("name", "value", "size", "type", "bind", "vis", "shndx", "version", "obj")

    def __init__(self, name, value, size, type_, bind, vis, shndx, version=None, obj=None):
        self.name, self.value, self.size, self.type, self.bind, self.vis, self.shndx, self.version, self.obj = \
            name, value, size, type_, bind, vis, shndx, version, obj

    @property
    def addr(self):
        return self.value & ~1 if self.type == "FUNC" else self.value

    def __repr__(self):
        return f"<{self.name} {self.value:#x} {self.type} {self.bind}>"


def parse_symbols(text, table):
    """Symbols of one table ('.dynsym' or '.symtab') from readelf -s -W output, in order. For .symtab, local
    symbols get obj = index of the FILE symbol before them."""
    out, inside, obj = [], False, None
    for line in text.splitlines():
        if line.startswith("Symbol table"):
            inside = f"'{table}'" in line
            continue
        if not inside:
            continue
        f = line.split(None, 7)
        if len(f) < 7 or not f[0].endswith(":") or not f[0][:-1].isdigit():
            continue
        name = f[7] if len(f) > 7 else ""
        version = None
        if table == ".dynsym" and "@" in name:
            name, _, version = name.partition("@")
            version = version.lstrip("@")
        shndx = int(f[6]) if f[6].isdigit() else f[6]
        if f[3] == "FILE":
            obj = name
        s = Symbol(name, int(f[1], 16), int(f[2], 0) if f[2].startswith("0x") else int(f[2]), f[3], f[4], f[5],
                   shndx, version, obj if f[4] == "LOCAL" and table == ".symtab" else None)
        out.append(s)
    return out


def parse_relocs(text):
    """{section: [(offset, type, symbol name or None, symbol value)]} from readelf -r -W. For RELA (AArch64), the
    value is the symbol's plus the addend: a RELATIVE relocation's is its target."""
    out, sec = {}, None
    for line in text.splitlines():
        m = re.match(r"Relocation section '(\S+)'", line)
        if m:
            sec = m.group(1)
            out[sec] = []
            continue
        f = line.split()
        if sec and len(f) >= 3 and f[2].startswith("R_ARM"):
            name = f[4].split("@")[0] if len(f) > 4 else None
            value = int(f[3], 16) if len(f) > 3 else 0
            out[sec].append((int(f[0], 16), f[2], name, value))
        elif sec and len(f) >= 4 and f[2].startswith("R_AARCH64"):
            # offset info type addend | offset info type value name +|- addend
            if len(f) == 4:
                name, value = None, int(f[3], 16)
            else:
                name = f[4].split("@")[0]
                value = int(f[3], 16) + (int(f[6], 16) * (-1 if f[5] == "-" else 1) if len(f) > 6 else 0)
            out[sec].append((int(f[0], 16), f[2], name, value))
    return out


def is_arm64(binary):
    """Whether `binary` is an ELF64 file (the arm64 libGTASA.so)."""
    with open(binary, "rb") as f:
        return f.read(5)[4:] == b"\x02"


def default_units(binary):
    return "config/units-arm64.csv" if is_arm64(binary) else "config/units.csv"


class Model:
    def __init__(self, binary, units_csv=None):
        units_csv = units_csv or default_units(binary)
        self.binary = binary
        with open(binary, "rb") as f:
            self.data = f.read()
        self.sections = []
        for line in run("readelf", "-S", "-W", binary).splitlines():
            m = re.match(r"\s*\[\s*(\d+)\]\s+(\S+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\S+\s+(\S*)",
                         line)
            if m and m.group(2) != "NULL":
                self.sections.append(Section(int(m.group(1)), m.group(2), m.group(3), int(m.group(4), 16),
                                             int(m.group(5), 16), int(m.group(6), 16), m.group(7)))
        self.sec = {s.name: s for s in self.sections}
        syms = run("readelf", "-s", "-W", binary)
        self.dynsym = parse_symbols(syms, ".dynsym")
        self.symtab = parse_symbols(syms, ".symtab")
        self.relocs = parse_relocs(run("readelf", "-r", "-W", binary))
        with open(units_csv) as f:
            self.units = list(csv.DictReader(f))
        self.obj_index = {u["object"]: int(u["order"]) for u in self.units}
        self._ownership()
        self._code_layout()
        if self.arm64:
            self.refined = collections.Counter()  # see the module's docstring
        else:
            self._refine_data_ownership()

    @property
    def arm64(self):
        return self.data[4] == 2  # ELFCLASS64

    @property
    def dynrel(self):
        """The dynamic relocations' section: `.rel.dyn` (armv7) or `.rela.dyn` (arm64)."""
        return ".rela.dyn" if self.arm64 else ".rel.dyn"

    @property
    def ptr_size(self):
        return 8 if self.arm64 else 4

    # -- bytes -------------------------------------------------------------------------------------------------------

    def section_of(self, addr):
        for s in self.sections:
            if s.addr <= addr < s.end and "A" in s.flags:
                return s
        return None

    def read(self, addr, n):
        s = self.section_of(addr)
        if s is None or s.type == "NOBITS":
            return bytes(n)
        o = s.offset + addr - s.addr
        return self.data[o:o + n]

    def u32(self, addr):
        return int.from_bytes(self.read(addr, 4), "little")

    def u16(self, addr):
        return int.from_bytes(self.read(addr, 2), "little")

    def u64(self, addr):
        return int.from_bytes(self.read(addr, 8), "little")

    def ptr(self, addr):
        """The pointer-sized word at addr (4 bytes on armv7, 8 on arm64)."""
        return self.u64(addr) if self.arm64 else self.u32(addr)

    def static_initializer(self, names):
        """The static initializer (`_GLOBAL__sub_I_<file>`) of the original object that holds most of the functions
        `names` (by config/units.csv's code ranges), or None. Clang names it after the source file, so a copy of a
        unit compiled under another name (foo_v2.cpp) emits `_GLOBAL__sub_I_foo_v2.cpp` for the same function."""
        ranges = sorted((int(a, 16), int(b, 16), u["order"]) for u in self.units
                        for a, b in (r.split("-") for r in u["text_ranges"].split()))
        starts = [r[0] for r in ranges]

        def unit(a):
            i = bisect.bisect_right(starts, a) - 1
            return ranges[i][2] if i >= 0 and a < ranges[i][1] else None

        wanted = set(names)
        votes = collections.Counter(unit(s.addr) for s in self.symtab
                                    if s.type == "FUNC" and s.size and s.name in wanted)
        votes.pop(None, None)
        if not votes:
            return None
        o = votes.most_common(1)[0][0]
        sinits = {s.name for s in self.symtab if s.type == "FUNC" and s.size and s.name.startswith("_GLOBAL__sub_I_")
                  and unit(s.addr) == o}
        return sinits.pop() if len(sinits) == 1 else None

    # -- ownership ---------------------------------------------------------------------------------------------------

    def _ownership(self):
        """Anchors (address, object order) per section; an address belongs to the object of the nearest anchor at or
        below it. Code anchors are the units' ranges; data anchors are variables and local symbols."""
        anchors = collections.defaultdict(list)
        text = self.sec[".text"]
        for u in self.units:
            for r in u["text_ranges"].split():
                a, _ = (int(x, 16) for x in r.split("-"))
                anchors[".text"].append((a, int(u["order"])))
        # local symbols, grouped by their FILE symbol
        for s in self.symtab:
            if s.obj is None or s.type in ("FILE", "SECTION") or not isinstance(s.shndx, int) or s.shndx == 0:
                continue
            sec = next((x for x in self.sections if x.index == s.shndx), None)
            if sec is None or sec.name == ".text" or "A" not in sec.flags:
                continue
            if s.name.startswith("$"):
                continue
            o = self.obj_index.get(s.obj)
            if o is not None:
                anchors[sec.name].append((s.addr, o))
        # variables from the DWARF, by compile unit
        cus = units_mod.compile_units(self.binary)
        by_source = {u["source"]: int(u["order"]) for u in self.units if u["source"]}
        for cu, addrs in zip(cus, units_mod.variable_addresses(self.binary)):
            src = units_mod.tree_path(cu["name"])
            o = by_source.get(src)
            if o is None:
                continue
            for a in addrs:
                sec = self.section_of(a)
                if sec is not None and sec.name != ".text":
                    anchors[sec.name].append((a, o))
        self.anchors = {}
        self.conflicts = collections.Counter()
        for name, lst in anchors.items():
            lst.sort()
            # an address claimed by two objects (shouldn't happen) keeps the first claim
            dedup = []
            for a, o in lst:
                if dedup and dedup[-1][0] == a:
                    if dedup[-1][1] != o:
                        self.conflicts[name] += 1
                    continue
                dedup.append((a, o))
            self.anchors[name] = ([a for a, _ in dedup], [o for _, o in dedup])

    def _add_anchor(self, sec, addr, obj):
        addrs, objs = self.anchors.setdefault(sec, ([], []))
        i = bisect.bisect_left(addrs, addr)
        if i < len(addrs) and addrs[i] == addr:
            return
        addrs.insert(i, addr)
        objs.insert(i, obj)

    def code_references(self):
        """{symbol: set of objects whose code calls it or addresses it through the GOT}."""
        refs = collections.defaultdict(set)
        plt = self.plt_symbols()
        func_at = {}
        for s in self.dynsym:
            if isinstance(s.shndx, int) and s.type == "FUNC":
                func_at.setdefault(s.addr, s.name)
        for a, t, _ in self.calls():
            n = plt.get(t) or func_at.get(t)
            if n:
                refs[n].add(self.owner(a))
        slots = _got_slots(self)
        for lit, slot, _, _ in got_refs(self):
            n = slots[slot][1]
            if n:
                refs[n].add(self.owner(lit))
        return refs

    def _refine_data_ownership(self):
        """Exported data symbols without an owner yet. A strong vtable belongs to the object that defines its class's
        virtual functions; anything else to the first object, between the neighbouring anchors (data is laid out in
        link order), whose code uses it: a weak (COMDAT) symbol is kept from the first object that has it."""
        refs = self.code_references()
        slot_targets = collections.defaultdict(list)
        for off, typ, name, value in self.relocs[".rel.dyn"]:
            slot_targets[off].append(name if name else self.u32(off))
        by_name = {s.name: s for s in self.dynsym if isinstance(s.shndx, int)}
        data = [s for s in self.dynsym if isinstance(s.shndx, int) and s.type == "OBJECT" and s.bind in ("GLOBAL", "WEAK")]
        data.sort(key=lambda s: s.value)

        def anchored(s):
            sec = self.section_of(s.addr)
            if sec is None or sec.name not in self.anchors:
                return sec, True
            addrs, _ = self.anchors[sec.name]
            i = bisect.bisect_left(addrs, s.addr)
            return sec, i < len(addrs) and addrs[i] == s.addr

        self.refined = collections.Counter()
        # data the code addresses PC-relatively is the code's object's own (statics, string tables, ...)
        own = collections.defaultdict(set)
        for lit, target, _ in pc_refs(self):
            sec = self.section_of(target)
            if sec is not None and sec.name in (".rodata", ".data.rel.ro", ".data", ".bss"):
                own[target].add(self.owner(lit))
        for target, objs in sorted(own.items()):
            if len(objs) != 1:
                continue
            o = next(iter(objs))
            sec = self.section_of(target).name
            addrs, owners = self.anchors.get(sec, ([], []))
            i = bisect.bisect_right(addrs, target)
            lo = owners[i - 1] if i > 0 else 0
            hi = owners[i] if i < len(owners) else len(self.units)
            if (i > 0 and addrs[i - 1] == target) or not lo <= o <= hi:
                continue  # already known, or would break link order
            self._add_anchor(sec, target, o)
            self.refined["code reference"] += 1
        for s in data:  # strong vtables first: they're good anchors
            sec, done = anchored(s)
            if done or sec is None or not s.name.startswith("_ZTV") or s.bind != "GLOBAL":
                continue
            # the class's own functions first: a derived class's vtable also points at inherited ones
            cls = s.name[4:]
            own = (f"_ZN{cls}", f"_ZNK{cls}")
            slots_in_order = [t for a in range(s.addr, s.addr + s.size, 4) for t in slot_targets.get(a, ())]
            slots_in_order.sort(key=lambda t: not (isinstance(t, str) and t.startswith(own)))
            for a in (None,):
                for t in slots_in_order:
                    f = by_name.get(t) if isinstance(t, str) else None
                    addr = f.addr if f is not None and f.bind == "GLOBAL" else (t & ~1 if isinstance(t, int) else None)
                    if addr and self.sec[".text"].addr <= addr < self.sec[".text"].end:
                        o = self.owner(addr)
                        addrs, owners = self.anchors[sec.name]
                        i = bisect.bisect_right(addrs, s.addr)
                        lo = owners[i - 1] if i > 0 else 0
                        hi = owners[i] if i < len(owners) else len(self.units)
                        if o is not None and lo <= o <= hi:  # the class's functions may be in another object
                            self._add_anchor(sec.name, s.addr, o)
                            self.refined["vtable"] += 1
                            break
                else:
                    continue
                break
        for s in data:
            sec, done = anchored(s)
            if done or sec is None:
                continue
            addrs, objs = self.anchors[sec.name]
            i = bisect.bisect_left(addrs, s.addr)
            lo = objs[i - 1] if i > 0 else 0
            hi = objs[i] if i < len(objs) else len(self.units)
            cands = sorted(o for o in refs.get(s.name, ()) if o is not None and lo <= o <= hi)
            self._add_anchor(sec.name, s.addr, cands[0] if cands else lo)
            self.refined["used" if cands else "previous"] += 1

    def owner(self, addr):
        """Order (index in units.csv) of the object an address belongs to, or None."""
        sec = self.section_of(addr)
        if sec is None or sec.name not in self.anchors:
            return None
        addrs, objs = self.anchors[sec.name]
        i = bisect.bisect_right(addrs, addr) - 1
        return objs[i] if i >= 0 else objs[0]

    # -- code --------------------------------------------------------------------------------------------------------

    def _code_layout(self):
        """Mapping symbols in .text: sorted [(address, 't'|'a'|'d')] ('x' for A64 code on arm64)."""
        text = self.sec[".text"]
        marks = sorted((s.value, s.name[1]) for s in self.symtab
                       if s.shndx == text.index and s.name[:2] in ("$t", "$a", "$d", "$x"))
        self.code_marks = marks
        self.mark_addrs = [a for a, _ in marks]

    def mode_at(self, addr):
        i = bisect.bisect_right(self.mark_addrs, addr) - 1
        return self.code_marks[i][1] if i >= 0 else "t"

    def code_runs(self):
        """[(start, end, mode)] over .text."""
        text = self.sec[".text"]
        out = []
        for (a, m), nxt in zip(self.code_marks, self.code_marks[1:] + [(text.end, None)]):
            if nxt[0] > a:
                out.append((a, nxt[0], m))
        return out

    def plt_symbols(self):
        """{PLT entry address: symbol}. bfd's ARM PLT is a 20-byte header, then per symbol (in .rel.plt order) an
        optional 4-byte Thumb stub ("bx pc; nop", for Thumb callers that can't BLX: tail calls) and a 12-byte ARM
        entry that loads the symbol's GOT slot. Both the stub and the ARM entry are mapped. bfd's AArch64 PLT is a
        32-byte header, then a 16-byte entry per symbol in .rela.plt order (adrp x16; ldr x17, [x16, #lo12]; add
        x16; br x17)."""
        if self.arm64:
            return self._plt_symbols64()
        plt = self.sec[".plt"]
        slot_sym = {off: name for off, _, name, _ in self.relocs[".rel.plt"]}
        out, a = {}, plt.addr + 20
        while a < plt.end:
            stub = None
            if self.u16(a) == 0x4778:  # bx pc
                stub, a = a, a + 4
            w = [self.u32(a + 4 * k) for k in range(3)]

            def rot(x):
                imm, r = x & 0xFF, ((x >> 8) & 0xF) * 2
                return ((imm >> r) | (imm << (32 - r))) & 0xFFFFFFFF
            got = (a + 8 + rot(w[0]) + rot(w[1]) + (w[2] & 0xFFF)) & 0xFFFFFFFF
            name = slot_sym.get(got)
            out[a] = name
            if stub is not None:
                out[stub] = name
            a += 12
        return out

    def _plt_symbols64(self):
        plt = self.sec[".plt"]
        out = {}
        for i, (slot, _, name, _) in enumerate(self.relocs[".rela.plt"]):
            a = plt.addr + 32 + 16 * i
            w0, w1 = self.u32(a), self.u32(a + 4)
            if w0 & 0x9F000000 != 0x90000000 or adrp_page(w0, a) + ((w1 >> 10) & 0xFFF) * 8 != slot:
                raise ValueError(f"PLT entry {a:#x} doesn't load {name}'s slot {slot:#x}")
            out[a] = name
        return out

    def calls(self):
        """[(address of the call, target, kind)] for every BL/BLX in Thumb code and BL in ARM code (BL and B in A64
        code, kinds "bl" and "b": a B that leaves its function is a tail call)."""
        out = []
        for start, end, mode in self.code_runs():
            if mode == "x":
                for a in range(start, end - 3, 4):
                    w = self.u32(a)
                    if w & 0x7C000000 == 0x14000000:  # b, bl imm26
                        out.append((a, branch26(w, a), "bl" if w >> 31 else "b"))
                continue
            if mode == "t":
                a = start
                while a + 2 <= end:
                    hw1 = self.u16(a)
                    if hw1 >> 11 in (0x1D, 0x1E, 0x1F) and a + 4 <= end:
                        hw2 = self.u16(a + 2)
                        if hw1 >> 11 == 0x1E and (hw2 & 0xC000 == 0xC000 or hw2 & 0xD000 == 0x9000):
                            s = (hw1 >> 10) & 1
                            imm10 = hw1 & 0x3FF
                            j1, j2 = (hw2 >> 13) & 1, (hw2 >> 11) & 1
                            i1, i2 = 1 - (j1 ^ s), 1 - (j2 ^ s)
                            imm11 = hw2 & 0x7FF
                            off = (s << 24) | (i1 << 23) | (i2 << 22) | (imm10 << 12) | (imm11 << 1)
                            if s:
                                off -= 1 << 25
                            kind = "b.w" if hw2 & 0xC000 == 0x8000 else "bl" if hw2 & 0x1000 else "blx"
                            target = (a + 4 + off) & ~3 if kind == "blx" else a + 4 + off
                            out.append((a, target, kind))
                        a += 4
                    else:
                        a += 2
            elif mode == "a":
                for a in range(start, end - 3, 4):
                    w = self.u32(a)
                    if (w >> 24) & 0x0F == 0x0B and w >> 28 != 0xF:  # BL<cond>
                        off = (w & 0xFFFFFF) << 2
                        if off & 0x2000000:
                            off -= 1 << 26
                        out.append((a, a + 8 + off, "bl"))
                    elif w >> 25 == 0x7D:  # BLX imm
                        off = ((w & 0xFFFFFF) << 2) | (((w >> 24) & 1) << 1)
                        if off & 0x2000000:
                            off -= 1 << 26
                        out.append((a, a + 8 + off, "blx"))
        return out


def adrp_page(w, a):
    """The page an A64 ADRP word `w` at address `a` addresses."""
    imm = ((w >> 29) & 3) | (((w >> 5) & 0x7FFFF) << 2)
    if imm & (1 << 20):
        imm -= 1 << 21
    return ((a & ~0xFFF) + (imm << 12)) & 0xFFFFFFFFFFFFFFFF


def branch26(w, a):
    """The target of an A64 B/BL word `w` at address `a`."""
    off = w & 0x3FFFFFF
    return a + 4 * (off - (1 << 26) if off & (1 << 25) else off)


def _got_slots(m):
    """{GOT slot address: (relocation type, symbol or None)}."""
    got = m.sec[".got"]
    return {off: (typ, name) for off, typ, name, _ in m.relocs[m.dynrel] if got.addr <= off < got.end}


def pc_refs(m):
    """[(literal address, target, add pc address)] for every ldr rX, [pc, #imm] ... add rX, pc pair: the code's
    PC-relative references (GOT slots, and the object's own data)."""
    out = []
    for start, end, mode in m.code_runs():
        if mode != "t":
            continue
        regs = {}
        a = start
        while a + 2 <= end:
            hw = m.u16(a)
            size = 4 if hw >> 11 in (0x1D, 0x1E, 0x1F) else 2
            if hw & 0xF800 == 0x4800:  # ldr rt, [pc, #imm8*4]
                regs[(hw >> 8) & 7] = ((a + 4) & ~3) + (hw & 0xFF) * 4
            elif size == 4 and hw in (0xF8DF, 0xF85F) and a + 4 <= end:  # ldr.w rt, [pc, #+-imm12]
                hw2 = m.u16(a + 2)
                imm = hw2 & 0xFFF
                regs[hw2 >> 12] = ((a + 4) & ~3) + (imm if hw == 0xF8DF else -imm)
            elif hw & 0xFF78 == 0x4478:  # add rd, pc
                rd = (hw & 7) | ((hw >> 4) & 8)
                lit = regs.pop(rd, None)
                if lit is not None:
                    out.append((lit, (m.u32(lit) + a + 4) & 0xFFFFFFFF, a))
            a += size
    return out


def got_refs(m):
    """[(literal address, slot, literal value, add pc address)] for each PC-relative literal that addresses a GOT
    slot. Thumb pattern: ldr rX, [pc, #imm] (the literal) ... add rX, pc; the literal holds slot - (add + 4)."""
    slots = _got_slots(m)
    out = []
    for start, end, mode in m.code_runs():
        if mode != "t":
            continue
        regs = {}
        a = start
        while a + 2 <= end:
            hw = m.u16(a)
            size = 4 if hw >> 11 in (0x1D, 0x1E, 0x1F) else 2
            if hw & 0xF800 == 0x4800:  # ldr rt, [pc, #imm8*4]
                lit = ((a + 4) & ~3) + (hw & 0xFF) * 4
                regs[(hw >> 8) & 7] = lit
            elif size == 4 and hw in (0xF8DF, 0xF85F) and a + 4 <= end:  # ldr.w rt, [pc, #+-imm12]
                hw2 = m.u16(a + 2)
                imm = hw2 & 0xFFF
                lit = ((a + 4) & ~3) + (imm if hw == 0xF8DF else -imm)
                regs[hw2 >> 12] = lit
            elif hw & 0xFF78 == 0x4478:  # add rd, pc
                rd = (hw & 7) | ((hw >> 4) & 8)
                lit = regs.pop(rd, None)
                if lit is not None:
                    v = m.u32(lit)
                    slot = (v + a + 4) & 0xFFFFFFFF
                    if slot in slots:
                        out.append((lit, slot, v, a))
            a += size
    return out


def load(binary, units_csv=None):
    units_csv = units_csv or default_units(binary)
    st = os.stat(binary)
    us = os.stat(units_csv)
    arch = "arm64-" if is_arm64(binary) else ""  # armv7's name is unchanged, so its existing caches still load
    cache = os.path.join("build", ".cache", f"elfmodel-{arch}{os.path.basename(binary)}-{st.st_size}-"
                                            f"{int(st.st_mtime)}-{int(us.st_mtime)}.pickle")
    try:
        with open(cache, "rb") as f:
            return pickle.load(f)
    except (OSError, pickle.PickleError, EOFError):
        pass
    m = Model(binary, units_csv)
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    with open(cache, "wb") as f:
        pickle.dump(m, f, protocol=pickle.HIGHEST_PROTOCOL)
    return m


if __name__ == "__main__":
    import elfmodel  # so the cache pickles elfmodel.Model, not __main__.Model
    m = elfmodel.load(sys.argv[1])
    plt = m.plt_symbols()
    print(f"{len(m.sections)} sections, {len(m.dynsym)} dynamic symbols, {len(m.symtab)} symbols")
    for name, (addrs, _) in sorted(m.anchors.items()):
        print(f"  {name}: {len(addrs)} ownership anchors, {m.conflicts[name]} conflicts")
    print("  data symbols placed:", dict(m.refined))
    calls = m.calls()
    refs = elfmodel.got_refs(m)
    slots = elfmodel._got_slots(m)
    print(f"{len(refs)} GOT references from code, to {len({r[1] for r in refs})} of {len(slots)} slots")
    via_plt = sum(1 for _, t, _ in calls if t in plt)
    print(f"{len(calls)} calls, {via_plt} through the PLT ({len(set(plt[t] for _, t, _ in calls if t in plt))} symbols)")
