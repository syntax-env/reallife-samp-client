#!/usr/bin/env python3
"""Give a compiled object its piece's debug info, so a decompiled unit links into the byte-identical library.

    python tools/graft.py compiled.o piece.o out.o

The original's debug info and symbol table are carried over, also for decompiled units (docs/source-layout.md,
decision 4). The output is the compiled object (its code and data sections, their relocations, its symbols) with
its debug sections replaced by the piece's: the piece's DWARF slices and .debug_str, and the unnamed local symbols
pointing into them, first, as every game object of the original has them. Also from the piece: .comment and
.ARM.attributes. Dropped from the compiled object: its debug sections and their relocations and symbols, its FILE
symbol (the original's objects had none: ld named them after their paths) and .note.GNU-stack.

Nothing here checks that the code matches: the build's compare and tools/funcdiff.py do.

--from-piece MANGLED (repeatable; config/nonmatching.csv via the Makefile) takes a function the source doesn't match
yet from the piece instead: its bytes, its relocations, the mapping symbols inside it and its unwind entry. The
compiled function must have the original's size, so nothing around it moves (calls between the unit's functions
are already resolved); its source stays in the unit, as the best attempt so far. A string section only that
function used is kept when the piece has one of the same name and size, since the piece's code reaches it through
offsets the split resolved.
"""
import hashlib
import os
import sys

import elfwriter as ew
import orig


def sha256(data):
    return hashlib.sha256(bytes(data)).hexdigest()

FROM_PIECE = (".comment", ".ARM.attributes")
DROPPED = (".note.GNU-stack",)


def is_debug(name):
    return name.startswith(".debug")


def functions(secs, syms):
    """[(section index, start, end, name)] of the defined functions."""
    return sorted((s.shndx, s.value & ~1, (s.value & ~1) + s.size, s.name) for s in syms
                  if s.type == ew.STT_FUNC and 0 < s.shndx < ew.SHN_ABS and s.size)


def place(funcs, shndx, value):
    """(function name, offset in it) of a code address, or None."""
    for sec, a, b, name in funcs:
        if sec == shndx and a <= value < b:
            return name, value - a
    return None


def prel31(word):
    return ((word & 0x7FFFFFFF) ^ 0x40000000) - 0x40000000


def unwind_entries(secs, relocs, text):
    """{function offset in text: (exidx section, entry offset)} of the unwind index sections linked to text."""
    out = {}
    for sec in secs:
        if sec.type != ew.SHT_ARM_EXIDX or sec.link != text:
            continue
        for off, typ, _ in relocs.get(sec.index, ()):
            if typ == ew.R_ARM_PREL31 and off % 8 == 0:
                word = int.from_bytes(sec.data[off:off + 4], "little")
                out[prel31(word)] = (sec, off)
    return out


def extab_entry(secs, syms, relocs, exidx, off):
    """The .ARM.extab bytes the unwind index entry at exidx+off points to (a compact-model entry and its extra
    words), or None if it doesn't point into a section."""
    rel = next((r for r in relocs.get(exidx.index, ()) if r[0] == off + 4 and r[1] == ew.R_ARM_PREL31), None)
    if rel is None:
        return None
    sym = syms[rel[2]]
    sec = secs[sym.shndx]
    at = sym.value + prel31(int.from_bytes(exidx.data[off + 4:off + 8], "little"))
    first = int.from_bytes(sec.data[at:at + 4], "little")
    words = 1 + (first >> 16 & 0xFF if first & 0x80000000 else 0)
    return bytes(sec.data[at:at + 4 * words])


