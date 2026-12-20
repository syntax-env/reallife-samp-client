# 2026-10-18: Build decisions and the unit list

**Done**

- Decided with the user: **the source tree mirrors the original; the build fully splits the original and relinks it,
  always byte-identical (like GBA decomps); a Makefile drives it.** Written up in the new
  [source-layout.md](source-layout.md).
- Wrote `tools/units.py`, which lists the 734 objects linked into `libGTASA.so` in link order, each with its source,
  language, area and code ranges, into `config/units.csv` (committed: it's metadata about the original build).

**Learned**

- The symbol table has a `FILE` symbol per input object (715 game objects, 19 NDK), followed by its locals; the ARM
  mapping symbols among them locate its code.
- **The symbol table's order isn't the link order**: it lists objects with static constructors first. `.text` holds
  every object's `.text.startup` first, then the main code in link order, starting with `crtbegin_so`. Placing the
  67 objects without code by their variables' addresses, every data section is in the same order, which confirms it.
- The OS wrapper (with the NVIDIA helpers), OpenAL Soft and mpg123 are each one unity-build object under
  `Code/Android/`.
- Visual Studio renamed a second `MemoryMgr.cpp` to `MemoryMgr1.obj`; one source is `WidgetButtonVCShoot .cpp`, with
  a space.
- The original link: GNU ld (bfd) from GCC 4.9, SysV hash, no build ID, standard NDK layout; it links the system
  `libstdc++.so` although the code uses libc++ headers.

**Next**

- Prove the relink with the original's pieces before building the Makefile around it.
