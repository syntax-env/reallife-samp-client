# Camera.cpp: CamControl's DWARF fixes and the PretendPlayerInAGarage block

Part of #1199 (`Nonmatching: Core/Camera.cpp`), stacked on #1296 (itself on #1293).

## Done

- `CCamera::CamControl` stays in `config/nonmatching.csv` (same size), idiff 0.890 to 0.894 with three changes
  `tools/dwcmp.py --inlined` (PR #1295) supports:
  - both garage cameras' `posForCamera += doorDir * -gLenFromDoor;` (the inlined `operator*`'s `f` is -10 in the
    original; the original has no `operator-` there). Same bytes.
  - `WellBufferMe` starts `float DeltaChange = 0.0f; float ReqSpeed;` and assigns both later (its `DeltaChange`
    location lists start with `=0`, out of line and in all inlined copies). Same bytes; every other function of
    the unit still matches.
  - `CVector PlayerPos = ...; CVector PlayerToCrimVector = m_cvecAimingTargetCoors - PlayerPos; CVector
    PlayerToCamVector = Cams[ActiveCam].Source - PlayerPos;` (declaration lines 10016-10018 and the first
    `operator-`'s `v1` at `r11+0x7d8`): crim before cam. This is the 0.004.
- Two more changes the DWARF supports are in comments (`NOT APPLIED`), because the function has to keep the
  original's size for `tools/graft.py` and they don't yet add up to it:
  - `if (m_bIdleOn == false)`: 0.909 (by mnemonic 0.973), 13372 bytes. The line table puts the original's load,
    compare and branch all at the condition's first column (9051:7); `!m_bIdleOn` puts the load one column later.
    It gives the original's block at 10112:3 that normalises PretendPlayerInAGarage. Mechanism checked in the IR
    (`-print-after-all`): see `docs/symptoms/not-vs-eq-false-decides-bool-phi-slicing.md`.
  - In the vehicle garage code, `CVector vecTestExitDirn = pTargetEntity->GetPosition() - PlayerPosition;`. The
    original stores (0, 0, 0) there (`movs r0, #0; strd r0, r0; str r0`), and its `operator-`'s `v1` is the
    `GetPosition()` reference in r3. That's `x - x` folded under `-ffinite-math-only`. Ours reads CenterOfGarage,
    which nothing has set on that path. With both changes: 0.911, 13360 bytes (4 over). Alone: 13344 bytes.

## Learned

- Which way a condition is written (`!x` against `x == false`) changes the order of InstCombine's worklist, and
  with it whether an illegal-width (i8) bool phi web is sliced. A whole region's layout and register assignment
  can follow from that. Probing all 35 other `!x` conditions in CamControl as `x == false` changed nothing.
- Wrapping each statement of the vehicle garage's door/garage centre chain in other nestings
  (`else { if (pZoneLikeAGarage) ... }`, `if (!pZoneLikeAGarage)`) changed nothing either.
- The original's `if (PlayerWeaponMode.Mode != CCam::MODE_NONE && !PretendPlayerInAGarage)` (9983) has columns
  27 and 51, one more than a depth-4 line gives. A depth of 5 fits both, so the statement may sit one block deeper
  than its neighbours (**unconfirmed**; no code change found).

## Next

- To land the two NOT APPLIED changes, the vehicle garage (9286-9387) and ped garage (9740-9881) code has to lose
  4 more bytes. The DWARF keeps both inlined `operator-` of `DoorFront = CenterOfDoorOne/Two - CenterOfGarage`
  (9337/9342, 9784/9789) where ours merges them into one. The ped chain at 9769-9782 has `if (` conditions at the
  same column (12) for `pToGarageWeAreIn` and for the zone test, and is laid out differently. The ped camera
  position's operator* calls (9814/9819/9825/9832) aren't merged the same way either.
