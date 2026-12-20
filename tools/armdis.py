#!/usr/bin/env python3
"""Disassemble one function, of the original or of one of our objects, with what each instruction refers to.

A library for tools/anno.py, tools/idiff.py and tools/switchcases.py. Both sides give a list of `Item`s: Thumb
instructions, and the words of the literal pools between them (from the `$t`/`$d` mapping symbols, so data isn't
decoded as code). Each item can carry a note:

- the original (`original(binary, name)`): PC-relative literals (`ldr rX, [pc]` ... `add rX, pc`) resolved to the
  GOT slot's symbol, a symbol or a string; `bl`/`blx`/tail-call targets resolved through the PLT; float constants
  loaded with `vldr`; strings and constants addressed with `adr`. Uses tools/elfmodel.py's cached model.
- our object (`ours(path, name)`): the relocation at each instruction or literal word (the symbol it names), and
  `vldr` constants from the function's own pool.

Given the arm64 library (lib/arm64-v8a) or an AArch64 object, both sides decode A64 instead (`$x`/`$d` mapping
symbols; items are `Item64`s): the original's `adrp` + `add`/`ldr`/`str` pairs are resolved to what they address
(`-> GOT->CWorld::Players`, a symbol, a string, a float constant `= 1.5`), `bl`/`b` targets through the PLT, and ld's
Cortex-A53 erratum 843419 veneers undone (the instruction put back, as tools/funcdiff.py does). Ours carry their
relocations (`symbol+addend`), constants loaded from the object's own pools, and the local function a call without
a relocation lands in. Instructions whose immediates the linker fills in (`adrp`, the `:lo12:` half, relocated ones)
are marked `pcrel`, so tools/idiff.py ignores those immediates when aligning.
"""
import bisect
import os
import re
import struct
import sys

from capstone import CS_ARCH_ARM, CS_ARCH_ARM64, CS_MODE_ARM, CS_MODE_THUMB, Cs
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection
from elftools.elf.sections import SymbolTableSection

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elfmodel  # noqa: E402

_cs = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
_cs64 = Cs(CS_ARCH_ARM64, CS_MODE_ARM)

BRANCH = re.compile(r"^(b|bl|blx|b\.w|cbn?z|b(eq|ne|hs|lo|hi|ls|ge|lt|gt|le|mi|pl|vs|vc|cs|cc)(\.w)?)$")
PCLDR = re.compile(r"^(r\d+|sb|sl|fp|ip|lr), \[pc, #(-?0x[0-9a-f]+|-?\d+)\]$")
VLDR = re.compile(r"^([sd]\d+), \[pc, #(-?0x[0-9a-f]+|-?\d+)\]$")
ADDPC = re.compile(r"^(r\d+|sb|sl|fp|ip), pc$")
ADR = re.compile(r"^(r\d+|sb|sl|fp|ip|lr), (?:pc, )?#(0x[0-9a-f]+|\d+)$")
# A64
BRANCH64 = re.compile(r"^(b|bl|b\.(eq|ne|hs|lo|hi|ls|ge|lt|gt|le|mi|pl|vs|vc|cs|cc|al|nv)|cbn?z|tbn?z)$")
A64_PAGE = re.compile(r"^([xwsdq]\d+), #(0x[0-9a-f]+|\d+)$")  # adrp/adr xd, #target; ldr xd, #literal
A64_ADD = re.compile(r"^([xw]\d+), (x\d+), #(0x[0-9a-f]+|\d+)$")  # add xd, xn, #lo12
A64_MEM = re.compile(r"^([xwbhsdq]\d+|[xw]zr), \[(x\d+)(?:, #(0x[0-9a-f]+|\d+))?\]$")  # ldr/str rt, [xn, #lo12]
A64_NODEST = ("st", "cmp", "cmn", "tst", "prfm", "ret", "br", "nop")  # instructions that write no register


