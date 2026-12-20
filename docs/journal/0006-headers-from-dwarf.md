# 2026-10-18: Headers from DWARF

**Done**

- Wrote `tools/dwarf2h.py`, which generates headers from the DWARF: one per original file in `build/dwarf-headers/`,
  mirroring the original tree, with `--check` to compile each and verify `sizeof`/`offsetof` against the DWARF.
  Documented in the new [headers.md](headers.md).
- Result: **1,252 of 1,284 headers compile on their own; 752 of 753 pass their layout checks (14,241 asserts).**
- Compiled the `CMatrix` sample against the generated `matrix.h`: same 20/22 matches as the hand-written class.

**Learned**

- Streaming `llvm-dwarfdump --debug-info` (5 s, 13 M lines) and parsing it in Python takes ~25 s for the whole
  binary, against minutes for pyelftools.
- The DWARF paths are Windows paths with mixed slashes, `..` segments and inconsistent case (`Matrix.h` and
  `matrix.h`); they need normalising and case-merging.
- Three records were built under `#pragma pack`: `CObjectSaveStructure` (pack 2), and RenderWare's
  `TextureListingContainer` and `TextureDatabaseEntry` (pack 1). Inferred from member offsets.
- clang 5 doesn't record the access of nested types, and records the vtable pointer as an artificial member
  (`_vptr$X`) that mustn't be emitted.
- Templates exist only as instances; `CTaskSimple`-style C-with-classes code and RenderWare's C-style
  `typedef struct X X;` both need forward declarations derived from use.

**Decided**

- Generated headers stay generated (`build/`), not committed, until the source-layout decision.
- Template instances become explicit specializations in their own headers (`<template header>.inst/`), with the
  primary templates in `.inst/templates.h`: exact layouts, and no include cycles in most cases.
- Declarations that were in a source file go to `<file>.cpp.h`.
- Nested types are emitted `public`, since the DWARF doesn't say.

**Next**

- Reconstruct template definitions from their instances; that also fixes most of the 32 failing headers.
- Decide the source layout and build system, including whether these headers become the source headers.
