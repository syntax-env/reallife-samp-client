# 2026-10-19: Task and event headers (#5)

**Done**

- #5's headers: the task base classes, timers and manager, the event handler and group, and the ~120 event classes
  with their inline bodies, plus what those bodies reach (`CPedIntelligence`, `CPedGroup`, `CPlayerPed`, `CWanted`,
  `CPad`, `CTheScripts`, several task headers' getters). 160 headers pass `--check-src`, 253/253 vtables match, the
  library is identical.
- All 277 in-class event virtuals have bodies that match their out-of-line copies.
- 102 functions of `Events.cpp` that had gone into the header by mistake (see Learned) moved to
  `wip/Code/Event/Events.cpp`, the first file under `wip/`: 92 match, 8 are near misses, 2 need the constructors.
- `tools/vtables.py` reaches classes with only protected virtuals and no virtual destructor; new `tools/virtcheck.py`
  compares in-class virtuals with the original's copies and flags bodies that belong in a `.cpp`.

**Learned**

- **Out-of-line copies don't make a virtual in-class**: virtuals defined in a `.cpp` have them too. Only
  `defsites.py` tells. A check over all headers (emit the vtables, intersect with the out-of-line functions) found
  the 102 event functions and one from #3 (`CVehicle::GetDooorAngleOpenRatio(eDoors)`, fixed on #3's branch).
- A getter's inlined copy may load through the containing object; check the base register before mapping an offset
  to a field (one generated getter was wrong that way and is fixed).
- Two calls that differ in one argument, in an if/else, compile to one call with a select; `if (c) return true;
  return false;` keeps a call's result normalised where `return c;` tail-calls. More in headers.md.
- `extern "C"` on globals in the generated `.cpp.h` files is an artifact (no linkage name for C++ globals).

**Decided**

- Unit code written while doing headers goes to `wip/` until the unit is taken up, in the original's line order.

**Next**

- PRs #210, #211 and #212 (#5) for review; then #6 (audio headers) and the unit chunks; `Events.cpp` has a head
  start in `wip/`.
