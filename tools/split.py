#!/usr/bin/env python3
"""Split the original libGTASA.so into one ELF object per original object, and relink them into the same file.

    split.py lib/armeabi-v7a/libGTASA.so [-o build/split] [--link] [--compare]

Each game object becomes build/split/obj/<its original name> (ARM-Android-NVIDIA/OSWFinalRelease/General.o): its
bytes in every section, its slice of every debug section, its original local symbols in order, the global symbols
it defines and mentions, and only the relocations the linker needs to rebuild what it generates (PLT entries, GOT
slots, dynamic relocations, unwind tables). Addends are chosen so the linker writes back the original bytes;
everything else (branches, PC-relative references, debug info) is already final, because every piece lands where
its object did. Each piece is split into the original object's input sections, recovered from the $d mapping symbols
ld added at the start of each (elf32-arm.c), so .symtab comes out the same too. The NDK's own objects (crtbegin_so,
libandroid_support, libgcc, crtend_so) are linked from the NDK; libgcc.a from the Windows NDK, as the original was
(committed in thirdparty/ndk-r15c-windows). With it, the relinked file is byte-identical to the original.

See docs/source-layout.md for why this reproduces the original, and the model in tools/elfmodel.py.
"""
import argparse
import bisect
import collections
import concurrent.futures
import os
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dwarflayout  # noqa: E402
import elfmodel  # noqa: E402
import elfwriter  # noqa: E402
import units as units_mod  # noqa: E402

NDK = os.environ.get("ANDROID_NDK_HOME", "")
TC = f"{NDK}/toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64"
PLAT = f"{NDK}/platforms/android-24/arch-arm/usr/lib"
LD = f"{TC}/bin/arm-linux-androideabi-ld.bfd"
SUPPORT = f"{NDK}/sources/cxx-stl/llvm-libc++/libs/armeabi-v7a/libandroid_support.a"
# The original was linked on Windows: its libgcc.a has the same code as the Linux NDK's, but its debug info names
# other build directories and flags. It's committed in thirdparty/ndk-r15c-windows
# (docs/third-party.md#vendored-copies); the Linux NDK's (f"{TC}/lib/gcc/arm-linux-androideabi/4.9.x/armv7-a/libgcc.a")
# would match everything but libgcc's debug info (and the .debug_str offsets after it).
LIBGCC = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "thirdparty",
                                      "ndk-r15c-windows", "libgcc.a"))
# The original link line after the objects, from where each library's name and its members' symbols sit in
# .dynstr (ld adds a library's name when it loads it): libandroid_support.a after -lSCAnd, libgcc.a between -llog
# and -lEGL. Then the NDK driver's own -lgcc -ldl -lc -lgcc -ldl and crtend_so.o.
LINK_LIBS = ["-lSCAnd", SUPPORT, "-landroid", "-lc", "-lm", "-llog", LIBGCC, "-lEGL", "-lGLESv2", "-lOpenSLES",
             "-lImmEmulatorJ", "-lOpenAL32", "-lstdc++", "-ldl"]
RELRO_ALIGN = 16
# The libOpenAL32.so the game was linked against wasn't the APK's: a common symbol that a shared library also
# defines takes the library's section alignment, and the original places DisabledEffects 8-aligned where the APK's
# library (.bss aligned 16) gives 16. So the link uses a copy whose .bss alignment is lowered.
PATCHED_LIBS = {"libOpenAL32.so": {".bss": 4}}
# DisabledEffects is also the only defined symbol with version index 0 in the original. ld.bfd (2.25 elflink.c) gives
# a common symbol that, and the library section's alignment, only when the library's definition is seen before the
# common: so the common came after libOpenAL32.so on the link line, in a common block of its own (the original
# places it last, 8-aligned, after a gap). Its object still references it, which records its name where it was.
LATE_COMMONS = {"DisabledEffects"}

# output section -> (input section name, assembler flags and type; only the name is used now)
DATA_SECTIONS = {
    ".rodata": ('.rodata', '"a",%progbits'),
    ".ARM.extab": ('.ARM.extab', '"a",%progbits'),
    ".init_array": ('.init_array', '"aw",%init_array'),
    ".fini_array": ('.fini_array', '"aw",%fini_array'),
    ".data.rel.ro": ('.data.rel.ro', '"aw",%progbits'),
    ".data": ('.data', '"aw",%progbits'),
    ".bss": ('.bss', '"aw",%nobits'),
}


INPUT_ORDER = [".text.startup", ".text", ".rodata", ".ARM.extab", ".init_array", ".fini_array", ".data.rel.ro",
               ".data", ".bss"]
INPUT_SECTIONS = {  # input section -> (type, flags)
    ".text.startup": (elfwriter.SHT_PROGBITS, elfwriter.SHF_ALLOC | elfwriter.SHF_EXECINSTR),
    ".text": (elfwriter.SHT_PROGBITS, elfwriter.SHF_ALLOC | elfwriter.SHF_EXECINSTR),
    ".rodata": (elfwriter.SHT_PROGBITS, elfwriter.SHF_ALLOC),
    ".ARM.extab": (elfwriter.SHT_PROGBITS, elfwriter.SHF_ALLOC),
    ".init_array": (elfwriter.SHT_INIT_ARRAY, elfwriter.SHF_ALLOC | elfwriter.SHF_WRITE),
    ".fini_array": (elfwriter.SHT_FINI_ARRAY, elfwriter.SHF_ALLOC | elfwriter.SHF_WRITE),
    ".data.rel.ro": (elfwriter.SHT_PROGBITS, elfwriter.SHF_ALLOC | elfwriter.SHF_WRITE),
    ".data": (elfwriter.SHT_PROGBITS, elfwriter.SHF_ALLOC | elfwriter.SHF_WRITE),
    ".bss": (elfwriter.SHT_NOBITS, elfwriter.SHF_ALLOC | elfwriter.SHF_WRITE),
}
GRP_COMDAT = 1
SPLIT_SECTIONS = {".ARM.exidx", ".ARM.extab", ".rodata", ".data.rel.ro", ".data", ".init_array", ".fini_array"}
DEBUG_SECTIONS = [".debug_info", ".debug_abbrev", ".debug_line", ".debug_frame", ".debug_loc", ".debug_macinfo",
                  ".debug_pubnames", ".debug_pubtypes", ".debug_ranges"]


def align_of(addr, cap=64):
    a = 1
    while a < cap and addr % (a * 2) == 0:
        a *= 2
    return a


class Piece:
    """One original object: its ranges per input section, and what goes in them."""

    def __init__(self, order, unit):
        self.order = order
        self.unit = unit
        self.ranges = {}  # input section name -> (start, end)
        self.defs = []  # dynamic symbols defined here
        self.mentions = set()  # names this object mentions (for the symbol table order)
        self.relocs = collections.defaultdict(list)  # address -> [(type, target, addend bytes or None)]
        self.labels = {}  # address -> local label name
        self.comms = []  # (symbol, alignment) of common symbols

    def label(self, addr):
        if addr not in self.labels:
            self.labels[addr] = f".Lp{self.order}_{addr:x}"
        return self.labels[addr]


