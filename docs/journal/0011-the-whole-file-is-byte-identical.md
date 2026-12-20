# 2026-10-19: The whole file is byte-identical

**Done**

- The user chose a 1:1 file over accurate debug info: the relink now reproduces **all of `libGTASA.so`**, DWARF,
  `.symtab`, `.strtab` and section headers included (identical SHA-256). Method in
  [source-layout.md](source-layout.md#the-relink).
- Replaced GAS with `tools/elfwriter.py`, which writes the pieces as ELF objects directly.
- `tools/dwarflayout.py` finds each compile unit's slice of every debug section; `split.py` copies the slices into
  its object, with `.debug_str` rebuilt per object from the offsets its DIEs use.
- Pieces are split into the original objects' **input sections**, recovered from ld's `$d` mapping symbols, and
  ownership in the data sections is now per input section.
- `tools/zipmember.py` fetches one file from a remote zip by range reads; `tools/fetch-thirdparty.sh` uses it for
  the Windows NDK's `libgcc.a`.

**Learned**

- **ld.bfd writes a `$d` at the start of every input section without mapping symbols** of its own
  (`elf32_arm_output_arch_local_syms`), in link order, into `.symtab`'s last group. Clang never emits mapping
  symbols in data sections, so these 5,110 symbols are a map of every game object's data input sections, and of
  their order within the object. That's a far better ownership oracle than anchors alone: it found one wrong anchor
  (`.rodata` `0x618e38`).
- An unwind section whose entries were all merged away still gets its `$d`, at the next entry's address; one of
  them (`osw.o`'s `.text.startup`) sits on crtbegin's entry.
- The original was **linked on Windows**: its libgcc debug info (two compile units, two strings) only matches the
  Windows NDK r15c's `libgcc.a`. Its code is the same as the Linux NDK's.
- The order of compile units in `.debug_info` is the link order, for all 715 game objects (now what `units.py`
  uses). ld writes a `FILE` symbol named after the input path when an object has none, so objects are linked by their
  original relative paths.
- An output section's alignment is its inputs' largest: the 16 that rounds the RW segment down comes from
  `.data.rel.ro`, not from a 16-aligned first input (corrects the entry below).

**Decided**

- Debug info and symbols come from the original, per object (source-layout decision 4).

**Next**

- The Makefile: per-unit build (piece or source), link as `build/split/link.sh`, compare.
- How a decompiled object takes its piece's debug slices instead of its own.
- GitHub issues per chunk, once the build can check a unit (ask the user before creating them).
