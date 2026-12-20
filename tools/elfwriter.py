#!/usr/bin/env python3
"""Write ELF32 little-endian ARM relocatable objects directly, with full control of sections, symbols and
relocations (the assembler adds mapping symbols, attributes and padding of its own). Used by split.py. With
elf64=True, ELF64 little-endian objects with RELA relocations instead (AArch64: machine=183, split64.py).

    w = ObjectWriter(e_flags=0x5000000)
    text = w.section(".text", SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, data=b"...", align=4)
    w.symbol("foo", value=1, size=8, type=STT_FUNC, bind=STB_GLOBAL, section=text)
    w.reloc(text, offset=0, type=R_ARM_THM_CALL, symbol=w.symbol("bar", bind=STB_GLOBAL))
    w.write("foo.o")

Locals must be added before globals (as ELF requires); section symbols are created on demand for relocations.
"""
import struct

SHT_NULL, SHT_PROGBITS, SHT_SYMTAB, SHT_STRTAB, SHT_RELA, SHT_NOBITS, SHT_REL = 0, 1, 2, 3, 4, 8, 9
SHT_INIT_ARRAY, SHT_FINI_ARRAY = 14, 15
SHT_ARM_EXIDX, SHT_ARM_ATTRIBUTES = 0x70000001, 0x70000003
SHF_WRITE, SHF_ALLOC, SHF_EXECINSTR, SHF_MERGE, SHF_STRINGS, SHF_INFO_LINK, SHF_LINK_ORDER = \
    0x1, 0x2, 0x4, 0x10, 0x20, 0x40, 0x80
STB_LOCAL, STB_GLOBAL, STB_WEAK = 0, 1, 2
STT_NOTYPE, STT_OBJECT, STT_FUNC, STT_SECTION, STT_FILE = 0, 1, 2, 3, 4
SHN_UNDEF, SHN_ABS, SHN_COMMON = 0, 0xFFF1, 0xFFF2
R_ARM_NONE, R_ARM_ABS32, R_ARM_THM_CALL, R_ARM_PREL31, R_ARM_THM_JUMP24, R_ARM_GOT_PREL = 0, 2, 10, 42, 30, 96

TYPES = {"STT_NOTYPE": STT_NOTYPE, "NOTYPE": STT_NOTYPE, "OBJECT": STT_OBJECT, "FUNC": STT_FUNC,
         "SECTION": STT_SECTION, "FILE": STT_FILE}
BINDS = {"LOCAL": STB_LOCAL, "GLOBAL": STB_GLOBAL, "WEAK": STB_WEAK}


class Section:
    def __init__(self, index, name, type_, flags, data, size, align, entsize, link, info):
        self.index, self.name, self.type, self.flags = index, name, type_, flags
        self.data, self.size, self.align, self.entsize = data, size, align, entsize
        self.link, self.info = link, info  # link may be a Section (resolved at write time)
        self.relocs = []
        self.symbol = None  # its section symbol, if a relocation needed one
        self.group = None  # SHT_GROUP: (signature Symbol, flag word, [member Sections])


class Symbol:
    def __init__(self, name, value, size, type_, bind, other, section):
        self.name, self.value, self.size, self.type, self.bind, self.other = name, value, size, type_, bind, other
        self.section = section  # Section, or SHN_UNDEF / SHN_ABS / SHN_COMMON
        self.index = None