def take_from_piece(name, c_secs, c_syms, c_relocs, p_secs, p_syms, p_relocs):
    """Put the piece's copy of function `name` in place of the compiled one (see the module docstring)."""
    def func(syms):
        return next((s for s in syms if s.name == name and s.type == ew.STT_FUNC and 0 < s.shndx < ew.SHN_ABS), None)
    cf, pf = func(c_syms), func(p_syms)
    if cf is None or pf is None:
        raise ValueError(f"{name}: not defined in both the compiled object and the piece")
    if cf.size != pf.size:
        raise ValueError(f"{name}: compiled {cf.size} bytes, original {pf.size}: only a same-size function can be "
                         f"taken from the piece")
    c_off, p_off, size = cf.value & ~1, pf.value & ~1, cf.size
    csec, psec = c_secs[cf.shndx], p_secs[pf.shndx]
    csec.data = bytearray(csec.data)
    csec.data[c_off:c_off + size] = psec.data[p_off:p_off + size]
    # relocations: the piece's, against the compiled object's symbols of the same names
    by_name = {s.name: s.index for s in c_syms if s.bind != ew.STB_LOCAL and s.name}
    kept = [r for r in c_relocs.get(csec.index, []) if not c_off <= r[0] < c_off + size]
    for off, typ, sym in p_relocs.get(psec.index, []):
        if not p_off <= off < p_off + size:
            continue
        ps = p_syms[sym]
        if ps.bind == ew.STB_LOCAL or not ps.name:
            raise ValueError(f"{name}: a relocation against a local symbol, not supported")
        if ps.name not in by_name:
            new = ew.InputSymbol(len(c_syms), ps.name, 0, 0, ew.STT_NOTYPE, ps.bind, 0, ew.SHN_UNDEF)
            c_syms.append(new)
            by_name[ps.name] = new.index
        kept.append((off - p_off + c_off, typ, by_name[ps.name]))
    c_relocs[csec.index] = sorted(kept)
    # unwind entry: the original's, if it differs (inline entries only)
    c_entry = unwind_entries(c_secs, c_relocs, csec.index).get(c_off)
    p_entry = unwind_entries(p_secs, p_relocs, psec.index).get(p_off)
    if c_entry and p_entry:
        (cs, co), (ps_, po) = c_entry, p_entry
        cw, pw = cs.data[co + 4:co + 8], ps_.data[po + 4:po + 8]
        pv, cv = int.from_bytes(pw, "little"), int.from_bytes(cw, "little")
        if pv != 1 and not pv & 0x80000000:
            # in .ARM.extab: fine if the compiled entry is too, with the same bytes
            c_ex = None if cv == 1 or cv & 0x80000000 else extab_entry(c_secs, c_syms, c_relocs, cs, co)
            if c_ex is None or c_ex != extab_entry(p_secs, p_syms, p_relocs, ps_, po):
                raise ValueError(f"{name}: its unwind entry is in .ARM.extab and differs, not supported")
        elif cw != pw:
            cs.data = bytearray(cs.data)
            cs.data[co + 4:co + 8] = pw
            c_relocs[cs.index] = [r for r in c_relocs.get(cs.index, []) if r[0] != co + 4]
    return csec.index, c_off, size, psec.index, p_off


def mapping_symbols(c_secs, c_syms, p_syms, taken):
    """The compiled object's locals other than mapping symbols, then mapping symbols named and placed as the
    piece's: a function taken from the piece gets the piece's, and the others are renamed after the piece's at the
    same place, so the numbering in the names stays the original's. Returns [(InputSymbol, name)] in the piece's
    order, for the locals in code sections."""
    c_funcs, p_funcs = functions(c_secs, c_syms), functions(None, p_syms)
    p_maps = {}
    for s in p_syms:
        if s.bind == ew.STB_LOCAL and s.name.startswith("$"):
            where = place(p_funcs, s.shndx, s.value)
            if where:
                p_maps[where] = s
    order = {s.name: i for i, s in enumerate(p_syms)}
    out = []
    for s in c_syms[1:]:
        if s.bind != ew.STB_LOCAL or not s.name.startswith("$"):
            continue
        where = place(c_funcs, s.shndx, s.value)
        if where is None:
            out.append((s, s.name))
            continue
        if any(where[0] == t for t in taken):
            continue  # replaced by the piece's below
        p = p_maps.get(where)
        out.append((s, p.name if p else s.name))
    c_start = {n: (sec, a) for sec, a, _, n in c_funcs}
    for (fname, rel), p in p_maps.items():
        if fname in taken:
            sec, a = c_start[fname]
            out.append((ew.InputSymbol(None, p.name, a + rel, 0, p.type, ew.STB_LOCAL, p.other, sec), p.name))
    return sorted(out, key=lambda x: order.get(x[1], len(order)))