class Item:
    """One instruction (`mnemonic`, `op_str`) or one literal word (`mnemonic == '.word'`), at `offset` from the
    function's start (`addr` is its address in the original, or in the object's section). `pcrel`: an immediate
    the linker fills in (A64 only; Thumb's PC-relative operands are recognised by their form)."""
    __slots__ = ("offset", "addr", "size", "mnemonic", "op_str", "note", "target", "pcrel")

    def __init__(self, offset, addr, size, mnemonic, op_str, note="", target=None):
        self.offset, self.addr, self.size, self.mnemonic, self.op_str, self.note, self.target = \
            offset, addr, size, mnemonic, op_str, note, target
        self.pcrel = False

    @property
    def text(self):
        return f"{self.mnemonic} {self.op_str}".strip()

    def is_branch(self):
        return bool(BRANCH.match(self.mnemonic))


class Item64(Item):
    """An A64 instruction or data word."""
    __slots__ = ()

    def is_branch(self):
        return bool(BRANCH64.match(self.mnemonic))


def _decode(code, base, layout):
    """Items for `code` at address `base`; `layout` is [(start, end, 't'|'a'|'d'|'x')] in addresses."""
    out = []
    a64 = any(k == "x" for _, _, k in layout)
    for s0, s1, kind in layout:
        if s1 <= s0:
            continue
        chunk = code[s0 - base:s1 - base]
        if kind == "d":
            for w in range(0, len(chunk), 4):
                b = chunk[w:w + 4]
                v = int.from_bytes(b, "little")
                out.append((Item64 if a64 else Item)(s0 + w - base, s0 + w, len(b), ".word", f"{v:#x}"))
            continue
        if kind == "x":
            pos = 0
            while pos < len(chunk):
                for i in _cs64.disasm(chunk[pos:], s0 + pos):
                    out.append(Item64(i.address - base, i.address, i.size, i.mnemonic, i.op_str))
                    pos = i.address - s0 + i.size
                if pos < len(chunk):  # a word capstone can't decode
                    out.append(Item64(s0 + pos - base, s0 + pos, 4, ".word",
                                      f"{int.from_bytes(chunk[pos:pos + 4], 'little'):#x}"))
                    pos += 4
            continue
        pos = 0
        while pos < len(chunk):
            for i in _cs.disasm(chunk[pos:], s0 + pos):
                out.append(Item(i.address - base, i.address, i.size, i.mnemonic, i.op_str))
                pos = i.address - s0 + i.size
            if pos < len(chunk):  # a halfword capstone can't decode: show it and carry on
                out.append(Item(s0 + pos - base, s0 + pos, 2, ".short",
                                f"{int.from_bytes(chunk[pos:pos + 2], 'little'):#x}"))
                pos += 2
    for it in out:
        if it.is_branch():
            m = re.search(r"#(-?0x[0-9a-f]+)$", it.op_str)
            if m:
                it.target = int(m.group(1), 16)
    return out


def _layout(start, end, marks, default="t"):
    """Split [start, end) by mapping symbols `marks` ([(addr, kind)], sorted)."""
    addrs = [a for a, _ in marks]
    i = bisect.bisect_right(addrs, start) - 1
    kind = marks[i][1] if i >= 0 else default
    segs, pos = [], start
    for a, k in marks[i + 1:]:
        if a >= end:
            break
        if a > pos:
            segs.append((pos, a, kind))
        pos, kind = max(pos, a), k
    segs.append((pos, end, kind))
    return segs


def _printable(b):
    s = b.split(b"\0")[0]
    return s.decode() if s and all(32 <= c < 127 or c in (9, 10) for c in s) else None


