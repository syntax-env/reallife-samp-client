# 2026-10-19: The Makefile and the first decompiled unit

**Done**

- Pushed the byte-identical relink.
- `Makefile` and `tools/configure.py`: each unit from `src/<source>` when it exists (compiled with `tools/cc.sh`),
  from its piece otherwise; linked with `build/split/link.sh` (now takes the object directory and output) and
  compared. All pieces: identical, about 3 s once the pieces exist. Tested with the partial `General.cpp` from
  `experiments/flags`: it compiles, links and reports the per-section diff; removing it rebuilds just that unit.
  Details in [source-layout.md](source-layout.md#the-build).
- `split.py --diff LIB` compares a library with the original without splitting.

- **The first decompiled unit in the matching build**: `src/Code/Collision/ColLine.cpp` (with partial hand-written
  headers at the original paths). `tools/graft.py` swaps a compiled object's debug info for its piece's;
  `elfwriter.py` gained an object reader and section groups. The library stays byte-identical.

**Learned**

- One original source file name has a space: `Code/FrontEnd/WidgetButtonVCShoot .cpp`.

- The original objects had no `FILE` symbol, but clang writes one; the graft drops it. Every game object lists its
  unnamed `.debug_str` locals before its other locals.
- Declaring `CVector()` without an inline body made `CColLine`'s constructor call it: header shape matters as much
  as source shape.

**Next**

- COMDAT groups in the pieces, before units with inline functions or templates (source-layout.md#next).
- More small units (`ColPoint.cpp`, `Maths.cpp`, ...); `make` reporting which units differ.
- GitHub issues per chunk once that works (ask the user first).
