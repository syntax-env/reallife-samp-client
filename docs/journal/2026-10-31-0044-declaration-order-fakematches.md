# 2026-10-31: the declaration-order FAKEMATCHes come from mem2reg's processing order

**Done:** investigated the FAKEMATCHes that declared locals against the DWARF (#814, #812, #809, #804, #802, #532,
#706, and the older #219, #234, #446). Fixed in source, with every local in the DWARF's declaration order: #814
(script4.cpp, case 886's loop), #812 (skinmbr.cpp), #446 (AEPedAudioEntity.cpp `Service`), #234 (phones.cpp), #219
(accident.cpp) and #532 (AEPedSpeechAudioEntity.cpp, wip). Added `tools/m2rorder.py`, which simulates the order and
searches for the alloca population that gives a wanted one.

**Learned:**

- The phi order of a loop's variables comes from LLVM 5's mem2reg (fed by SROA's first run), which is deterministic:
  SROA passes the promotable allocas last-declared first, mem2reg removes the quick-path ones (single store that
  dominates the loads, or single block) by moving the list's last entry into their slot, and inserts the others'
  phis at the front of their blocks. So the order depends on how many quick-path allocas there are and where, and a
  declaration swap only stands in for the real difference. The fixes found: an initialiser on a declaration (a
  second store takes a local off the quick path: `fForwardSpeed = 0.0f`, `fDistance = 0.0f`, and the DWARF's lines
  agree, e.g. `fForwardSpeed` declared on 459 and assigned on 462), a temporary built from components instead of
  copied (a copied `CVector` temporary is split into three quick-path allocas), and locals the DWARF lists but the
  source lacked (skinmbr's four morph target locals, dead code on lines 789-819). Details and the tool in
  `docs/symptoms/mem2reg-phi-order.md`.
- #219's and #532's issues took the DWARF's *listing* order for the declaration order (§4.11): `tools/locals.py`'s
  declaration lines gave the order that matches (#532's source already had it).
- Host `qsort`: the Windows NDK r15c `clang.exe` imports `qsort` from `msvcrt.dll` (import table). The MSVC-style
  preload (`experiments/host-qsort/msqsort.c`) fixed none of #532, #706, #802, #804, #809, #812, #814 with the
  DWARF's order. Running `clang.exe` under wine was refused by the session's permission checks; still to do.
- The simulation reproduced SROA's real phi orders in the functions and blocks checked (script4 once its copied
  temporary, split in SROA's first run, was counted with `--split`).

**Decided:** skinmbr's dead morph target code is a reconstruction (marked unconfirmed in its comment, not FAKEMATCH):
the four locals are in the DWARF, and only their being assigned in more than one block is pinned down.

**Next:**

- #809 (`SaveVehiclePool`, wip): needs two more quick-path allocas declared after the passenger loop's counter (or
  two of `SlotNo`, `pVehicle` and the inner `PassengerNumber` on it), per `tools/m2rorder.py --search 7,8`; no
  source shape found yet.
- #804 (AnimBlendUpdate stack slots) and #706 (`GetHeadAndFootPositions` stack slots): frame layout, not phis; the
  allocas that survive keep their order through SROA, so look at what the inliner moves to the entry block and at
  stack colouring. #802 is block placement. None changed with the preload.
- Run the Windows `clang.exe` under wine (once permitted) on `Automobile.cpp` to settle the preload.