class ObjectWriter:
    def __init__(self, e_flags=0x5000000, elf64=False, machine=40):
        self.e_flags = e_flags
        self.elf64, self.machine = elf64, machine
        self.sections = [Section(0, "", SHT_NULL, 0, b"", 0, 0, 0, 0, 0)]
        self.locals, self.globals = [], []
        self.by_name = {}

    def section(self, name, type_, flags, data=b"", size=None, align=1, entsize=0, link=0, info=0):
        s = Section(len(self.sections), name, type_, flags, bytes(data),
                    len(data) if size is None else size, align, entsize, link, info)
        self.sections.append(s)
        return s

    def symbol(self, name, value=0, size=0, type=STT_NOTYPE, bind=STB_GLOBAL, other=0, section=SHN_UNDEF):
        """A symbol; a global with this name is returned if it exists (so it can be referenced before it's
        defined, and defined in place later through define())."""
        if bind != STB_LOCAL and name in self.by_name:
            return self.by_name[name]
        s = Symbol(name, value, size, type, bind, other, section)
        if bind == STB_LOCAL:
            if self.globals:
                raise ValueError("locals must come before globals")
            self.locals.append(s)
        else:
            self.globals.append(s)
            self.by_name[name] = s
        return s

    @staticmethod
    def define(sym, value, size, type_, bind, section):
        sym.value, sym.size, sym.type, sym.bind, sym.section = value, size, type_, bind, section

    def section_symbol(self, sec):
        if sec.symbol is None:
            if self.globals:
                raise ValueError("section symbols are locals: create them before any global")
            sec.symbol = self.symbol("", 0, 0, STT_SECTION, STB_LOCAL, 0, sec)
        return sec.symbol

    def reloc(self, sec, offset, type_, symbol, addend=0):
        sec.relocs.append((offset, type_, symbol, addend))

    def group_section(self, signature, flag, members, name=".group"):
        """A section group (COMDAT): its members' relocation sections join it when they're written."""
        s = self.section(name, SHT_GROUP, 0, b"", align=4, entsize=4, link="symtab")
        s.group = (signature, flag, members)
        return s

    # -- output --------------------------------------------------------------------------------------------------

    def write(self, path):
        if self.elf64:
            return self._write64(path)
        strtab = bytearray(b"\0")
        names = {}

        def add(name, table, cache):
            if not name:
                return 0
            if name not in cache:
                cache[name] = len(table)
                table += name.encode() + b"\0"
            return cache[name]

        syms = [None] + self.locals + self.globals
        for i, s in enumerate(syms[1:], 1):
            s.index = i
        symtab = bytearray(16)
        for s in syms[1:]:
            shndx = s.section if isinstance(s.section, int) else s.section.index
            symtab += struct.pack("<IIIBBH", add(s.name, strtab, names), s.value & 0xFFFFFFFF, s.size,
                                  (s.bind << 4) | s.type, s.other, shndx)
        # relocation sections, symbol table, string tables
        rel_secs = []
        for sec in list(self.sections[1:]):
            if sec.relocs:
                data = bytearray()
                for off, typ, sym, _ in sec.relocs:
                    data += struct.pack("<II", off, (sym.index << 8) | typ)
                rel = self.section(".rel" + sec.name, SHT_REL, SHF_INFO_LINK | (sec.flags & SHF_GROUP), data,
                                   align=4, entsize=8, link="symtab", info=sec.index)
                rel_secs.append(rel)
                sec.rel = rel
        for sec in self.sections:
            if sec.group:
                signature, flag, members = sec.group
                indices = [m.index for m in members] + [m.rel.index for m in members if getattr(m, "rel", None)]
                sec.data = struct.pack(f"<{1 + len(indices)}I", flag, *indices)
                sec.size = len(sec.data)
                sec.info = signature.index
        symsec = self.section(".symtab", SHT_SYMTAB, 0, symtab, align=4, entsize=16, link="strtab",
                              info=len(self.locals) + 1)
        strsec = self.section(".strtab", SHT_STRTAB, 0, strtab)
        shstr = bytearray(b"\0")
        shnames = {}
        shstrsec = self.section(".shstrtab", SHT_STRTAB, 0, b"")
        for sec in self.sections[1:]:
            sec.name_off = add(sec.name, shstr, shnames)
        shstrsec.data = bytes(shstr)
        shstrsec.size = len(shstr)
        for sec in self.sections:
            if sec.link == "symtab":
                sec.link = symsec.index
            elif sec.link == "strtab":
                sec.link = strsec.index
            elif isinstance(sec.link, Section):
                sec.link = sec.link.index
        # layout: header, section contents, section header table
        out = bytearray(52)
        offsets = [0]
        for sec in self.sections[1:]:
            if sec.type == SHT_NOBITS:
                offsets.append(len(out))
                continue
            a = max(sec.align, 1)
            out += bytes((-len(out)) % a)
            offsets.append(len(out))
            out += sec.data
        out += bytes((-len(out)) % 4)
        shoff = len(out)
        for sec, off in zip(self.sections, offsets):
            name_off = getattr(sec, "name_off", 0)
            out += struct.pack("<10I", name_off, sec.type, sec.flags, 0, off if sec.type else 0,
                               sec.size if sec.type else 0, sec.link if sec.type else 0, sec.info,
                               sec.align if sec.type else 0, sec.entsize)
        struct.pack_into("<16sHHIIIIIHHHHHH", out, 0, b"\x7fELF\x01\x01\x01" + bytes(9), 1, 40, 1, 0, 0, shoff,
                         self.e_flags, 52, 0, 0, 40, len(self.sections), shstrsec.index)
        with open(path, "wb") as f:
            f.write(out)

    def _write64(self, path):
        """ELF64 little-endian, RELA relocations (AArch64)."""
        strtab = bytearray(b"\0")
        names = {}

        def add(name, table, cache):
            if not name:
                return 0
            if name not in cache:
                cache[name] = len(table)
                table += name.encode() + b"\0"
            return cache[name]

        syms = [None] + self.locals + self.globals
        for i, s in enumerate(syms[1:], 1):
            s.index = i
        symtab = bytearray(24)
        for s in syms[1:]:
            shndx = s.section if isinstance(s.section, int) else s.section.index
            symtab += struct.pack("<IBBHQQ", add(s.name, strtab, names), (s.bind << 4) | s.type, s.other, shndx,
                                  s.value & 0xFFFFFFFFFFFFFFFF, s.size)
        for sec in list(self.sections[1:]):
            if sec.relocs:
                data = bytearray()
                for off, typ, sym, addend in sec.relocs:
                    data += struct.pack("<QQq", off, (sym.index << 32) | typ, addend)
                rel = self.section(".rela" + sec.name, SHT_RELA, SHF_INFO_LINK | (sec.flags & SHF_GROUP), data,
                                   align=8, entsize=24, link="symtab", info=sec.index)
                sec.rel = rel
        for sec in self.sections:
            if sec.group:
                signature, flag, members = sec.group
                indices = [m.index for m in members] + [m.rel.index for m in members if getattr(m, "rel", None)]
                sec.data = struct.pack(f"<{1 + len(indices)}I", flag, *indices)
                sec.size = len(sec.data)
                sec.info = signature.index
        symsec = self.section(".symtab", SHT_SYMTAB, 0, symtab, align=8, entsize=24, link="strtab",
                              info=len(self.locals) + 1)
        strsec = self.section(".strtab", SHT_STRTAB, 0, strtab)
        shstr = bytearray(b"\0")
        shnames = {}
        shstrsec = self.section(".shstrtab", SHT_STRTAB, 0, b"")
        for sec in self.sections[1:]:
            sec.name_off = add(sec.name, shstr, shnames)
        shstrsec.data = bytes(shstr)
        shstrsec.size = len(shstr)
        for sec in self.sections:
            if sec.link == "symtab":
                sec.link = symsec.index
            elif sec.link == "strtab":
                sec.link = strsec.index
            elif isinstance(sec.link, Section):
                sec.link = sec.link.index
        out = bytearray(64)
        offsets = [0]
        for sec in self.sections[1:]:
            if sec.type == SHT_NOBITS:
                offsets.append(len(out))
                continue
            a = max(sec.align, 1)
            out += bytes((-len(out)) % a)
            offsets.append(len(out))
            out += sec.data
        out += bytes((-len(out)) % 8)
        shoff = len(out)
        for sec, off in zip(self.sections, offsets):
            name_off = getattr(sec, "name_off", 0)
            out += struct.pack("<IIQQQQIIQQ", name_off, sec.type, sec.flags, 0, off if sec.type else 0,
                               sec.size if sec.type else 0, sec.link if sec.type else 0, sec.info,
                               sec.align if sec.type else 0, sec.entsize)
        struct.pack_into("<16sHHIQQQIHHHHHH", out, 0, b"\x7fELF\x02\x01\x01" + bytes(9), 1, self.machine, 1, 0, 0,
                         shoff, self.e_flags, 64, 0, 0, 64, len(self.sections), shstrsec.index)
        with open(path, "wb") as f:
            f.write(out)


