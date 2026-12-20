# 2026-10-19: The relink is byte-identical

**Done**

- Wrote `tools/split.py`: one assembly piece per original object (its bytes, symbols, and only the relocations the
  linker needs), assembled and relinked with ld.bfd. **The loadable image is identical to the original's**: all 19
  allocated sections, the program headers and both segments, except `e_shoff` in the ELF header (it points past the
  DWARF). Method and every detail it needed in [source-layout.md](source-layout.md#the-relink).
- Improved object ownership (`elfmodel.py`): data addressed PC-relatively by an object's code is its own (3,095
  anchors); vtables go to the object defining the class's own functions, within link order.
- Improved link order (`units.py`): objects without code go where `.dynstr` has their names, within the window their
  data allows.

**Learned**

- **The full link line**, read off `.dynstr` (ld adds a library's name when it loads it): `-lSCAnd
  libandroid_support.a -landroid -lc -lm -llog libgcc.a -lEGL -lGLESv2 -lOpenSLES -lImmEmulatorJ -lOpenAL32
  -lstdc++ -ldl`. No `--sort-common`.
- **`.dynstr` order is the first-mention order** of symbols across objects, so it checks ownership precisely; the
  hash-ordered `.dynsym` is much less sensitive.
- ld.bfd details that mattered: the RW segment start is rounded down to the relro sections' largest alignment (16 in
  the original; **corrected** above: it's `.data.rel.ro`'s own alignment); unwind sections are sorted by their linked text section; a text section without unwind entries gets
  an `EXIDX_CANTUNWIND`; commons are allocated per object in hash order; a common that a shared library also defines
  takes that library's section alignment, and keeps version 0, only if the library came first.
- GAS 2.25 pads a section's end to its alignment, creates `.text`/`.data`/`.bss` up front, and links every
  `.ARM.exidx*` to `.text`.
- **The `libOpenAL32.so` on the original link line wasn't the APK's** (inferred from `DisabledEffects`: 8-aligned,
  version 0). The relink uses a copy with `.bss` alignment lowered and the common linked after the libraries.

**Decided**

- Pieces are generated into `build/split` (they're the game's bytes, so never committed); `config/units.csv` and
  the tools are.

**Next**

- The Makefile: per-unit build (piece or source), link as `build/split/link.sh`, compare.
- Replacing a piece with compiled code, starting with `Core/General.cpp`; strings in merged sections will need care.