class Original:
    """The linked library, through tools/elfmodel.py's cached model."""

    def __init__(self, binary):
        self.m = elfmodel.load(binary)
        syms = [(s.addr, s.size, s.name) for s in self.m.symtab
                if s.type in ("FUNC", "OBJECT") and s.name and s.shndx not in ("UND", "ABS")]
        syms.sort()
        self.syms, self.starts = syms, [s[0] for s in syms]
        self.funcs = {}
        for s in self.m.symtab:
            if s.type == "FUNC" and s.size and s.name not in self.funcs:
                self.funcs[s.name] = (s.addr, s.size)
        got = self.m.sec[".got"]
        self.got = {off: name for off, _, name, _ in self.m.relocs.get(self.m.dynrel, []) if got.addr <= off < got.end}
        self.plt = self.m.plt_symbols()
        self.fixes = {}
        if self.m.arm64:
            import funcdiff
            self.got_value = {off: v for off, _, _, v in self.m.relocs.get(".rela.dyn", [])
                              if got.addr <= off < got.end}
            self.fixes = funcdiff.a64_erratum_fixes([s.value for s in self.m.symtab
                                                     if s.name.startswith(funcdiff.A64_VENEER)], self.m.u32)

    def symat(self, a):
        i = bisect.bisect_right(self.starts, a) - 1
        if i >= 0 and self.syms[i][0] <= a < self.syms[i][0] + max(self.syms[i][1], 1):
            off = a - self.syms[i][0]
            return self.syms[i][2] + (f"+{off:#x}" if off else "")
        return None

    def describe(self, a, depth=0):
        """A name for address `a`: a GOT slot's symbol, a symbol (+offset), a string, or section+offset."""
        sec = self.m.section_of(a)
        if sec is None:
            return None
        if sec.name == ".got":
            name = self.got.get(a)
            if name:
                return f"GOT->{name}"
            w = self.got_value.get(a, self.m.u64(a)) if self.m.arm64 else self.m.u32(a)
            return "GOT->" + ((self.describe(w, depth + 1) if depth < 2 else None) or f"{w:#x}")
        sym = self.symat(a)
        if "str" in sec.name or (sec.name == ".rodata" and not sym):
            s = _printable(self.m.read(a, 120))
            if s:
                return repr(s)
        if sym:
            return sym
        return f"{sec.name}+{a - sec.addr:#x}"

    def function(self, name):
        if name not in self.funcs:
            raise KeyError(f"{name}: not in the original's symbol table")
        start, size = self.funcs[name]
        code = self.m.read(start, size)
        if self.m.arm64:
            return self._function64(start, size, code)
        items = _decode(code, start, _layout(start, start + size, self.m.code_marks))
        regs = {}
        for it in items:
            if it.mnemonic == ".word":
                continue
            m = PCLDR.match(it.op_str)
            if it.mnemonic.startswith("ldr") and not it.mnemonic.startswith("ldrd") and m:
                lit = ((it.addr + 4) & ~3) + int(m.group(2), 0)
                v = self.m.u32(lit)
                regs[m.group(1)] = v
                it.note = f"lit {v:#x}"
                continue
            m = ADDPC.match(it.op_str)
            if it.mnemonic == "add" and m and m.group(1) in regs:
                t = (regs.pop(m.group(1)) + it.addr + 4) & 0xFFFFFFFF
                it.note = f"-> {self.describe(t) or hex(t)}"
                continue
            m = VLDR.match(it.op_str)
            if it.mnemonic.startswith("vldr") and m:
                lit = ((it.addr + 4) & ~3) + int(m.group(2), 0)
                if m.group(1).startswith("s"):
                    it.note = f"= {struct.unpack('<f', self.m.read(lit, 4))[0]!r}"
                else:
                    it.note = f"= {struct.unpack('<d', self.m.read(lit, 8))[0]!r}"
                continue
            m = ADR.match(it.op_str)
            if m and (it.mnemonic == "adr" or (it.mnemonic == "addw" and ", pc," in it.op_str)):
                a = ((it.addr + 4) & ~3) + int(m.group(2), 0)
                b = self.m.read(a, 64)
                s = _printable(b)
                it.note = f"=> {s!r}" if s else f"=> [{', '.join(repr(f) for f in struct.unpack('<2f', b[:8]))}]"
                continue
            if it.target is not None and not (start <= it.target < start + size):
                t = it.target
                it.note = self.plt.get(t) or self.plt.get(t & ~3) or self.symat(t) or self.symat(t | 1) or ""
        return start, size, items

    def _function64(self, start, size, code):
        import funcdiff
        fixed = funcdiff.apply_fixes(code, start, self.fixes) if self.fixes else code
        items = _decode(fixed, start, _layout(start, start + size, self.m.code_marks, "x"))
        pages = {}  # register -> the page an adrp put in it
        for it in items:
            if it.mnemonic == ".word":
                continue
            mn, ops = it.mnemonic, it.op_str
            if fixed[it.offset:it.offset + 4] != code[it.offset:it.offset + 4]:
                it.note = "(from an erratum 843419 veneer)"
            if mn in ("adrp", "adr") or (mn.startswith("ldr") and A64_PAGE.match(ops)):
                m = A64_PAGE.match(ops)
                if m:
                    it.pcrel = True
                    t = int(m.group(2), 0)
                    if mn == "adrp":
                        pages[_xreg(m.group(1))] = t
                        continue
                    if mn == "adr":
                        it.note = f"-> {self.describe(t) or hex(t)}"
                    else:
                        it.note = self._value(m.group(1), t)
                    continue
            m = A64_ADD.match(ops)
            if mn == "add" and m and m.group(2) in pages:
                t = pages[m.group(2)] + int(m.group(3), 0)
                it.pcrel = True
                it.note = f"-> {self.describe(t) or hex(t)}"
            m = A64_MEM.match(ops)
            if m and m.group(2) in pages and mn.startswith(("ldr", "str")) and not mn.startswith(("ldur", "stur")):
                t = pages[m.group(2)] + int(m.group(3) or "0", 0)
                it.pcrel = True
                it.note = self._value(m.group(1), t) if mn.startswith("ldr") else f"-> {self.describe(t) or hex(t)}"
            if it.target is not None and not (start <= it.target < start + size):
                t = it.target
                it.note = self.plt.get(t) or self.symat(t) or ""
            if mn in ("bl", "blr"):  # the call clobbers x0-x18
                pages = {r: p for r, p in pages.items() if int(r[1:]) > 18}
            elif ops and not mn.startswith(A64_NODEST) and not it.is_branch():
                dest = _xreg(ops.split(",")[0])
                pages.pop(dest, None)
        return start, size, items

    def jump_table(self, name, adrp, add, count):
        """The targets of the A64 jump table of `count` entries an `adrp` and `add` of function `name` point at:
        32-bit offsets from the table's start."""
        table = int(adrp.op_str.split("#")[1], 0) + int(add.op_str.split("#")[1], 0)
        entries = struct.unpack(f"<{count}i", self.m.read(table, 4 * count))
        return [table + e for e in entries]

    def _value(self, reg, t):
        """A note for a load of register `reg` from address `t`: the GOT slot's symbol, a float constant, or what the
        address is."""
        sec = self.m.section_of(t)
        if reg[0] in "sd" and sec is not None and sec.name != ".got":
            fmt, n = ("<f", 4) if reg[0] == "s" else ("<d", 8)
            return f"= {struct.unpack(fmt, self.m.read(t, n))[0]!r}"
        return f"-> {self.describe(t) or hex(t)}"