def graft(compiled, piece, out, from_piece=()):
    c_flags, c_secs, c_syms, c_relocs = ew.read_object(compiled)
    p_flags, p_secs, p_syms, p_relocs = ew.read_object(piece)
    for name in from_piece:
        take_from_piece(name, c_secs, c_syms, c_relocs, p_secs, p_syms, p_relocs)
    w = ew.ObjectWriter(p_flags)

    # sections the code and data refer to (the debug info is replaced, so its references don't count)
    referenced = {c_syms[sym].shndx for target, relocs in c_relocs.items() if not is_debug(c_secs[target].name)
                  for _, _, sym in relocs}
    # a function taken from the piece reaches the unit's strings through offsets the split already resolved (no
    # relocation), so a string section the piece also has, at the same size, stays when only such code used it
    piece_strings = {(sec.name, sec.size) for sec in p_secs} if from_piece else set()
    # strings nothing refers to are still the original's when the piece has them too, byte for byte: a memcpy from a
    # constant string that the backend lowered to immediate stores (strcat(Name, ".txd")) leaves its string behind
    # (by SHA-256: the pieces committed under orig/ have no contents, and list their string sections' hashes in
    # <piece>.strings, tools/orig.py)
    piece_string_data = {(sec.name, sha256(sec.data)) for sec in p_secs
                         if sec.flags & ew.SHF_MERGE and sec.flags & ew.SHF_STRINGS and sec.type != ew.SHT_NOBITS}
    piece_string_data |= orig.piece_strings(piece)
    unused_strings = {sec.index for sec in c_secs
                      if sec.flags & ew.SHF_ALLOC and sec.flags & ew.SHF_MERGE and sec.flags & ew.SHF_STRINGS
                      and sec.index not in referenced and (sec.name, sec.size) not in piece_strings
                      and (sec.name, sha256(sec.data)) not in piece_string_data}

    def keep(sec):
        return sec.index and sec.type not in (ew.SHT_SYMTAB, ew.SHT_STRTAB, ew.SHT_REL) and not is_debug(sec.name) \
            and sec.name not in FROM_PIECE + DROPPED and sec.index not in unused_strings

    # the compiled object's own sections, in its order; then the piece's debug info and the rest
    made, groups = {}, []
    for sec in c_secs:
        if not keep(sec):
            continue
        if sec.type == ew.SHT_GROUP:  # before its members, as the ELF spec wants; filled in below
            words = [int.from_bytes(sec.data[i:i + 4], "little") for i in range(0, len(sec.data), 4)]
            groups.append((w.group_section(None, words[0], [], sec.name), sec, words[1:]))
            continue
        made[sec.index] = w.section(sec.name, sec.type, sec.flags, sec.data, size=sec.size, align=sec.align,
                                    entsize=sec.entsize, info=sec.info)
    for sec in c_secs:  # links between kept sections (SHF_LINK_ORDER unwind tables)
        if sec.index in made and sec.link:
            made[sec.index].link = made[sec.link]
    piece_secs = {}
    for sec in p_secs:
        if is_debug(sec.name) or sec.name in FROM_PIECE:
            piece_secs[sec.index] = w.section(sec.name, sec.type, sec.flags, sec.data, size=sec.size,
                                              align=sec.align, entsize=sec.entsize)

    # locals: the piece's debug ones, then the compiled object's others; then the compiled object's globals
    syms = {}
    for s in p_syms[1:]:
        if s.bind == ew.STB_LOCAL and s.type != ew.STT_SECTION and s.shndx in piece_secs \
                and is_debug(p_secs[s.shndx].name):
            w.symbol(s.name, s.value, s.size, s.type, s.bind, s.other, piece_secs[s.shndx])
    def section_of(s):
        if s.shndx in (ew.SHN_UNDEF, ew.SHN_ABS, ew.SHN_COMMON):
            return s.shndx
        return made.get(s.shndx)  # None: in a debug or dropped section

    maps = mapping_symbols(c_secs, c_syms, p_syms, set(from_piece)) if piece_secs else None
    for s in c_syms[1:]:
        if s.type == ew.STT_FILE or (maps is not None and s.bind == ew.STB_LOCAL and s.name.startswith("$")):
            continue
        # the mapping symbols come before the first named symbol, local (a function's static) or global
        if maps is not None and (s.bind != ew.STB_LOCAL or (s.type != ew.STT_SECTION and s.name)):
            for m, mname in maps:
                if section_of(m) is not None:
                    w.symbol(mname, m.value, m.size, m.type, m.bind, m.other, section_of(m))
            maps = None
        sec = section_of(s)
        if sec is None:
            continue
        if s.type == ew.STT_SECTION:
            syms[s.index] = w.section_symbol(sec)
        else:
            syms[s.index] = w.symbol(s.name, s.value, s.size, s.type, s.bind, s.other, sec)

    # section groups (COMDAT): their signatures and members (relocation sections join when written)
    for group, sec, members in groups:
        group.group = (syms[sec.info], group.group[1], [made[i] for i in members if i in made])

    for target, relocs in c_relocs.items():
        if target not in made:
            continue
        for off, typ, sym in relocs:
            if sym not in syms:
                raise ValueError(f"{compiled}: a relocation in {c_secs[target].name} uses a dropped symbol")
            w.reloc(made[target], off, typ, syms[sym])
    # a fresh build/ has no build/obj directories yet
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    w.write(out)