class Splitter:
    def __init__(self, m):
        self.m = m
        self.problems = []
        self.ndk = {int(u["order"]) for u in m.units if u["area"] == "ndk"}
        self.pieces = {int(u["order"]): Piece(int(u["order"]), u) for u in m.units
                       if int(u["order"]) not in self.ndk}
        text = m.sec[".text"]
        crt = m.units[0]
        self.main_start = int(crt["text_ranges"].split()[-1].split("-")[0], 16)
        for p in self.pieces.values():
            for r in p.unit["text_ranges"].split():
                a, b = (int(x, 16) for x in r.split("-"))
                p.ranges[".text.startup" if a < self.main_start else ".text"] = (a, b)
        # each object's local symbols, in order, and section names by index
        self.locals = collections.defaultdict(list)
        for s in m.symtab:
            if s.obj:
                self.locals[s.obj].append(s)
        self.section_name = {x.index: x.name for x in m.sections}
        self._ndk_bounds()
        self._commons()
        self._data_ranges()
        self._exidx()
        self._input_sections()
        self._index_ranges()

    # -- where the NDK's objects sit ---------------------------------------------------------------------------------

    def _ndk_bounds(self):
        """Per section, the part before the game's objects (crtbegin_so) and after them (libandroid_support, libgcc,
        crtend_so), from the NDK objects' own mapping and local symbols."""
        m = self.m
        ndk_names = {u["object"] for u in m.units if u["area"] == "ndk" and u["object"]}
        head = {}
        tail = {}
        found = []
        for s in m.symtab:
            if not isinstance(s.shndx, int) or s.type in ("FILE", "SECTION"):
                continue
            # the unnamed last group holds linker mapping symbols for every section; only its functions and objects
            # (the NDK's, forced local by --exclude-libs) say where the NDK's part starts
            if s.obj not in ndk_names and not (s.obj == "" and s.type in ("FUNC", "OBJECT")):
                continue
            sec = next((x for x in m.sections if x.index == s.shndx), None)
            if sec is None or "A" not in sec.flags:
                continue
            if s.obj == "crtbegin_so.c":
                continue
            found.append((sec.name, s.addr))
        # crtbegin_so (first in the link): .data starts with its __dso_handle, .fini_array with its entry, .text with
        # its .text.exit; its forced-local symbols there aren't part of the NDK's tail
        head[".data"] = m.sec[".data"].addr + 4
        head[".fini_array"] = m.sec[".fini_array"].addr + 4
        game_start = {".text": self.main_start + 0x2c}
        for name, addr in found:
            if addr >= head.get(name, game_start.get(name, m.sec[name].addr + 1)):
                tail[name] = min(tail.get(name, m.sec[name].end), addr)
        tail[".fini_array"] = m.sec[".fini_array"].end - 4  # crtend_so
        tail[".init_array"] = m.sec[".init_array"].end - 4  # crtend_so
        self.head, self.tail = head, tail

    def _commons(self):
        """C tentative definitions (common symbols) end .bss. ld.bfd gives each object a COMMON section, placed in
        link order after all .bss, holding that object's commons in symbol hash table order (.dynsym order). A
        common's alignment is the smallest that puts it where it is, given where the one before it ends."""
        m = self.m
        addrs, objs = m.anchors[".bss"]
        start, most = None, -1
        for a, o in zip(addrs, objs):
            if o < most:
                start = a
                break
            most = max(most, o)
        self.commons = []
        if start is None:
            return
        index = {s.name: i for i, s in enumerate(m.dynsym)}
        syms = sorted((s for s in m.dynsym if isinstance(s.shndx, int) and s.type == "OBJECT"
                       and start <= s.value < m.sec[".bss"].end), key=lambda s: s.value)
        pos = start
        for s in syms:
            align = 1
            while (pos + align - 1) // align * align != s.value:
                align *= 2
                if align > 1 << 12:
                    self.problems.append(f"common {s.name} at {s.value:#x} can't follow {pos:#x}")
                    break
            self.commons.append((s, align))
            pos = s.value + s.size
        self.tail[".bss"] = start

    def _index_ranges(self):
        # The output section's start must come out where the original's is. ld aligns it to its inputs' largest
        # alignment, so the first game piece in each output section gets the smallest alignment that takes the end
        # of the section before to this one's start.
        alloc = sorted((s for s in self.m.sections if "A" in s.flags), key=lambda s: s.addr)
        need = {}
        for prev, sec in zip(alloc, alloc[1:]):
            a = 1
            while (prev.end + a - 1) // a * a != sec.addr and a < 1 << 12:
                a *= 2
            need[sec.name] = a
        # The read-write segment's start isn't reached by aligning the section before (it's in another segment):
        # ld puts it where RELRO ends on a page boundary, then rounds it down to the relro sections' largest
        # alignment, 16 in the original (0x6604ac -> 0x6604a0): .data.rel.ro's, which the input sections give it.
        rw = min((s for s in alloc if "W" in s.flags), key=lambda s: s.addr)
        need.pop(rw.name, None)
        # An output section's alignment is its inputs' largest. Each input section gets the largest its address
        # allows up to the original output section's (more would change nothing but that).
        self.out_align = {}
        for line in elfmodel.run("readelf", "-S", "-W", self.m.binary).splitlines():
            f = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+(?:\S+\s+){6}.*?(\d+)\s*$", line)
            if f:
                self.out_align[f.group(1)] = int(f.group(2))
        if self.out_align.get(".data.rel.ro") != RELRO_ALIGN:
            self.problems.append(f".data.rel.ro: alignment {self.out_align.get('.data.rel.ro')}, not {RELRO_ALIGN}")
        self.section_align = {}  # piece range start -> alignment
        for name, a in need.items():
            starts = [p.ranges[k][0] for p in self.pieces.values() for k in p.ranges
                      if (k.startswith(".text") if name == ".text" else k == DATA_SECTIONS.get(name, (None,))[0])
                      and p.ranges[k][1] > p.ranges[k][0]]
            if a > 1 and starts:
                first = min(starts)
                if first != self.m.sec[name].addr and name not in (".text",):
                    continue  # an NDK object (crtbegin_so) comes first and carries it
                if first % a:
                    self.problems.append(f"{name}: first piece at {first:#x} can't carry alignment {a}")
                else:
                    self.section_align[first] = a
        self.intervals = sorted((a, b, p.order) for p in self.pieces.values() for a, b in p.ranges.values() if b > a)
        self.interval_starts = [a for a, _, _ in self.intervals]

    def input_align(self, name, start):
        out = ".text" if name.startswith(".text") else name
        cap = self.out_align.get(out, 1)
        return align_of(start, cap)

    # -- data ranges -------------------------------------------------------------------------------------------------

    def _data_ranges(self):
        """Each object's range in each data section, from the ownership anchors (a first guess: _input_sections
        replaces it where the original's input sections are known). Objects are laid out in link order, so owners
        must not go backwards; where they would, the address goes to the earlier object."""
        m = self.m
        for name in DATA_SECTIONS:
            sec = m.sec.get(name)
            if sec is None:
                continue
            start = self.head.get(name, sec.addr)
            end = self.tail.get(name, sec.end)
            points = []
            if name in (".init_array", ".fini_array"):
                for a in range(start, end, 4):
                    points.append((a, m.owner(m.u32(a) & ~1)))
            elif name == ".ARM.extab":
                points = sorted(self.extab_owner.items()) if hasattr(self, "extab_owner") else []
            elif name in m.anchors:
                addrs, objs = m.anchors[name]
                points = [(a, o) for a, o in zip(addrs, objs) if start <= a < end]
            points = [(a, o) for a, o in points if o is not None and o in self.pieces]
            if not points:
                continue
            fixed = []
            for a, o in points:
                if fixed and o < fixed[-1][1]:
                    self.problems.append(f"{name} {a:#x}: owner {o} after {fixed[-1][1]}, kept with the earlier one")
                    continue
                if fixed and o == fixed[-1][1]:
                    continue
                fixed.append((a, o))
            fixed[0] = (start, fixed[0][1])
            for (a, o), nxt in zip(fixed, fixed[1:] + [(end, None)]):
                self.pieces[o].ranges[DATA_SECTIONS[name][0]] = (a, nxt[0])

    # -- unwind tables -----------------------------------------------------------------------------------------------

    def _exidx(self):
        """Per object, its .ARM.exidx entries (owner = the function's object), and the .ARM.extab entries they use."""
        m = self.m
        sec = m.sec[".ARM.exidx"]
        end = self.tail.get(".ARM.exidx", sec.end)
        self.exidx = collections.defaultdict(list)  # order -> [(entry address, function, word1)]
        self.extab_owner = {}
        for a in range(sec.addr, end, 8):
            w0, w1 = m.u32(a), m.u32(a + 4)
            fn = (a + ((w0 & 0x7FFFFFFF) ^ 0x40000000) - 0x40000000) & 0xFFFFFFFF
            o = m.owner(fn)
            if o not in self.pieces:
                if o not in self.ndk:  # the NDK's own entries (crtbegin_so's EXIDX_CANTUNWIND) come from the NDK
                    self.problems.append(f".ARM.exidx {a:#x}: function {fn:#x} isn't in a game object")
                continue
            self.exidx[o].append((a, fn, w1))
            if w1 != 1 and not w1 & 0x80000000:
                tab = (a + 4 + ((w1 & 0x7FFFFFFF) ^ 0x40000000) - 0x40000000) & 0xFFFFFFFF
                self.extab_owner.setdefault(tab, o)
        everything = sorted((fn, w1) for lst in self.exidx.values() for _, fn, w1 in lst)
        self.exidx_fns = [fn for fn, _ in everything]
        self.exidx_words = [w1 for _, w1 in everything]
        # extab ranges now that owners are known
        self._data_ranges_for(".ARM.extab")

    def _data_ranges_for(self, name):
        saved = {k: v for k, v in DATA_SECTIONS.items()}
        for k in list(DATA_SECTIONS):
            if k != name:
                del DATA_SECTIONS[k]
        try:
            self._data_ranges()
        finally:
            DATA_SECTIONS.clear()
            DATA_SECTIONS.update(saved)

    # -- the original's input sections -------------------------------------------------------------------------------

    def _input_sections(self):
        """The original objects' input sections in the data sections, and their owners. ld put a $d at the start of
        each (see linker_mapping_points), walking the objects in link order, so the $d sequence is in link order,
        and within an output section (but .ARM.exidx, sorted by function) so are the addresses. An input section is
        pinned to the owner of an anchor inside it; the others take the earliest owner both orders allow. Pins that
        contradict the orders (a wrong anchor) are dropped, most contradicted first. Sets self.input_sections
        [(output section, start, end, owner)] in ld's order and replaces the pieces' ranges with whole sections."""
        m = self.m
        exidx_owner = {a: o for o, lst in self.exidx.items() for a, _, _ in lst}
        seq = [(self.section_name[s.shndx], s.value) for s in m.symtab
               if s.obj == "" and s.name == "$d" and self.section_name.get(s.shndx) in SPLIT_SECTIONS]
        starts = collections.defaultdict(list)
        for n, v in seq:
            starts[n].append(v)
        ends = {}
        for n, vs in starts.items():
            vs.sort()
            for v, nxt in zip(vs, vs[1:] + [m.sec[n].end]):
                ends[(n, v)] = nxt
        last = max(int(u["order"]) for u in m.units)
        extab = sorted(self.extab_owner)

        def pin(n, v):
            end = ends[(n, v)]
            if v < self.head.get(n, m.sec[n].addr):
                return 0
            if v >= self.tail.get(n, m.sec[n].end):
                return last
            if n == ".ARM.exidx":  # a merged-away section's $d is at the next entry's address, maybe another's
                return exidx_owner.get(v) if exidx_count[v] == 1 else None
            if n == ".ARM.extab":
                i = bisect.bisect_left(extab, v)
                return self.extab_owner[extab[i]] if i < len(extab) and extab[i] < end else None
            if n in (".init_array", ".fini_array"):
                return m.owner(m.u32(v) & ~1)
            addrs, objs = m.anchors.get(n, ([], []))
            i = bisect.bisect_left(addrs, v)
            return objs[i] if i < len(addrs) and addrs[i] < end else None

        exidx_count = collections.Counter(v for n, v in seq if n == ".ARM.exidx")
        pins = [pin(n, v) for n, v in seq]
        # the orders: the sequence, and each output section's addresses
        chains = [list(range(len(seq)))]
        for n in starts:
            if n != ".ARM.exidx":
                chains.append(sorted((i for i, (nn, _) in enumerate(seq) if nn == n), key=lambda i: seq[i][1]))

        def bounds():
            lo, hi = [0] * len(seq), [last] * len(seq)
            for chain in chains:
                cur = 0
                for i in chain:
                    lo[i] = max(lo[i], cur)
                    if pins[i] is not None:
                        cur = max(cur, pins[i])
                cur = last
                for i in reversed(chain):
                    hi[i] = min(hi[i], cur)
                    if pins[i] is not None:
                        cur = min(cur, pins[i])
            return lo, hi

        while True:
            lo, hi = bounds()  # from the others' pins
            bad = [i for i, o in enumerate(pins) if o is not None and not lo[i] <= o <= hi[i]]
            if not bad:
                break
            pos = [{i: k for k, i in enumerate(chain)} for chain in chains]

            def against(i):
                count = 0
                for chain, at in zip(chains, pos):
                    if i in at:
                        k = at[i]
                        count += sum(1 for j in chain[:k] if pins[j] is not None and pins[j] > pins[i])
                        count += sum(1 for j in chain[k + 1:] if pins[j] is not None and pins[j] < pins[i])
                return count
            worst = max(bad, key=against)
            n, v = seq[worst]
            self.problems.append(f"{n} {v:#x}: anchor owner {pins[worst]} contradicts ld's order, dropped")
            pins[worst] = None
        owners = [o if o is not None else lo[i] for i, o in enumerate(pins)]
        for i, o in enumerate(owners):
            if pins[i] is None and lo[i] != hi[i] and o in self.pieces:
                n, v = seq[i]
                self.problems.append(f"{n} {v:#x}: owner {lo[i]}..{hi[i]}, took {o}") if hi[i] - lo[i] > 1 else None
        self.input_sections = [(n, v, ends[(n, v)], o) for (n, v), o in zip(seq, owners)]
        self.input_starts_by_name = {n: sorted(vs) for n, vs in starts.items()}
        # whole input sections for the pieces' ranges
        for n in starts:
            if n == ".ARM.exidx":
                continue
            mine = collections.defaultdict(list)
            for nn, a, b, o in self.input_sections:
                if nn == n and o in self.pieces:
                    mine[o].append((a, b))
            for o, rs in mine.items():
                a, b = min(r[0] for r in rs), max(r[1] for r in rs)
                b = min(b, self.tail.get(n, b))
                self.pieces[o].ranges[DATA_SECTIONS[n][0]] = (a, b)
            for p in self.pieces.values():  # whatever the anchors gave an object with no input section here
                r = p.ranges.get(DATA_SECTIONS[n][0])
                if r and p.order not in mine and r[1] > r[0]:
                    self.problems.append(f"{piece_name(p)} {n}: anchors gave {r[0]:#x}-{r[1]:#x}, no input section")
                    del p.ranges[DATA_SECTIONS[n][0]]
            spans = sorted((a, b, o) for o, rs in mine.items() for a, b in [self.pieces[o].ranges[DATA_SECTIONS[n][0]]])
            for x, y in zip(spans, spans[1:]):
                if y[0] < x[1]:
                    self.problems.append(f"{n}: objects {x[2]} and {y[2]} interleave at {y[0]:#x}")

    # -- symbols and relocations -------------------------------------------------------------------------------------

    def owner(self, addr):
        """The game object whose piece holds addr (by the pieces' ranges), or None."""
        i = bisect.bisect_right(self.interval_starts, addr) - 1
        if i >= 0 and self.intervals[i][0] <= addr < self.intervals[i][1]:
            return self.intervals[i][2]
        for s, align in self.commons:
            if s.value <= addr < s.value + max(s.size, 1):
                return self.m.owner(s.value)
        return None

    def collect(self):
        m = self.m
        common = {s.name for s, _ in self.commons}
        self.late_commons = []
        for s, align in self.commons:
            o = self.m.owner(s.value)
            if o in self.pieces:
                if s.name in LATE_COMMONS:
                    self.late_commons.append((s, align))
                else:
                    self.pieces[o].comms.append((s, align))
                self.pieces[o].mentions.add(s.name)
        for s in m.dynsym:
            if isinstance(s.shndx, int) and s.bind in ("GLOBAL", "WEAK") and s.shndx != 0 and s.name not in common:
                o = self.owner(s.addr)
                if o is not None:
                    self.pieces[o].defs.append(s)
                    self.pieces[o].mentions.add(s.name)
        plt = m.plt_symbols()
        # functions the linker forced local (--exclude-libs) still have their global names in the objects
        local_names = {s.addr: s.name for s in m.symtab if s.obj == "" and isinstance(s.shndx, int)
                       and s.type in ("FUNC", "OBJECT")}
        exported = {}
        for s in m.dynsym:
            if isinstance(s.shndx, int) and s.type == "FUNC":
                exported.setdefault(s.addr, s.name)
        for a, t, kind in m.calls():
            o = self.owner(a)
            if o is None:
                continue
            p = self.pieces[o]
            if t in plt and plt[t]:
                rel = "R_ARM_THM_JUMP24" if kind == "b.w" else "R_ARM_THM_CALL"
                p.relocs[a].append((rel, plt[t], None))
                p.mentions.add(plt[t])
            elif t in exported:
                p.mentions.add(exported[t])
            elif t in local_names:
                p.mentions.add(local_names[t])
        slots = elfmodel._got_slots(m)
        for lit, slot, v, q in elfmodel.got_refs(m):
            o = self.owner(lit)
            if o is None:
                continue
            typ, name = slots[slot]
            if name is None:
                name = local_names.get(m.u32(slot) & ~1) or local_names.get(m.u32(slot))
            if name is None:
                self.problems.append(f"GOT slot {slot:#x} (used at {lit:#x}) has no symbol")
                continue
            addend = (v - (slot - lit)) & 0xFFFFFFFF  # GOT_PREL = GOT(S) + A - P
            self.pieces[o].relocs[lit].append(("R_ARM_GOT_PREL", name, addend))
            self.pieces[o].mentions.add(name)
        got = m.sec[".got"]
        for off, typ, name, _ in m.relocs[".rel.dyn"]:
            if got.addr <= off < got.end:
                continue
            o = self.owner(off)
            if o is None:
                name = m.section_of(off).name
                if not (self.tail.get(name, 1 << 32) <= off or off < self.head.get(name, 0)):
                    self.problems.append(f"dynamic relocation at {off:#x} isn't in a game object")
                continue
            p = self.pieces[o]
            if typ == "R_ARM_RELATIVE":
                p.relocs[off].append(("R_ARM_ABS32", None, m.u32(off)))  # against the piece itself, see emit
            elif typ == "R_ARM_ABS32":
                p.relocs[off].append(("R_ARM_ABS32", name, m.u32(off)))
                p.mentions.add(name)
            else:
                self.problems.append(f"unexpected {typ} at {off:#x}")

    # -- debug info -------------------------------------------------------------------------------------------------

    def debug_slices(self, lay):
        """Each game object's slice of each debug section: {order: {section: (start, end)}} (section offsets).
        Game objects' compile units come first in .debug_info, in link order; the NDK's follow."""
        m = self.m
        by_source = {p.unit["source"]: o for o, p in self.pieces.items()}
        cus = lay["cus"]
        owner = [by_source.get(units_mod.tree_path(c["name"] or "")) for c in cus]
        self.cu_strings = {o: c["strp"] for c, o in zip(cus, owner) if o is not None}
        slices = collections.defaultdict(dict)
        sizes = {name: size for name, (_, size) in lay["sections"].items()}

        def cut(section, starts):
            """starts: [(offset, owner or None for the NDK)] in order; consecutive pieces get [start, next)."""
            starts = sorted(starts)
            for (a, o), nxt in zip(starts, starts[1:] + [(sizes.get(section, 0), None)]):
                if o is not None and nxt[0] > a:
                    if section in slices[o]:
                        self.problems.append(f"{section}: object {o} has two slices")
                    slices[o][section] = (a, nxt[0])

        for key, section in (("info", ".debug_info"), ("abbrev", ".debug_abbrev"), ("line", ".debug_line"),
                             ("loc", ".debug_loc"), ("ranges", ".debug_ranges")):
            cut(section, [(c[key], o) for c, o in zip(cus, owner) if c[key] is not None])
        # clang writes a one-byte, empty .debug_macinfo per unit, and no DW_AT_macro_info pointing at it; the game's
        # units come first
        k = 0
        for c, o in zip(cus, owner):
            if o is not None:
                slices[o][".debug_macinfo"] = (k, k + 1)
                k += 1
        info_owner = {c["info"]: o for c, o in zip(cus, owner)}
        for section in (".debug_pubnames", ".debug_pubtypes"):
            cut(section, [(off, info_owner.get(info)) for off, info in lay.get(section, ())])
        # .debug_frame: each object's starts with its CIE. A run belongs to the object most of its FDEs describe (an
        # FDE for an inline function whose kept copy is another object's points at that object's code)
        entries = lay.get(".debug_frame", ())
        runs = []
        for off, what in entries:
            if what == "cie":
                runs.append([off, collections.Counter()])
            elif isinstance(what, int) and runs:
                o = self.owner(what & ~1)
                if o is not None:  # FDEs for discarded duplicate copies have address 0
                    runs[-1][1][o] += 1
        owners_seen = set()
        fixed = []
        for off, votes in runs:
            o = votes.most_common(1)[0][0] if votes else None
            if o is not None and o in owners_seen:
                self.problems.append(f".debug_frame: object {o} has two CIEs")
            owners_seen.add(o)
            fixed.append((off, o))
        runs = fixed
        cut(".debug_frame", runs)
        self.debug = slices

    # -- objects -----------------------------------------------------------------------------------------------------

    def linker_mapping_points(self):
        """Each object's input sections ld put a $d at, in ld's order: {order: [(output section, address)]}."""
        out = collections.defaultdict(list)
        for n, v, _, o in self.input_sections:
            if o in self.pieces:
                out[o].append((n, v))
        self.ld_points = out

    def _weak_sections(self):
        """Inline functions, vtables and the like were emitted in COMDAT groups, one section each, and ld kept the
        first copy in link order. Their symbols are weak: {(input kind, start): (end, signature)}. A function's
        section runs to the next function; data's, to the next input section (or, in .bss, the next object)."""
        m = self.m
        fns, bss = [], []
        for s in m.symtab:
            sec = self.section_name.get(s.shndx)
            if s.type == "FUNC" and sec == ".text":
                fns.append(s.value & ~1)
            elif s.type == "OBJECT" and sec == ".bss":
                bss.append(s.value)
        fns, bss = sorted(set(fns)), sorted(set(bss))
        self.weak = {}
        for s in m.symtab:
            if s.bind != "WEAK" or not isinstance(s.shndx, int):
                continue
            sec = self.section_name.get(s.shndx)
            if s.type == "FUNC" and sec == ".text":
                a = s.value & ~1
                i = bisect.bisect_left(fns, a + max(s.size, 1))
                self.weak[(".text", a)] = (fns[i] if i < len(fns) else a + s.size, s.name)
            elif s.type == "OBJECT" and sec == ".bss":
                i = bisect.bisect_left(bss, s.value + max(s.size, 1))
                self.weak[(".bss", s.value)] = (bss[i] if i < len(bss) else s.value + s.size, s.name)
            elif s.type == "OBJECT" and sec in SPLIT_SECTIONS:
                starts = self.input_starts_by_name[sec]
                i = bisect.bisect_right(starts, s.value)
                self.weak[(sec, s.value)] = (starts[i] if i < len(starts) else s.value + s.size, s.name)

    def subsections(self, p):
        """The piece's input sections, as the original object's: [(input name, start, end)], text and data, split
        where the original's were (see linker_mapping_points), plus the unwind index groups: [(text sub, entries)]."""
        points = self.ld_points.get(p.order, [])
        pts = collections.defaultdict(set)
        for name, v in points:
            pts[name].add(v)
        entries = sorted(self.exidx.get(p.order, ()), key=lambda e: e[0])
        groups = []
        for e in entries:
            if not groups or e[0] in pts[".ARM.exidx"]:
                groups.append([])
            groups[-1].append(e)
        # A text section starts with a mapping symbol: where a group's first surviving entry isn't its section's
        # first function (the ones before were merged away), the section starts at the mapping symbol before it
        marks = self.m.mark_addrs
        text_cuts = set()
        for g in groups:
            i = bisect.bisect_right(marks, g[0][1]) - 1
            text_cuts.add(marks[i] if i >= 0 else g[0][1])
        if not hasattr(self, "weak"):
            self._weak_sections()
        subs = []
        for name in INPUT_ORDER:
            if name not in p.ranges or p.ranges[name][1] <= p.ranges[name][0]:
                continue
            start, end = p.ranges[name]
            kind = ".text" if name.startswith(".text") else name
            weak = {c for (k, a), (b, _) in self.weak.items() if k == kind and start <= a < end for c in (a, b)}
            if name.startswith(".text") or name == ".bss":
                cuts = {c for c in (text_cuts if name.startswith(".text") else set()) | weak if start < c < end}
            else:
                cuts = {v for v in pts.get(name, ()) if start < v < end}
                for c in weak - cuts - {start, end}:
                    self.problems.append(f"{piece_name(p)} {name}: a COMDAT section's bound {c:#x} isn't an input "
                                         f"section's")
                if name in SPLIT_SECTIONS and start not in pts.get(name, ()) and name != ".ARM.extab" \
                        and INPUT_SECTIONS[name][0] != elfwriter.SHT_NOBITS:
                    self.problems.append(f"{piece_name(p)} {name}: starts at {start:#x}, where the original had no "
                                         f"input section (ownership?)")
            bounds = sorted({start, end} | cuts)
            subs += [(name, a, b) for a, b in zip(bounds, bounds[1:])]
        # each unwind group indexes the text section holding its first function; text sections with no surviving
        # entries get a copy of the entry before (see exidx_entries)
        text_subs = [s for s in subs if s[0].startswith(".text")]
        indexed = []
        for t in text_subs:
            own = [g for g in groups if t[1] <= g[0][1] < t[2]]
            if own:
                indexed.append((t, [e for g in own for e in g]))
            else:
                dup = self.duplicate_entry(p, t[1])
                if dup:
                    indexed.append((t, [dup]))
        return subs, indexed, points

    def is_string_section(self, start, end, data):
        """Whether an input section of .rodata held only string literals: non-empty NUL-terminated ASCII strings,
        with no symbol inside (a named char array has one)."""
        if not hasattr(self, "rodata_symbols"):
            self.rodata_symbols = sorted(s.value for s in self.m.symtab if isinstance(s.shndx, int)
                                         and self.section_name.get(s.shndx) == ".rodata" and not s.name.startswith("$"))
        i = bisect.bisect_left(self.rodata_symbols, start)
        if i < len(self.rodata_symbols) and self.rodata_symbols[i] < end:
            return False
        if not data or data[-1] != 0:
            return False
        # an alignment-1 section starts right after what's before it: zeros there (padding, or a string's NUL and
        # padding) mean this section had a larger alignment, and wasn't clang's .rodata.str1.1. Zeros after a
        # non-text byte are the end of a table instead (an int's high bytes, ClothesBuilder.o's strings after one).
        # An odd start can't be a larger alignment's: the zeros are another section's (savegame_overlay.o's strings
        # after its 16-aligned ""). Text bytes count as a string's only when a NUL (or the start of what was read)
        # comes before them: a float's high bytes can be text too (1.0f's "\x80?" before Shadows.o's strings)
        before = self.m.read(start - 2, 2)
        if before == b"\0\0" and start % 2 == 0:
            back = bytes(self.m.read(start - 16, 16)).rstrip(b"\0")
            text = len(back)
            while text and 0x20 <= back[text - 1] < 0x7f:
                text -= 1
            if not back or (text < len(back) and (text == 0 or back[text - 1] == 0)):
                return False
        return all(part and all(0x20 <= c < 0x7f or c in (9, 10, 13) for c in part)
                   for part in data[:-1].split(b"\0"))

    def is_aligned_string_section(self, start, end, data, align):
        """Whether an input section of .rodata held only string literals of a larger alignment: clang's
        .rodata.str1.8, where ARM gives memcpy sources of 8 bytes or more an 8-byte alignment. Every string starts
        on an aligned address, is at least that long, and only zeros pad it to the next one."""
        if start % align or not data or data[-1] != 0:
            return False
        i = bisect.bisect_left(self.rodata_symbols, start)
        if i < len(self.rodata_symbols) and self.rodata_symbols[i] < end:
            return False
        pos = 0
        while pos < len(data):
            nul = data.index(b"\0", pos)
            part = data[pos:nul]
            if pos % align or len(part) + 1 < align or not part \
                    or not all(0x20 <= c < 0x7f or c in (9, 10, 13) for c in part):
                return False
            pos = nul + 1
            nxt = min(-(-pos // align) * align, len(data))
            if data[pos:nxt].strip(b"\0"):
                return False
            pos = nxt
        return True

    def merged_constants(self):
        """.rodata addresses that code of an object other than their owner addresses PC-relatively. Objects can't
        address each other's local constants: these are 16-byte constants ld merged across objects
        (.rodata.cst16), dropping the copy of every object but the first (EmuRenderTarget.cpp's {0, 0, 0, 1} is
        barstate.o's, RQES2ATCConversion.cpp's lut DXTTextureSwizzler.o's)."""
        if not hasattr(self, "_merged_constants"):
            m = self.m
            self._merged_constants = {t for lit, t, _ in elfmodel.pc_refs(m)
                                      if (sec := m.section_of(t)) is not None and sec.name == ".rodata"
                                      and m.owner(lit) != m.owner(t)}
        return self._merged_constants

    def constant_pool_size(self, start, end, data):
        """The size of a .rodata input section as clang's .rodata.cst16, or None (see is_constant_pool_section). The
        zeros after the last constant can go only if the next section's alignment puts them back."""
        n = len(data) // 16 * 16
        if data[n:].strip(b"\0"):
            return None
        nxt = max(self.section_align.get(end, 1), self.input_align(".rodata", end))
        if n != len(data) and -(start + n) % nxt != len(data) - n:
            return None
        return n if self.is_constant_pool_section(start, start + n, bytes(data[:n])) else None

    def is_constant_pool_section(self, start, end, data):
        """Whether an input section of .rodata was clang's .rodata.cst16: 16-byte constants (a local array's
        initializer, copied with vld1), 8-aligned, each one once, no symbol inside. ld merged these across objects,
        dropping a constant an earlier object had; as mergeable sections again, a compiled unit's constants merge with
        them the same way. Only small ones count: a constant pool holds a unit's few distinct constants, while a
        larger symbol-less run is more likely a table."""
        if start % 8 or not data or len(data) % 16 or len(data) > 64:
            return False
        if not hasattr(self, "rodata_symbols"):
            self.rodata_symbols = sorted(s.value for s in self.m.symtab if isinstance(s.shndx, int)
                                         and self.section_name.get(s.shndx) == ".rodata" and not s.name.startswith("$"))
        i = bisect.bisect_left(self.rodata_symbols, start)
        inside = []
        while i < len(self.rodata_symbols) and self.rodata_symbols[i] < end:
            inside.append(self.rodata_symbols[i])
            i += 1
        # a named constant (a static const table) can share the pool, as an entry of its own: barstate.o's cModes
        # sits before the {0, 0, 0, 1} EmuRenderTarget.cpp's code addresses. Only where such a cross-object
        # reference proves the range was a pool
        merged = any(start <= v < end for v in self.merged_constants())
        if inside and not (merged and all((v - start) % 16 == 0 for v in inside)):
            return False
        entries = [bytes(data[k:k + 16]) for k in range(0, len(data), 16)]
        return len(set(entries)) == len(entries)

    def duplicate_entry(self, p, lo):
        """ld adds an EXIDX_CANTUNWIND to a text section without unwind entries, unless the entry before is one. In
        the original, such a section's entries matched the one before and ld merged them away; a copy of that entry
        gets merged away again."""
        i = bisect.bisect_left(self.exidx_fns, lo) - 1
        if i < 0 or self.exidx_words[i] == 1:
            return None
        if not self.exidx_words[i] & 0x80000000:
            self.problems.append(f"{piece_name(p)} {lo:#x}: no unwind entries, after an out-of-line one")
            return None
        return (None, lo, self.exidx_words[i])

    def build_object(self, p, comment, attributes, e_flags, debug_data, debug_str):
        """The piece as an ELF object."""
        m = self.m
        w = elfwriter.ObjectWriter(e_flags)
        subs, indexed, points = self.subsections(p)
        made = {}  # (input name, start) -> (Section, start, end)
        comdat = {}  # Section -> (its group Section, signature)

        def make(sub):
            name, start, end = sub
            if (name, start) in made:
                return
            typ, flags = INPUT_SECTIONS[name]
            data = b"" if typ == elfwriter.SHT_NOBITS else self._patched(p, start, end)
            align = max(self.section_align.get(start, 1), self.input_align(name, start))
            weak = self.weak.get((".text" if name.startswith(".text") else name, start))
            group = None
            if weak and weak[0] == end:  # a COMDAT section: its group comes first, as the ELF spec wants
                group = w.group_section(None, GRP_COMDAT, [])
                flags |= elfwriter.SHF_GROUP
            secname, entsize, size = name, 0, end - start
            strings = data.rstrip(b"\0") + b"\0" if name == ".rodata" and data else b""
            # the zeros after the last string can go only if the next section's alignment puts them back
            nxt = max(self.section_align.get(end, 1), self.input_align(".rodata", end))
            if strings and -(start + len(strings)) % nxt != end - start - len(strings):
                strings = b""
            if strings and not group and self.is_string_section(start, start + len(strings), strings):
                # a string literal section (clang's .rodata.str1.1): ld merged these, dropping strings an earlier
                # object had and tail-merging suffixes; as mergeable sections again, a compiled unit's literals
                # merge with them the same way. The zeros after the last string are the next section's padding.
                secname, flags = ".rodata.str1.1", flags | elfwriter.SHF_MERGE | elfwriter.SHF_STRINGS
                data, size, entsize, align = strings, len(strings), 1, 1
            elif strings and not group and self.is_aligned_string_section(start, start + len(strings), strings, 8):
                # the same for clang's .rodata.str1.8: ld merged them too, each string padded to the alignment
                secname, flags = ".rodata.str1.8", flags | elfwriter.SHF_MERGE | elfwriter.SHF_STRINGS
                data, size, entsize, align = strings, len(strings), 1, 8
            elif name == ".rodata" and not group and (n := self.constant_pool_size(start, end, data)):
                # clang's .rodata.cst16, merged by ld like the string literals (in classes of equal alignment). clang
                # aligns a float constant copied with vld1 to 8, an integer table to 4: ld only merged the original's
                # tables with tables
                words = struct.unpack(f"<{n // 4}I", bytes(data[:n]))
                secname, flags = ".rodata.cst16", flags | elfwriter.SHF_MERGE
                data, size, entsize, align = bytes(data[:n]), n, 16, 4 if any(words) and all(x < 0x10000 for x in words) else 8
            sec = w.section(secname, typ, flags, data, size=size, align=align, entsize=entsize)
            if group:
                group.group[2].append(sec)
                comdat[sec] = (group, weak[1])
            made[(name, start)] = (sec, start, end)

        def make_exidx(t, entries):
            text, tstart, _ = made[(t[0], t[1])]
            data = bytearray()
            relocs = []
            for a, fn, w1 in entries:
                relocs.append((len(data), elfwriter.R_ARM_PREL31, text))
                data += struct.pack("<I", (fn - tstart) & 0x7FFFFFFF)
                word = w1
                if w1 != 1 and not w1 & 0x80000000:
                    tab = (a + 4 + ((w1 & 0x7FFFFFFF) ^ 0x40000000) - 0x40000000) & 0xFFFFFFFF
                    word = m.u32(tab)
                if word != 1 and word & 0x80000000:
                    relocs.append((len(data) - 4, elfwriter.R_ARM_NONE, f"__aeabi_unwind_cpp_pr{(word >> 24) & 0xF}"))
                if w1 == 1 or w1 & 0x80000000:
                    data += struct.pack("<I", w1)
                else:  # against the .ARM.extab section holding the entry, which may not be made yet
                    tstart2 = next(a for n, a, b in subs if n == ".ARM.extab" and a <= tab < b)
                    relocs.append((len(data), elfwriter.R_ARM_PREL31, (".ARM.extab", tstart2)))
                    data += struct.pack("<I", (tab - tstart2) & 0x7FFFFFFF)
            group = comdat.get(text)
            sec = w.section(".ARM.exidx" + t[0], elfwriter.SHT_ARM_EXIDX, elfwriter.SHF_ALLOC |
                            elfwriter.SHF_LINK_ORDER | (elfwriter.SHF_GROUP if group else 0), data, align=4, link=text)
            if group:  # in its function's group
                group[0].group[2].append(sec)
            exidx_secs.append((sec, relocs, entries[0][0]))

        # sections in the original's order: text first, then data in the order ld met them (its $d symbols), each
        # preceded by its lower-addressed siblings
        exidx_secs = []
        for sub in subs:
            if sub[0].startswith(".text"):
                make(sub)
        if not any(n == ".text" for n, _ in made):
            # every clang object has a .text, even an empty one; ld writes an object's local symbols when it first
            # meets one of its sections walking the output sections, so this decides where they go in .symtab
            w.section(".text", elfwriter.SHT_PROGBITS, elfwriter.SHF_ALLOC | elfwriter.SHF_EXECINSTR, b"")
        # unwind index sections go where ld met them: a group at its first entry's $d; a duplicate entry's (merged
        # away, its $d at the next entry's address, possibly another object's) at the next $d that isn't a group's
        by_first_entry = {g[1][0][0]: g for g in indexed if g[1][0][0] is not None}
        pending_exidx = list(indexed)
        duplicates = [g for g in indexed if g[1][0][0] is None]
        for name, v in points:
            if name == ".ARM.exidx":
                g = by_first_entry.get(v)
                if g is None or g not in pending_exidx:
                    g = duplicates.pop(0) if duplicates else None
                if g is not None:
                    make_exidx(*g)
                    pending_exidx.remove(g)
                continue
            for s in subs:
                if s[0] == name and s[1] <= v:
                    make(s)
        for s in subs:
            make(s)
        for h in pending_exidx:
            make_exidx(*h)

        w.section(".comment", elfwriter.SHT_PROGBITS, elfwriter.SHF_MERGE | elfwriter.SHF_STRINGS, comment, entsize=1)
        debug = {}
        for name in DEBUG_SECTIONS:
            if name in self.debug.get(p.order, {}):
                a, b = self.debug[p.order][name]
                debug[name] = (w.section(name, elfwriter.SHT_PROGBITS, 0, debug_data[name][a:b],
                                         align=4 if name == ".debug_frame" else 1), a)
        # .debug_str: the strings this object's debug info uses (directly or through its unnamed local symbols), in
        # the order they're in the original; ld merges every object's into one table, in link order
        strings, string_at = bytearray(), {}
        locals_ = self.locals.get(p.unit["object"], [])
        used = set(self.cu_strings.get(p.order, ()))
        used.update(s.value for s in locals_ if self.section_name.get(s.shndx) == ".debug_str")
        for off in sorted(used):
            end = debug_str.index(b"\0", off)
            string_at[off] = len(strings)
            strings += debug_str[off:end + 1]
        if strings:
            debug[".debug_str"] = (w.section(".debug_str", elfwriter.SHT_PROGBITS,
                                             elfwriter.SHF_MERGE | elfwriter.SHF_STRINGS, strings, entsize=1), None)
        w.section(".ARM.attributes", elfwriter.SHT_ARM_ATTRIBUTES, 0, attributes)

        # the original's local symbols, in its order
        for s in locals_:
            if s.type == "FILE":
                continue
            where = self._local_place(s, made, debug, string_at)
            if where is None:
                self.problems.append(f"{piece_name(p)}: local {s.name or '(unnamed)'} at {s.value:#x} "
                                     f"({self.section_name.get(s.shndx, s.shndx)}) isn't in the piece")
                continue
            sec, value = where
            w.symbol(s.name, value, s.size, elfwriter.TYPES[s.type], elfwriter.STB_LOCAL,
                     {"DEFAULT": 0, "HIDDEN": 2}.get(s.vis, 0), sec)
        for sec, _, _ in made.values():
            w.section_symbol(sec)
        # globals, in the order clang writes them (sorted by name)
        defs = {s.name: s for s in p.defs}
        comms = {s.name: (s, a) for s, a in p.comms}
        mentions = set(p.mentions)
        for _, relocs, _ in exidx_secs:
            mentions.update(r[2] for r in relocs if isinstance(r[2], str))
        for name in sorted(mentions):
            s = defs.get(name)
            if s is not None:
                sec, start, _ = self._find(made, None, s.addr)
                w.symbol(name, (s.addr - start) | (s.value & 1 if s.type == "FUNC" else 0), s.size,
                         elfwriter.TYPES[s.type], elfwriter.BINDS[s.bind], 0, sec)
            elif name in comms:
                c, align = comms[name]
                w.symbol(name, align, c.size, elfwriter.STT_OBJECT, elfwriter.STB_GLOBAL, 0, elfwriter.SHN_COMMON)
            else:
                w.symbol(name)
        for group, signature in comdat.values():
            group.group = (w.by_name[signature], GRP_COMDAT, group.group[2])
        # relocations
        types = {"R_ARM_THM_CALL": elfwriter.R_ARM_THM_CALL, "R_ARM_THM_JUMP24": elfwriter.R_ARM_THM_JUMP24,
                 "R_ARM_GOT_PREL": elfwriter.R_ARM_GOT_PREL, "R_ARM_ABS32": elfwriter.R_ARM_ABS32}
        for addr in sorted(p.relocs):
            sec, start, _ = self._find(made, None, addr)
            for typ, target, _ in p.relocs[addr]:
                sym = w.by_name[target] if target is not None else sec.symbol
                w.reloc(sec, addr - start, types[typ], sym)
        for sec, relocs, _ in exidx_secs:
            for off, typ, target in relocs:
                if isinstance(target, elfwriter.Section):
                    sym = target.symbol
                elif isinstance(target, tuple):
                    sym = made[target][0].symbol
                else:
                    sym = w.by_name[target]
                w.reloc(sec, off, typ, sym)
        return w

    @staticmethod
    def _find(made, name, addr):
        """The made section holding addr (of the given input section name, or any but unwind index ones)."""
        for (n, _), (sec, start, end) in made.items():
            if (name is None or n == name) and start <= addr < end:
                return sec, start, end
        raise ValueError(f"{addr:#x} isn't in the piece")

    def _local_place(self, s, made, debug, string_at):
        """(section, value) for one of the original's local symbols in the piece, or None."""
        name = self.section_name.get(s.shndx)
        if s.shndx == "ABS":
            return elfwriter.SHN_ABS, s.value
        if name is None:
            return None
        if name == ".debug_str":
            return (debug[".debug_str"][0], string_at[s.value]) if ".debug_str" in debug else None
        if name in debug:
            sec, start = debug[name]
            return sec, s.value - start
        addr = s.value & ~1 if s.type == "FUNC" else s.value
        best = None
        for (iname, _), (sec, start, end) in made.items():
            if iname.startswith(".text") != (name == ".text") or (name != ".text" and iname != name):
                continue
            if start <= addr < end:
                return sec, s.value - start
            if addr == end:
                best = (sec, s.value - start)
        return best


    def _patched(self, p, start, end):
        """The original bytes of [start, end), with relocated places holding the addends."""
        m = self.m
        data = bytearray(m.read(start, end - start))
        for a, rs in p.relocs.items():
            if not start <= a < end:
                continue
            o = a - start
            for typ, target, addend in rs:
                if typ == "R_ARM_THM_CALL":
                    data[o:o + 4] = bytes.fromhex("fff7feff")  # bl with addend -4
                elif typ == "R_ARM_THM_JUMP24":
                    data[o:o + 4] = bytes.fromhex("fff7febf")  # b.w with addend -4
                elif typ == "R_ARM_GOT_PREL":
                    data[o:o + 4] = addend.to_bytes(4, "little")
                elif typ == "R_ARM_ABS32" and target is None:  # against this section: the target, from its start
                    data[o:o + 4] = ((addend - start) & 0xFFFFFFFF).to_bytes(4, "little")
                elif typ == "R_ARM_ABS32":
                    data[o:o + 4] = addend.to_bytes(4, "little")
        return data




def compare(original, relinked):
    """Compare the whole files, section by section (allocated and not), then byte for byte. Returns 0 if identical."""
    secs = []
    for f in (original, relinked):
        with open(f, "rb") as fh:
            data = fh.read()
        lst = {}
        for line in elfmodel.run("readelf", "-S", "-W", f).splitlines():
            mm = re.match(r"\s*\[\s*(\d+)\]\s+(\S+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)", line)
            if mm and mm.group(2) != "NULL":
                lst[mm.group(2)] = (int(mm.group(4), 16), int(mm.group(5), 16), int(mm.group(6), 16), mm.group(3))
        secs.append((lst, data))
    (sa, da), (sb, db) = secs
    bad = 0
    for name, (addr, off, size, typ) in sa.items():
        if name not in sb:
            print(f"{name}: missing")
            bad += 1
            continue
        addr2, off2, size2, typ2 = sb[name]
        x = da[off:off + size] if typ != "NOBITS" else b""
        y = db[off2:off2 + size2] if typ2 != "NOBITS" else b""
        if (addr, size, off) != (addr2, size2, off2) or x != y:
            bad += 1
            diff = next((i for i in range(min(len(x), len(y))) if x[i] != y[i]), min(len(x), len(y)))
            nd = sum(1 for i in range(min(len(x), len(y))) if x[i] != y[i])
            print(f"{name}: original {addr:#x}+{size:#x} @{off:#x}, relinked {addr2:#x}+{size2:#x} @{off2:#x}; "
                  f"first difference at +{diff:#x}, {nd} bytes differ")
    for name in sb:
        if name not in sa:
            print(f"{name}: extra")
            bad += 1
    print(f"{len(sa) - bad}/{len(sa)} sections identical")
    if da == db:
        print("the files are identical")
        return 0
    diff = next((i for i in range(min(len(da), len(db))) if da[i] != db[i]), min(len(da), len(db)))
    print(f"the files differ ({len(da)} vs {len(db)} bytes, first difference at offset {diff:#x})")
    return 1


def patch_section_align(src, dst, aligns):
    """Copy an ELF32 file, changing the sh_addralign of the named sections."""
    with open(src, "rb") as f:
        data = bytearray(f.read())
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    hdrs = [list(struct.unpack_from("<10I", data, shoff + i * shentsize)) for i in range(shnum)]
    for i, h in enumerate(hdrs):
        o = hdrs[shstrndx][4] + h[0]
        name = data[o:data.index(0, o)].decode()
        if name in aligns:
            h[8] = aligns[name]
            struct.pack_into("<10I", data, shoff + i * shentsize, *h)
    with open(dst, "wb") as f:
        f.write(data)


def piece_name(p):
    return f"{p.order:03d}_{re.sub(r'[^A-Za-z0-9_]+', '_', os.path.splitext(os.path.basename(p.unit['object']))[0])}"


def clang_object_parts():
    """.comment, .ARM.attributes and e_flags of an object this toolchain compiles with the game's flags."""
    tools = os.path.dirname(os.path.abspath(__file__))
    tmp = os.path.join("build", "split", "probe")
    os.makedirs(tmp, exist_ok=True)
    src, obj = os.path.join(tmp, "probe.cpp"), os.path.join(tmp, "probe.o")
    with open(src, "w") as f:
        f.write("int probe(int x) { return x + 1; }\n")
    subprocess.run([os.path.join(tools, "cc.sh"), src, obj], check=True)
    with open(obj, "rb") as f:
        data = f.read()
    e_flags, = struct.unpack_from("<I", data, 0x24)
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    hdrs = [struct.unpack_from("<10I", data, shoff + i * shentsize) for i in range(shnum)]
    out = {}
    for h in hdrs:
        o = hdrs[shstrndx][4] + h[0]
        name = data[o:data.index(0, o)].decode()
        if name in (".comment", ".ARM.attributes"):
            out[name] = data[h[4]:h[4] + h[5]]
    return out[".comment"], out[".ARM.attributes"], e_flags


def main():
    if len(sys.argv) > 1 and os.path.exists(sys.argv[1]):
        with open(sys.argv[1], "rb") as f:
            if f.read(5) == b"\x7fELF\x02":  # the arm64 original: tools/split64.py
                import split64
                return split64.main(sys.argv[1:])
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("-o", "--out", default="build/split")
    ap.add_argument("--link", action="store_true", help="link the pieces")
    ap.add_argument("--compare", action="store_true", help="compare the relinked library with the original")
    ap.add_argument("--ld-option", action="append", default=[], help="extra linker option (for experiments)")
    ap.add_argument("--diff", metavar="LIBRARY", help="only compare LIBRARY with the original, section by section")
    args = ap.parse_args()
    if args.diff:
        return compare(args.binary, args.diff)

    m = elfmodel.load(args.binary)
    sp = Splitter(m)
    sp.collect()
    lay = dwarflayout.layout(args.binary)
    sp.debug_slices(lay)
    sp.linker_mapping_points()
    with open(args.binary, "rb") as f:
        whole = f.read()
    debug_data = {name: whole[off:off + size] for name, (off, size) in lay["sections"].items()
                  if name.startswith(".debug")}
    comment, attributes, e_flags = clang_object_parts()

    # the objects keep their original names (ld names a FILE symbol after the object when it has none of its own)
    objdir = os.path.abspath(os.path.join(args.out, "obj"))
    for root, dirs, files in os.walk(objdir):
        for f in files:
            if f.endswith((".o", ".obj")):
                os.remove(os.path.join(root, f))
    objs = []
    for o in sorted(sp.pieces):
        p = sp.pieces[o]
        w = sp.build_object(p, comment, attributes, e_flags, debug_data, debug_data[".debug_str"])
        rel = p.unit["object"]
        os.makedirs(os.path.join(objdir, os.path.dirname(rel)), exist_ok=True)
        w.write(os.path.join(objdir, rel))
        objs.append(rel)
    late = elfwriter.ObjectWriter(e_flags)
    for s, align in sp.late_commons:
        late.symbol(s.name, align, s.size, elfwriter.STT_OBJECT, elfwriter.STB_GLOBAL, 0, elfwriter.SHN_COMMON)
    late.write(os.path.join(objdir, "late_commons.o"))
    print(f"wrote {len(objs)} objects to {objdir}")
    for prob in sp.problems[:30]:
        print("  " + prob)
    if len(sp.problems) > 30:
        print(f"  ... {len(sp.problems) - 30} more problems")

    libdir = os.path.abspath(os.path.join(args.out, "libs"))
    os.makedirs(libdir, exist_ok=True)
    for name, aligns in PATCHED_LIBS.items():
        patch_section_align(os.path.join(os.path.dirname(args.binary), name), os.path.join(libdir, name), aligns)
    out = os.path.abspath(os.path.join(args.out, "libGTASA.so"))
    link_sh = write_link_script(os.path.join(args.out, "link.sh"), objdir, out, objs,
                                [libdir, os.path.abspath(os.path.dirname(args.binary))], args.ld_option)
    if not args.link:
        return 0
    r = subprocess.run([link_sh], capture_output=True, text=True)
    if r.returncode:
        print("link failed:\n" + r.stderr[:4000])
        return 1
    if r.stderr:
        print(r.stderr[:2000])
    print(f"linked {out}")
    if args.compare:
        return compare(args.binary, out)
    return 0


def write_link_script(path, objdir, out, objs, libdirs, ld_options=(), writer="tools/split.py"):
    """The original's link as a script: link.sh [OBJDIR [OUTPUT]]. The objects are named relative to OBJDIR, by their
    original paths (ld names a FILE symbol after the path it's given), so the Makefile links its own object tree
    (pieces and compiled units) with it."""
    import shlex
    cmd = [LD, *ld_options, f"--sysroot={NDK}/platforms/android-24/arch-arm", "-X", "-m", "armelf_linux_eabi",
           "-shared", "--hash-style=sysv", "-z", "now", "-z", "relro", "-z", "noexecstack", "-soname", "libGTASA.so",
           "--exclude-libs", "libandroid_support.a", "-Map", "@OUT@.map", "-o", "@OUT@", f"{PLAT}/crtbegin_so.o", *objs,
           *(f"-L{d}" for d in libdirs), f"-L{PLAT}", *LINK_LIBS,
           "late_commons.o", LIBGCC, "-ldl", "-lc", LIBGCC, "-ldl", f"{PLAT}/crtend_so.o"]
    line = " ".join(shlex.quote(c) for c in cmd).replace("@OUT@", '"$out"')
    with open(path, "w") as f:
        f.write(f"#!/bin/sh\n# written by {writer}\nset -e\nobjdir=$(realpath \"${{1:-{objdir}}}\")\n"
                f"out=$(realpath -m \"${{2:-{out}}}\")\ncd \"$objdir\"\n{line}\n")
    os.chmod(path, 0o755)
    return os.path.abspath(path)


if __name__ == "__main__":
    sys.exit(main())
