# 2026-10-18: Templates rebuilt from DWARF

**Done**

- Decided with the user: **the generated headers are a reference for hand-written headers**, not the source.
- `tools/dwarf2h.py` now rebuilds template definitions from their instances instead of emitting explicit
  specializations. All 12 templates are rebuilt; instantiated with each of the 101 argument lists in the DWARF, every
  instance matches its DWARF layout (588 asserts). Method in [headers.md](headers.md#templates).
- With that and a few smaller fixes, **1,167 of 1,179 headers compile on their own** (from 1,252 of 1,284, which
  counted the 101 specialization headers), and every game header but one.

**Learned**

- Comparing instances settles what depends on a parameter, but only between instances whose arguments can't be
  confused: `int`-like arguments, or two parameters with the same argument (`CPool<CBuilding, CBuilding>`), are
  ambiguous.
- `CPool<T, S>`'s storage is `uint8 StorageType[sizeof(S)]`, found because the array size equals `sizeof(S)` in
  all 28 instances.
- clang sometimes spells a template argument through the instance's own member typedef (`CPool<TxdDef,
  TxdDef>`'s argument is `CPool<TxdDef, TxdDef>::ReturnType` in one unit); the instance's name has the plain spelling.
- RenderWare uses C-style `typedef struct X X;` with the struct defined in a platform header (`skin2/mbr/skinmbr.h`
  for `SkinPlatformData`); using the typedef by value needs that header.
- `ClumpLoad.cpp` has its own copy of RenderWare's `rpGeometryList`.

**Next**

- Decide the source layout and build system, then start curated headers and source.