# -- arm64 (ELF64, AArch64) -----------------------------------------------------------------------------------------

PAD = ".note.GNU-stack"  # tools/split64.py pads pieces with these: empty, and excluded from the output by ld


def counted(sections):
    """The sections ld numbers (bfd sections): not the symbol and string tables, nor relocations."""
    return [s for s in sections if s.type not in (ew.SHT_NULL, ew.SHT_SYMTAB, ew.SHT_STRTAB, ew.SHT_RELA, ew.SHT_REL)]


def output_of(name):
    """The output section an input section goes to (the arm64 link's)."""
    for out in (".text", ".rodata", ".eh_frame", ".init_array", ".fini_array", ".data.rel.ro", ".data", ".bss"):
        if name == out or name.startswith(out + "."):
            return out
    return name


def piece_name64(sec):
    """The name tools/split64.py's pieces give a compiled section: a COMDAT variable's section (.data.rel.ro._ZTV1A)
    goes by its output section's. ld makes one section per input section name with dynamic relocations
    (.rela.data.rel.ro._ZTV1A, in the dynamic object, while reading the object), and it takes the next section number:
    a name the piece doesn't have would move every later section's, and with them the erratum veneers' names and
    their order. The original's objects did have these names; the pieces' padding counts those numbers."""
    out = output_of(sec.name)
    if sec.flags & ew.SHF_GROUP and not sec.flags & ew.SHF_MERGE and \
            out in (".rodata", ".data.rel.ro", ".data", ".bss"):
        return out
    return sec.name


def spare_groups64(c_secs, c_syms, p_groups, excess):
    """The sections of the last COMDAT groups the original's object doesn't have, enough for `excess` sections: copies
    ld discarded, so they don't reach the output and only take section numbers. A compiled object can have more of
    them than the original's did, and more sections than the piece, whose number is what keeps the veneers' names.
    p_groups: the piece's groups and the symbols it defines (its COMDAT .bss variables are in its plain .bss, not in
    groups, and aren't discarded copies: MobileMenu.o's GetTitle()::chars, 0x200 bytes)."""
    dropped = set()
    for sec in reversed(c_secs):
        if excess <= 0:
            break
        if sec.type != ew.SHT_GROUP or c_syms[sec.info].name in p_groups:
            continue
        members = [int.from_bytes(sec.data[i:i + 4], "little") for i in range(4, len(sec.data), 4)]
        members = [i for i in members if c_secs[i].type != ew.SHT_RELA]
        dropped.update([sec.index] + members)
        excess -= 1 + len(members)
    return dropped


def drop_fdes64(c_secs, c_syms, c_relocs, dropped):
    """Take the unwind entries of dropped sections out of .eh_frame (one CIE first, as clang writes it)."""
    for sec in c_secs:
        if sec.name != ".eh_frame" or sec.index not in c_relocs:
            continue
        pc = {off: sym for off, _, sym, _ in c_relocs[sec.index]}
        data, out, moved, pos = bytes(sec.data), bytearray(), {}, 0
        while pos < len(data):
            size = 4 + int.from_bytes(data[pos:pos + 4], "little")
            cie = int.from_bytes(data[pos + 4:pos + 8], "little") == 0
            if cie or c_syms[pc[pos + 8]].shndx not in dropped:
                at = len(out)
                entry = bytearray(data[pos:pos + size])
                if not cie:
                    entry[4:8] = (at + 4).to_bytes(4, "little")
                out += entry
                moved.update((pos + k, at + k) for k in range(size))
            pos += size
        c_relocs[sec.index] = [(moved[off], typ, sym, addend) for off, typ, sym, addend in c_relocs[sec.index]
                               if off in moved]
        sec.data, sec.size = bytes(out), len(out)


