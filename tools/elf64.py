#!/usr/bin/env python3
"""Read an ELF64 little-endian file (the arm64 libGTASA.so, AArch64 objects) with struct: sections, symbol tables,
RELA relocations, bytes by address. Used by tools/split64.py and tools/graft.py's ELF64 path.

    f = elf64.ElfFile("lib/arm64-v8a/libGTASA.so")
    f.sec[".text"].addr, f.symtab[0].name, f.rela(".rela.dyn")[0].type
"""
import struct

SHT_NOBITS, SHT_RELA, SHT_SYMTAB, SHT_DYNSYM, SHT_GROUP = 8, 4, 2, 11, 17
STT_NAMES = {0: "NOTYPE", 1: "OBJECT", 2: "FUNC", 3: "SECTION", 4: "FILE", 5: "COMMON", 6: "TLS"}
STB_NAMES = {0: "LOCAL", 1: "GLOBAL", 2: "WEAK"}
SHN_UNDEF, SHN_ABS, SHN_COMMON = 0, 0xFFF1, 0xFFF2


class Section:
    __slots__ = ("index", "name", "type", "flags", "addr", "offset", "size", "link", "info", "align", "entsize")

    def __init__(self, index, name, type_, flags, addr, offset, size, link, info, align, entsize):
        self.index, self.name, self.type, self.flags, self.addr, self.offset, self.size = \
            index, name, type_, flags, addr, offset, size
        self.link, self.info, self.align, self.entsize = link, info, align, entsize

    @property
    def end(self):
        return self.addr + self.size

    def __repr__(self):
        return f"<{self.name} {self.addr:#x}-{self.end:#x}>"


class Symbol:
    __slots__ = ("index", "name", "value", "size", "type", "bind", "other", "shndx", "obj")

    def __init__(self, index, name, value, size, type_, bind, other, shndx):
        self.index, self.name, self.value, self.size, self.type, self.bind, self.other, self.shndx = \
            index, name, value, size, type_, bind, other, shndx
        self.obj = None  # .symtab locals: index of their FILE group

    @property
    def type_name(self):
        return STT_NAMES.get(self.type, str(self.type))

    @property
    def bind_name(self):
        return STB_NAMES.get(self.bind, str(self.bind))

    def __repr__(self):
        return f"<{self.name} {self.value:#x} {self.type_name} {self.bind_name} {self.shndx}>"


class Rela:
    __slots__ = ("offset", "type", "sym", "addend")

    def __init__(self, offset, type_, sym, addend):
        self.offset, self.type, self.sym, self.addend = offset, type_, sym, addend


class ElfFile:
    def __init__(self, path, data=None):
        if data is None:
            with open(path, "rb") as f:
                data = f.read()
        self.path, self.data = path, data
        if data[:4] != b"\x7fELF" or data[4] != 2 or data[5] != 1:
            raise ValueError(f"{path}: not an ELF64 little-endian file")
        (self.e_type, self.e_machine, _, self.e_entry, self.e_phoff, self.e_shoff, self.e_flags, _, _, _, _,
         shnum, shstrndx) = struct.unpack_from("<HHIQQQIHHHHHH", data, 16)
        raw = [struct.unpack_from("<IIQQQQIIQQ", data, self.e_shoff + 64 * i) for i in range(shnum)]
        stroff = raw[shstrndx][4]
        self.sections = []
        for i, (name, typ, flags, addr, off, size, link, info, align, entsize) in enumerate(raw):
            self.sections.append(Section(i, self.cstr(stroff, name), typ, flags, addr, off, size, link, info, align,
                                         entsize))
        self.sec = {}
        for s in self.sections:
            self.sec.setdefault(s.name, s)
        self.symtab = self._symbols(".symtab", SHT_SYMTAB)
        self.dynsym = self._symbols(".dynsym", SHT_DYNSYM)
        self._alloc = sorted(((s.addr, s.end, s) for s in self.sections if s.flags & 2 and s.type != SHT_NOBITS
                              and s.size), key=lambda x: x[0])

    def cstr(self, table_off, off):
        end = self.data.index(b"\0", table_off + off)
        return self.data[table_off + off:end].decode("utf-8", "replace")

    def _symbols(self, name, typ):
        sec = next((s for s in self.sections if s.type == typ), None)
        if sec is None:
            return []
        strtab = self.sections[sec.link].offset
        out = []
        for i in range(sec.size // 24):
            n, info, other, shndx, value, size = struct.unpack_from("<IBBHQQ", self.data, sec.offset + 24 * i)
            out.append(Symbol(i, self.cstr(strtab, n), value, size, info & 0xF, info >> 4, other, shndx))
        if typ == SHT_SYMTAB:
            obj = None
            for s in out:
                if s.type == 4:
                    obj = obj + 1 if obj is not None else 0
                if s.bind == 0 and obj is not None:
                    s.obj = obj
        return out

    def rela(self, name):
        """[Rela] of a RELA section, by name (or by the index of the section it applies to, for objects)."""
        sec = self.sec.get(name) if isinstance(name, str) else name
        if sec is None:
            return []
        return [Rela(off, info & 0xFFFFFFFF, info >> 32, addend)
                for off, info, addend in struct.iter_unpack("<QQq", self.data[sec.offset:sec.offset + sec.size])]

    def section_data(self, sec):
        return b"" if sec.type == SHT_NOBITS else self.data[sec.offset:sec.offset + sec.size]

    def read(self, addr, n):
        for a, e, s in self._alloc:
            if a <= addr and addr + n <= e:
                o = s.offset + addr - a
                return self.data[o:o + n]
        raise ValueError(f"{addr:#x}+{n} isn't in an allocated section")

    def u32(self, addr):
        return struct.unpack("<I", self.read(addr, 4))[0]

    def u64(self, addr):
        return struct.unpack("<Q", self.read(addr, 8))[0]

    def section_at(self, addr):
        for s in self.sections:
            if s.flags & 2 and s.addr <= addr < s.end:
                return s
        return None


def is_elf64(path):
    with open(path, "rb") as f:
        head = f.read(5)
    return head[:4] == b"\x7fELF" and head[4] == 2
