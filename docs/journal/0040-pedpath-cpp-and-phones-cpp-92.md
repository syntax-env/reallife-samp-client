# 2026-10-19: pedpath.cpp and phones.cpp (#92)

**Done**

- `Code/Control/pedpath.cpp` (5 functions, the grid route search with its blockades) and `phones.cpp` (21) build
  from source; the library is identical with 81 units from source. Neither has a reference source (re3 is taken
  down, gta-reversed doesn't have them); both were written from the disassembly, the line table and the DWARF's
  locals.
- New headers: `Control/pedpath.h`, `Animation/AnimManager.h`, `Animation/List.h`; `CAnimBlendAssociation`'s
  layout and flag, blend and callback members; `CPhoneInfo` and `CPhone` in `phones.h`. `CPad::EnableControlsPhones`
  and `DisableControlsPhones` are inline (`Pad.h` lines 818 and 819 in the DWARF).
- Two cleanup issues for the FAKEMATCHes in `phones.cpp`: `CPhoneInfo::Update`'s case order (#233) and
  `FindNearestFreePhone`'s declaration order (#234).

**Learned**

- `funcdiff.py` ignores where relocations point, so a function can be OK while its literals name the wrong static.
  `make` caught two: the statics' `.bss` order (first reference, so `gPhoneInfo` is defined after the callbacks)
  and `CPhoneInfo::Initialise`'s store order. Compare `llvm-objdump -dr` of ours and the piece.
- Four more symptom rows: the relocation targets above, a float field in a core register (how the field is reached),
  a constant one ULP off (`28.0f * 0.85f`), and a search loop's first pass forwarding a stored value.

**Next**

- More unit chunks: `Pipes (2/2)` (#64) and the remaining `Code/Control` chunks.