def mapping_names64(c_secs, c_syms, p_secs, p_syms):
    """{compiled mapping symbol index: the original's name}. LLVM numbers an object's mapping symbols ($x.N, $d.N) in
    the order it first emits into each section, so they say how many sections came before, discarded COMDAT copies
    included: a unit that leaves out an inline function the original emitted (and ld discarded) numbers the rest
    differently. Within each output section, the kept sections' symbols in number order are paired with the
    original's (the piece's, in number order too); COMDAT groups the piece doesn't have are discarded copies, whose
    symbols don't reach the output."""
    def num(name):
        tail = name[3:]
        return int(tail) if name[:3] in ("$x.", "$d.") and tail.isdigit() else None
    kept_groups = set()
    for sec in p_secs:
        if sec.type == ew.SHT_GROUP:
            kept_groups.add(p_syms[sec.info].name)
    discarded = set()
    for sec in c_secs:
        if sec.type == ew.SHT_GROUP and c_syms[sec.info].name not in kept_groups:
            words = [int.from_bytes(sec.data[i:i + 4], "little") for i in range(4, len(sec.data), 4)]
            discarded.update(words)

    def by_output(secs, syms, skip):
        out = {}
        for s in syms:
            n = num(s.name)
            if n is None or s.bind != ew.STB_LOCAL or not 0 < s.shndx < ew.SHN_ABS or s.shndx in skip:
                continue
            sec = secs[s.shndx]
            if not sec.flags & ew.SHF_ALLOC:
                continue
            out.setdefault(output_of(sec.name), []).append((n, s))
        return {k: [s for _, s in sorted(v, key=lambda x: x[0])] for k, v in out.items()}
    c = by_output(c_secs, c_syms, discarded)
    p = by_output(p_secs, p_syms, set())
    names = {}
    for out, lst in c.items():
        theirs = p.get(out, [])
        if len(theirs) != len(lst):
            continue  # not the original's sections: leave the names (the build will tell)
        for mine, orig in zip(lst, theirs):
            names[mine.index] = orig.name
    return names


