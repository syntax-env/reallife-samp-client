# 2026-10-19: string literals merge again; uvanim, WeaponInfo (#18, #198 1/2)

**Done**

- `tools/split.py` writes a piece's string literal sections as mergeable `.rodata.str1.1` sections again, so ld
  merges a compiled unit's literals with them as the original link did (`docs/source-layout.md#next`): the relink
  stays identical, 85 pieces have one, and `CIniFile::LoadIniFile` builds from source (its tail-merged `""`), which
  empties `config/nonmatching.csv`.
- `Code/Weapons/WeaponInfo.cpp` (its weapon names table shares 16 strings with earlier objects) and
  `RWMBR/SDK/plugin/uvanim/rpuvanim.cpp` and `stdkey.cpp` (RenderWare's UV animation plugin) build from source; the
  library is identical with 73 units from source. #18 is done; #198 still has `WeaponEffects.cpp`.
- New partial headers: `uvanim/rpuvanim.h`, `tool/dict/rtdict.h`, `plugin/matfx/rpmatfx.h`, `plcore/babinary.h`, and
  RenderWare macros (`RwFreeListAlloc`/`Free`, `RwMatrixSetIdentityMacro`, `RwStreamWriteChunkHeader`).

**Learned**

- ld.bfd merges string sections in place: each object's surviving strings stay at its position (45 separate string
  runs in `.rodata`), dropping only duplicates of earlier ones and suffixes of others. A section that isn't plain
  `.rodata.str1.1` shows itself by padding before it (`OSWrapperInt.o`'s 16-aligned `"AppThread"`).
- `RwMatrixSetIdentityMacro` on an uninitialised local `RwMatrix` stores flags of -1 (`undef | flags` folds to all
  ones): `CreateDummyAnim`.
- A static function with two call sites stays out of line where one call site gets inlined: `CreateDummyAnim` is
  called from both branches of the dictionary lookup, and the calls merge after inlining was decided.

**Next**

- `WeaponEffects.cpp` (its 3.7 KB `Render`), `AudioEngineInit_overlay.cpp` (#42); more small chunks.
