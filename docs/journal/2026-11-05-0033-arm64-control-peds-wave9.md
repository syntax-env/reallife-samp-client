# 2026-11-05: arm64 for Control and Peds, wave 9 (#1809, #1878, #1882, #1884)

**Done:** `Ped.cpp`, `PlayerPed.cpp` and `PedFight.cpp` link from source on arm64 (rows dropped from
`config/nonmatching-arm64.csv`); `carctrl.cpp` 131 -> 136/138 functions on arm64. armv7 and arm64 `make` identical;
every changed function still matches armv7. No header changes.

- Ped `AddWeaponModel` (4 bytes short): `if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV && weaponId == 344) { if
  (pWeapon->m_pWeaponFxSys == NULL) ... }`. Line 6260's `&&` is at column 52, right after
  `GetWeaponType()==WEAPONTYPE_MOLOTOV` written without spaces, and 6262 is a nested `if`
  (`docs/symptoms/arm64-cheap-second-test-keeps-two-address-computations.md`).
- Ped's `.eh_frame` (every function matching): `~CEventSoundQuiet`'s COMDAT FDE goes where the first function that
  references it is defined. `PlayFootSteps` now follows `DoFootLanded` (DWARF lines 4761 and 4649)
  (`docs/symptoms/arm64-first-referencing-definition-sets-comdat-fde-order.md`). The FDE comparison: graft our object
  onto the piece (`tools/graft.py`), list both objects' FDEs by relocation target, drop the COMDATs the piece doesn't
  keep, and compare the order. The pieces pad FDEs to 8 bytes and ours to 4, which doesn't matter.
- PlayerPed `KeepAreaAroundPlayerClear` (registers only): each product reads the forward vector first,
  `(GetForward().x * (vecPosition.x - GetPosition().x)) + (GetForward().y * (...))`. Line 4051 has the `.y` load at
  column 43, its `*` at 45 and the `-` at 62.
- PedFight `KillPedWithCar`: the bonnet's arms both start with `GetMoveSpeed()` (`GetMoveSpeed() + 0.1f * R + ...`), so
  SimplifyCFG hoists the products and `m_vecMoveSpeed.x`'s load as the original does
  (`docs/symptoms/arm64-hoist-needs-both-arms-to-start-alike.md`). No columns confirm the then-arm's spelling; the hoist
  can't happen otherwise.
- carctrl:
  - `PickNextNodeForPlayer`, and `PickNextNodeToChaseCar`'s first spot:
    `TimeToLeaveLink = TimeToLeaveLink + TimeToGetToNextLink` (columns 60/76/98; `+=` loads the right side first).
  - `SteerAICarWithPhysics`: `LastTimeNotStuck` and `LastTimeMoving` in two statements (lines 6824/6825 and
    6835/6836).
  - `SteerPlayerWhilstCruising` and `SteerAICarWithPhysicsFollowPath`:
    `SpeedMultiplierBend = 1.0f - (1.0f - SpeedMultiplierBend) * (1.0f - DistanceToLink / 40.0f)` (line 8145's
    columns 30/38/69/86 fit exactly with two tabs).
  - `GenerateOneRandomCar`, five changes:
    - The car-count tests are `TotalCarsOnMap >= (CCarCtrl::MaxNumberOfCarsInUse * LocalCarDensityMultiplier * ...)`
      (lines 824/826: a qualified name's column is its qualifier's).
    - The on-screen deletes are three `if`s (1606/1607, 1612 with `|| bTopDown`, 1619).
    - `SetStatus(STATUS_PHYSICS)` comes before `DrivingMode = ...` in three places (the inlined calls' lines 1697,
      1743 and 1798 come first; only the constants' registers show it).
    - `float OldLaneOffset, NewLaneOffset;` (the BMX test's selects).
    - `DistOldLinkToOldNode` before `OurDistToOldNode` (line 1394 loads OldLink).

    The lane-offset products are also written `OldDirY * OldLaneOffset` as on line 1431 (no code change).

**Learned:**
- A cheap compare after `&&` gets folded into the previous test's block by SimplifyCFG and split again at ISel.
- Where a COMDAT's FDE goes depends on where the function that first references it is defined.
- Constant registers (`mov w9, #0x18` before `mov w10, #2`) give away the source order of two stores the scheduler
  keeps in the same order. The inlined calls' `DW_AT_call_line`s confirm it.
- Clang gives a qualified name's load the qualifier's column.

**Left:**
- carctrl `PickNextNodeToChaseCar`: one `and x9, x9, #0x3ff` / `mov w14, #0xe` schedule swap in the distance test of
  line 5972. The line's columns (76/146/286) fit our expression with `)*(` and `)+(` unspaced, so the shape is ours.
- carctrl `GenerateCarCreationCoors2`: #819's FAKEMATCH; arm64 is 44 bytes short. Not worked.
- Not worked this wave: Gangs `ChooseGangPedModel` (an x22/x23 tie), EventHandler `ComputeDraggedOutCarResponse`
  and stuntjump `Update`.
  - EventHandler: the original's sunk store at 0x51c has four unconditional predecessors (StealCar 1364, the two
    EnterCar arms 1371/1375, DestroyCar 1382). The switch default and the SMART_FLEE else-if's false arc bypass it to
    the `pLeaveCar` test, so SinkThenElseCodeToEnd's join had at most one conditional predecessor when it ran. Find
    which source shape gives that join.
  - stuntjump: see the 1955 journal's IR lead (a 10:1 weight).
