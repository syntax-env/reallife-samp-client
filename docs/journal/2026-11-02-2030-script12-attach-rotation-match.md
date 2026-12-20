# 2026-11-02: ProcessCommands2300To2399 matches; script12.cpp fully from source (#1198)

Session: ai_2.

**Done**

- `CRunningScript::ProcessCommands2300To2399` matches from source (6448 bytes), so `script12.o` has no rows left in
  `config/nonmatching.csv` (12/12 functions). In case 2361 (attach an object to a vehicle), `CentreVec` is now set
  member by member instead of with `CVector(...)`. The rotation's `TempVec.x`/`.y` stores now come out in the
  original's order.
- New symptom: `docs/symptoms/member-wise-vector-fixes-neighbour-store-order.md`.

**Learned**

- The row's note had already ruled out reordering the rotation statements, a DEGTORAD-like macro and a struct copy
  of the position. The fix was in the *other* vector's statement. The original's DWARF gives `CentreVec` no
  location, so the DWARF doesn't decide between the two forms either way.

**Next**

- Nothing left in #1198.
