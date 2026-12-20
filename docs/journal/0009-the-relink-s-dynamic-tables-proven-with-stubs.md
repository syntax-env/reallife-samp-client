# 2026-10-18: The relink's dynamic tables, proven with stubs

**Done**

- Decided with the user: byte-identical means the **loadable image**.
- Wrote `tools/elfmodel.py`: a model of the original for splitting (sections, symbols, object ownership of every
  address, calls through the PLT, GOT references, dynamic relocations).
- Linked one stub object per original object, holding only its symbols, and got the original's `.dynsym` order
  exactly (all 22,025 symbols).

**Learned**

- The original was linked with **ld.bfd** (2.25.51.20141117), not the NDK's default gold, against **android-24**
  stubs, with `--exclude-libs libandroid_support.a`, `-z now -z relro`, SysV hash. `libgcc.a` comes before
  `-lImmEmulatorJ`.
- `.rel.plt`, the GOT and `.rel.dyn` all follow `.dynsym` order, and `.dynsym` follows from each object's symbol
  names in link order. Most of the 7,801 PLT entries are the game's own functions (default visibility).
- Getting the order right needed accurate data ownership: 560 vtables are anchored to the object defining their
  class's functions, and weak data to its first user.

**Next**

- The splitter: real pieces with bytes and relocations, relinked into an identical loadable image.