def graft64(compiled, piece, out):
    """The arm64 graft (tools/split64.py's pieces): the compiled object's code, data, unwind table and symbols, the
    piece's debug sections and their mapping symbols, its FILE symbol (the original's source name, which ld keeps)
    and .comment, the locals sorted by name as LLVM writes them, the piece's section names for COMDAT data
    (piece_name64) and its section count: ld numbers every section it reads and names the erratum 843419 veneers
    after those numbers (and lays them out in the hash order of those names), so the object is padded to the
    original's count (which counts the discarded COMDAT copies the compiled object may lack), or gives up discarded
    copies it has more of (spare_groups64)."""
    c_flags, c_secs, c_syms, c_relocs = ew.read_object64(compiled)
    _, p_secs, p_syms, _ = ew.read_object64(piece)
    w = ew.ObjectWriter(c_flags, elf64=True, machine=183)

    def keep(sec):
        return sec.index and sec.type not in (ew.SHT_SYMTAB, ew.SHT_STRTAB, ew.SHT_RELA) and not is_debug(sec.name) \
            and sec.name != ".comment"

    want = len(counted(p_secs))
    debug = [s for s in p_secs if is_debug(s.name) or s.name == ".comment"]
    p_groups = {p_syms[s.info].name for s in p_secs if s.type == ew.SHT_GROUP} | \
        {s.name for s in p_syms if s.bind != ew.STB_LOCAL and s.shndx != ew.SHN_UNDEF}
    dropped = spare_groups64(c_secs, c_syms, p_groups,
                             len([s for s in counted(c_secs) if keep(s)]) + len(debug) - want)
    drop_fdes64(c_secs, c_syms, c_relocs, dropped)
    made, groups = {}, []
    for sec in c_secs:
        if not keep(sec) or sec.index in dropped:
            continue
        if sec.type == ew.SHT_GROUP:
            words = [int.from_bytes(sec.data[i:i + 4], "little") for i in range(0, len(sec.data), 4)]
            groups.append((w.group_section(None, words[0], [], sec.name), sec, words[1:]))
            continue
        made[sec.index] = w.section(piece_name64(sec), sec.type, sec.flags, sec.data, size=sec.size, align=sec.align,
                                    entsize=sec.entsize, info=sec.info)
    for sec in c_secs:
        if sec.index in made and sec.link:
            made[sec.index].link = made[sec.link]
    piece_secs = {}
    for sec in p_secs:
        if is_debug(sec.name) or sec.name == ".comment":
            piece_secs[sec.index] = w.section(sec.name, sec.type, sec.flags, sec.data, size=sec.size,
                                              align=sec.align, entsize=sec.entsize)

    # locals: the piece's FILE, then by name: the compiled object's (but in its debug sections) and the piece's in
    # its debug sections and .comment; section symbols after them
    file_sym = next((s for s in p_syms if s.type == ew.STT_FILE), None)
    if file_sym is not None:
        w.symbol(file_sym.name, 0, 0, ew.STT_FILE, ew.STB_LOCAL, 0, ew.SHN_ABS)
    renamed = mapping_names64(c_secs, c_syms, p_secs, p_syms)
    named = []
    for s in c_syms[1:]:
        if s.bind == ew.STB_LOCAL and s.type not in (ew.STT_FILE, ew.STT_SECTION) and \
                (s.shndx in made or s.shndx == ew.SHN_ABS):
            named.append((renamed.get(s.index, s.name), "c", s))
    for s in p_syms[1:]:
        if s.bind == ew.STB_LOCAL and s.type not in (ew.STT_FILE, ew.STT_SECTION) and s.shndx in piece_secs:
            named.append((s.name, "p", s))
    syms = {}
    for name, side, s in sorted(named, key=lambda x: x[0]):
        sec = made[s.shndx] if side == "c" and s.shndx in made else piece_secs.get(s.shndx, s.shndx)
        new = w.symbol(name, s.value, s.size, s.type, s.bind, s.other, sec)
        if side == "c":
            syms[s.index] = new
    for s in c_syms[1:]:
        if s.bind == ew.STB_LOCAL and s.type == ew.STT_SECTION and s.shndx in made:
            syms[s.index] = w.section_symbol(made[s.shndx])
    for s in c_syms[1:]:
        if s.bind == ew.STB_LOCAL:
            continue
        if s.shndx in dropped:  # an earlier object's definition, which won
            syms[s.index] = w.symbol(s.name, 0, 0, ew.STT_NOTYPE, s.bind, s.other, ew.SHN_UNDEF)
            continue
        sec = s.shndx if s.shndx in (ew.SHN_UNDEF, ew.SHN_ABS, ew.SHN_COMMON) else made.get(s.shndx)
        if sec is None:
            continue
        syms[s.index] = w.symbol(s.name, s.value, s.size, s.type, s.bind, s.other, sec)
    for group, sec, members in groups:
        group.group = (syms[sec.info], group.group[1], [made[i] for i in members if i in made])
    for target, relocs in c_relocs.items():
        if target not in made:
            continue
        for off, typ, sym, addend in relocs:
            if sym not in syms:
                raise ValueError(f"{compiled}: a relocation in {c_secs[target].name} uses a dropped symbol")
            w.reloc(made[target], off, typ, syms[sym], addend)
    have = len(counted(w.sections))
    if have > want:
        print(f"{out}: {have} sections, the original object had {want}: the veneers' names will differ",
              file=sys.stderr)
    while len(counted(w.sections)) < want:
        w.section(PAD, ew.SHT_PROGBITS, 0, b"")
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    w.write(out)


def is_elf64(path):
    with open(path, "rb") as f:
        return f.read(5) == b"\x7fELF\x02"


if __name__ == "__main__":
    import argparse
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("compiled")
    ap.add_argument("piece")
    ap.add_argument("out")
    ap.add_argument("--from-piece", action="append", default=[], metavar="MANGLED")
    args = ap.parse_args()
    if is_elf64(args.compiled):
        if args.from_piece:
            sys.exit("--from-piece isn't supported for arm64 objects yet")
        graft64(args.compiled, args.piece, args.out)
    else:
        graft(args.compiled, args.piece, args.out, args.from_piece)