def _xreg(r):
    """`w8` and `x8` as `x8`."""
    return "x" + r[1:] if r[:1] == "w" and r[1:].isdigit() else r


def _obj_symbols(elf):
    for s in elf.iter_sections():
        if isinstance(s, SymbolTableSection):
            return s
    return None


class Object:
    """One of our relocatable objects (compiled with tools/cc.sh)."""

    def __init__(self, path):
        self.f = open(path, "rb")
        self.elf = ELFFile(self.f)
        self.arm64 = self.elf["e_machine"] == "EM_AARCH64"
        self.symtab = _obj_symbols(self.elf)
        self.relocs = {}  # section index -> {offset: symbol description}
        self.targets = {}  # (A64) section index -> {offset: (symbol's section index, offset in it)}
        for sec in self.elf.iter_sections():
            if isinstance(sec, RelocationSection):
                st = self.elf.get_section(sec["sh_link"])
                out = self.relocs.setdefault(sec["sh_info"], {})
                for r in sec.iter_relocations():
                    sym = st.get_symbol(r["r_info_sym"])
                    name = sym.name
                    if not name and sym["st_info"]["type"] == "STT_SECTION":
                        name = self.elf.get_section(sym["st_shndx"]).name
                    if self.arm64:
                        add = r["r_addend"]
                        name = f"{name}+{add:#x}" if add > 0 else f"{name}-{-add:#x}" if add < 0 else name
                        if isinstance(sym["st_shndx"], int):
                            self.targets.setdefault(sec["sh_info"], {})[r["r_offset"]] = \
                                (sym["st_shndx"], sym["st_value"] + r["r_addend"])
                    out[r["r_offset"]] = name

    def symbol(self, name):
        for sym in self.symtab.iter_symbols():
            if sym.name == name and sym["st_info"]["type"] == "STT_FUNC" and sym["st_size"] and \
                    isinstance(sym["st_shndx"], int):
                return sym
        raise KeyError(f"{name}: not in the object")

    def reader(self, name):
        """read(offset, size) over the section holding function `name` (offsets as in its items)."""
        data = self.elf.get_section(self.symbol(name)["st_shndx"]).data()
        return lambda a, n: data[a:a + n]

    def jump_table(self, name, adrp, add, count):
        """Original.jump_table: the relocations of the `add` and of the table's entries say where they point (an
        entry's R_AARCH64_PREL32 is target - table, so its addend has the entry's offset in the table added)."""
        sec, table = self.targets[self.symbol(name)["st_shndx"]][add.addr]
        return [self.targets[sec][table + 4 * i][1] - 4 * i for i in range(count)]

    def function(self, name):
        sym = self.symbol(name)
        shndx = sym["st_shndx"]
        data = self.elf.get_section(shndx).data()
        start, size = sym["st_value"] & ~1, sym["st_size"]
        marks = sorted((s["st_value"], s.name[1]) for s in self.symtab.iter_symbols()
                       if s["st_shndx"] == shndx and s.name[:2] in ("$t", "$a", "$d", "$x"))
        if self.arm64:
            return self._function64(shndx, data, start, size, marks)
        items = _decode(data[start:start + size], start, _layout(start, start + size, marks))
        rel = self.relocs.get(shndx, {})
        for it in items:
            for o in range(it.addr, it.addr + it.size):
                if o in rel:
                    it.note = rel[o]
                    it.target = None  # a relocated call or branch: its encoded target means nothing yet
                    break
            m = PCLDR.match(it.op_str)
            if not it.note and it.mnemonic.startswith("ldr") and m:  # the literal it loads names a symbol
                lit = ((it.addr + 4) & ~3) + int(m.group(2), 0)
                if lit in rel:
                    it.note = f"lit {rel[lit]}"
            m = VLDR.match(it.op_str)
            if not it.note and it.mnemonic.startswith("vldr") and m:
                lit = ((it.addr + 4) & ~3) + int(m.group(2), 0)
                fmt, n = ("<f", 4) if m.group(1).startswith("s") else ("<d", 8)
                if lit + n <= len(data):
                    it.note = f"= {struct.unpack(fmt, data[lit:lit + n])[0]!r}"
        return start, size, items

    def _function64(self, shndx, data, start, size, marks):
        items = _decode(data[start:start + size], start, _layout(start, start + size, marks, "x"))
        rel, targets = self.relocs.get(shndx, {}), self.targets.get(shndx, {})
        funcs = {s["st_value"]: s.name for s in self.symtab.iter_symbols()
                 if s["st_shndx"] == shndx and s["st_info"]["type"] == "STT_FUNC" and s["st_size"]}
        for it in items:
            if it.addr in rel:
                it.note = rel[it.addr]
                it.target = None
                it.pcrel = it.mnemonic != ".word"
                m = A64_MEM.match(it.op_str)
                if m and it.mnemonic.startswith("ldr") and m.group(1)[0] in "sd" and it.addr in targets:
                    sec, off = targets[it.addr]  # a constant from one of the object's pools
                    fmt, n = ("<f", 4) if m.group(1)[0] == "s" else ("<d", 8)
                    pool = self.elf.get_section(sec).data()
                    if 0 <= off and off + n <= len(pool):
                        it.note = f"= {struct.unpack(fmt, pool[off:off + n])[0]!r}"
            elif it.target is not None and not start <= it.target < start + size:
                # a call or tail call to a function of the same section: resolved by the assembler
                it.note = funcs.get(it.target, "")
        return start, size, items


def line_map(path, start, size, symbol=None):
    """{address: 'file:line'} for the first instruction of each line run (tools/lines.py's reading of the DWARF)."""
    import lines
    out = {}
    for loc, ins in lines.runs(path, start, start + size, symbol):
        out.setdefault(int(ins[0][0], 16), loc)
    return out
