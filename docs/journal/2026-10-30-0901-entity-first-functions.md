# Entity.o first functions (chunk #125)

- `ARM-Android-NVIDIA/OSWFinalRelease/Entity.o` is link order 429, immediately before `EntryInfoList.o` in chunk
  119 (issue #125). Its original text totals 16,264 bytes, including the startup range.
- Started `wip/Code/Core/Entity.cpp` directly from the original `tools/defsites.py`, `tools/anno.py -l`, and
  `tools/locals.py` output. In source order, `CEntity::SetModelIndex` calls the two virtual functions shown at
  vtable offsets 0x1c and 0x20; `UpdateRwFrame` updates the parent frame when the RW object exists; and
  `UpdateRpHAnim` uses the existing inlined `IsClumpSkinned` and animation hierarchy accessor seen in the DWARF.
- The NDK r15c draft compiles. `funcdiff.py` reports 3/3 functions matching: 26 + 14 + 52 = 92 non-relocated
  bytes. The draft match report grows from 5,759 to 5,762 functions with no losses elsewhere. Clang-format
  21.1.8 checks the draft and both previously changed sources. No FAKEMATCH or original-function fallback was
  introduced.
- The other Entity.o functions remain unimplemented. This partial source stays in `wip/`; these masked function
  comparisons alone do not establish a byte-identical original `libGTASA.so` rebuild. `make diff` still reports
  482/482 source objects matching; `make` reports 0/35 sections identical and fails the whole-file comparison.
  The rebuilt SHA-256 remains `4d918af751110a29827af3dbeaaa1bd791554b55fe4e531617c1dc86c6e00652`.
  See the preceding journal for the corrected `CDecisionMaker` constructor.
