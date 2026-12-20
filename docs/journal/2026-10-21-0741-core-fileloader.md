# Code/Core FileLoader.cpp from source (#126, part 2)

## Done

- `FileLoader.cpp` builds from source, all 31 functions matching: line loading, the atomic and clump loaders, the
  collision file and model loaders (versions 1–4), object instances and car generators, and the collision fixups.
- Headers: `FileLoader.h` has the whole class (with a `friend class CIplStore`, which calls the private instance and
  car generator loaders; friends aren't in the DWARF), `ColTriangle.h` `CColTriangle::Set` and the serialized
  triangle types, `ColStore.h` an inline `GetFirstModel`/`GetLastModel`, `Building.h` an inline `CAnimatedBuilding`
  constructor, `ClumpLoad.h` `RpClumpGtaStreamRead1`/`2`, `cargen.h` `CCarGenerator` and the generator creation.

## Learned

- The collision loaders check each bitfield they copy with `BitfieldError("Bitfield Error:(%s %d) " #expr,
  __FILE__, __LINE__)`. The source reproduces the original's file name and lines with `#line` directives, and the
  expression's spacing with `clang-format off` (symptom `file-line-macro-arguments`). The macro's name is a guess.
- Function order in the object follows first mention: `LoadCollisionFile` names the four model loaders (version 1
  first) before their definitions, so they come right after it; the collision fixups land after the empty
  `SwapEndianness` specializations because `LoadCollisionModelVer4` mentions them first. Writing the functions in
  the original's line order reproduced it.
- The empty `SwapEndianness<T>` functions are global, not weak: explicit specializations, as in `2dEffect.cpp`.
- `GetSlot(i)->field` loses the pool's free-slot test: the null result would be dereferenced, so clang drops it
  (`CColStore::GetFirstModel`).
- New symptoms: `file-line-macro-arguments`, `loop-pointers-not-shared-index`, `struct-read-ldrd-vs-two-loads`;
  additions to `switch-case-order-block-layout` and `condition-chain-sinking`.

## Next

- #126 is complete apart from `wip/Code/Core/FileMgr.cpp`'s `ReadLine`.
- The other `wip/` units (VehicleModelInfo, record, text, messages), then the next chunks.