# -- reading ---------------------------------------------------------------------------------------------------------

SHT_GROUP = 17
SHF_GROUP = 0x200


class InputSection:
    def __init__(self, index, name, type_, flags, data, size, link, info, align, entsize):
        self.index, self.name, self.type, self.flags, self.data, self.size = index, name, type_, flags, data, size
        self.link, self.info, self.align, self.entsize = link, info, align, entsize


class InputSymbol:
    def __init__(self, index, name, value, size, type_, bind, other, shndx):
        self.index, self.name, self.value, self.size = index, name, value, size
        self.type, self.bind, self.other, self.shndx = type_, bind, other, shndx


def read_object(path):
    """(e_flags, sections, symbols, relocs) of an ELF32 little-endian relocatable object; relocs maps a section index
    to [(offset, type, symbol index)] from its SHT_REL section."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise ValueError(f"{path}: not an ELF32 little-endian file")
    e_type, = struct.unpack_from("<H", data, 16)
    if e_type != 1:
        raise ValueError(f"{path}: not a relocatable object")
    e_flags, = struct.unpack_from("<I", data, 36)
    shoff, = struct.unpack_from("<I", data, 32)
    shnum, shstrndx = struct.unpack_from("<HH", data, 48)
    raw = [struct.unpack_from("<10I", data, shoff + 40 * i) for i in range(shnum)]
    shstr = raw[shstrndx]

    def cstr(table_off, off):
        end = data.index(b"\0", table_off + off)
        return data[table_off + off:end].decode()

    sections = []
    for i, (name, typ, flags, _, off, size, link, info, align, entsize) in enumerate(raw):
        body = b"" if typ == SHT_NOBITS else data[off:off + size]
        sections.append(InputSection(i, cstr(shstr[4], name), typ, flags, body, size, link, info, align, entsize))
    symbols, relocs = [], {}
    for sec in sections:
        if sec.type == SHT_SYMTAB:
            strtab = raw[sec.link][4]
            for i in range(sec.size // 16):
                name, value, size, info, other, shndx = struct.unpack_from("<IIIBBH", sec.data, 16 * i)
                symbols.append(InputSymbol(i, cstr(strtab, name), value, size, info & 0xF, info >> 4, other, shndx))
        elif sec.type == SHT_REL:
            relocs[sec.info] = [(off, rinfo & 0xFF, rinfo >> 8)
                                for off, rinfo in struct.iter_unpack("<II", sec.data)]
    return e_flags, sections, symbols, relocs


def read_object64(path):
    """(e_flags, sections, symbols, relocs) of an ELF64 little-endian relocatable object (AArch64); relocs maps a
    section index to [(offset, type, symbol index, addend)] from its SHT_RELA section."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"\x7fELF" or data[4] != 2 or data[5] != 1:
        raise ValueError(f"{path}: not an ELF64 little-endian file")
    e_type, = struct.unpack_from("<H", data, 16)
    if e_type != 1:
        raise ValueError(f"{path}: not a relocatable object")
    e_flags, = struct.unpack_from("<I", data, 48)
    shoff, = struct.unpack_from("<Q", data, 40)
    shnum, shstrndx = struct.unpack_from("<HH", data, 60)
    raw = [struct.unpack_from("<IIQQQQIIQQ", data, shoff + 64 * i) for i in range(shnum)]
    shstr = raw[shstrndx]

    def cstr(table_off, off):
        end = data.index(b"\0", table_off + off)
        return data[table_off + off:end].decode()

    sections = []
    for i, (name, typ, flags, _, off, size, link, info, align, entsize) in enumerate(raw):
        body = b"" if typ == SHT_NOBITS else data[off:off + size]
        sections.append(InputSection(i, cstr(shstr[4], name), typ, flags, body, size, link, info, align, entsize))
    symbols, relocs = [], {}
    for sec in sections:
        if sec.type == SHT_SYMTAB:
            strtab = raw[sec.link][4]
            for i in range(sec.size // 24):
                name, info, other, shndx, value, size = struct.unpack_from("<IBBHQQ", sec.data, 24 * i)
                symbols.append(InputSymbol(i, cstr(strtab, name), value, size, info & 0xF, info >> 4, other, shndx))
        elif sec.type == SHT_RELA:
            relocs[sec.info] = [(off, rinfo & 0xFFFFFFFF, rinfo >> 32, addend)
                                for off, rinfo, addend in struct.iter_unpack("<QQq", sec.data)]
    return e_flags, sections, symbols, relocs
