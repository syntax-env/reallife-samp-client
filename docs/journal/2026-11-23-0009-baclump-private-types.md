# baclump's private types in baclump.cpp (#2711)

## Done

- `RpClumpCameraExt`, `RpClumpLightExt`, `rpGeometryList`, `RpClumpCloneStatus`, `RpClumpStreamWriteStatus` and
  `rpAtomicBinary` (`_rpAtomicBinary`) moved from `src/RWMBR/SDK/world/baclump.h` into `baclump.cpp`, after the
  file's macros and before its statics, in the original's order: its DWARF declares them all in baclump.cpp (lines
  96 to 141), ahead of `atomicTKList` (183). `RpClumpLightExt` was the issue's "probably": the DWARF says baclump.cpp
  (103). The header's stray `struct rpAtomicBinary;` forward declaration went too.
- `ClumpLoad.cpp` has its own `rpGeometryList`, after `rpAtomicBinary304`: the original's DWARF has a second copy
  declared there (lines 22-23, after `rpAtomicBinary304` at 13-14), same members.
- No other file uses any of them (`git grep` over `src/` and `port/`); `rpClumpGlobals` stays in baclump.h, where
  the DWARF has it (`baworld.cpp` uses its `sizeof`).
- Both builds identical. 277 objects recompiled per architecture: all but `baclump.o` and `ClumpLoad.o` byte-identical,
  and those two identical with debug info stripped; their types' `DW_AT_decl_file` is now the `.cpp`, as in the
  original. `dwcmp -a --types --inlined --scopes --loclists` and `cuenums.py` unchanged on both;
  `dwarf2h.py --check-src src`: 568/568.

## Learned

- A type only one `.cpp` uses changes nothing but that unit's DWARF when it moves out of a header: every other
  includer's object is byte-identical, since clang emits only the types a unit uses.

## Next

- Other RenderWare headers may carry types the DWARF declares in a `.cpp`: `llvm-dwarfdump --name=T` gives each
  type's `DW_AT_decl_file`.
