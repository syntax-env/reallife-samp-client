# TaskCarUtils (#171): ProcessPed's getout slerp goes scalar (same size), DWARF fixes

## Done

- `CTaskUtilityLineUpPedWithCar::ProcessPed` went from 4164 bytes to the original's 4252. Three register and
  scheduling spots are left (the draft's first comment). The getout branch's slerp blend is scalar now, as in the
  original. The unit stays 38/41 and in `wip/`: `GetNearestCarPassengerDoor` (1092/1008) and
  `GetPositionToOpenCarDoor` (904/908) still differ in size, so the unit can't move to `src/` yet.
- ProcessPed follows the DWARF in more places: the four `const 0` flags `bBlendUpToGround`...`bBlendToPosition`
  (lines 2109-2112) are declared, `bIsUpsideDown` is `= false` and set in an `if`, `fTotalTime = 600.0f` feeds the
  blend division, and the bike branch's getin blend is `MIN(1.0f, 2.0f * t)` (one location; `vmovle`, not `vmovlt`).
  `dwcmp --loclists` is clean on ProcessPed except for `fGravityZStep`.
- `GetPositionToOpenCarDoor`: `float fWideVehicleXBlendOffset = 0.0f; bool bRearDoor = false;` make dwcmp clean
  (`bRearDoor` const 0, the leading `=0` entry). The bytes don't change.
- The flags' second stores (at the top of `if (pAnim)`) are a FAKEMATCH, #1277.

## Learned

- **SLP vectorisation of a merge block's phis depends on mem2reg's phi order**
  (`docs/symptoms/slp-vectorised-phis-from-mem2reg-order.md`). The getin and getout branches expand the same
  `RtQuatSlerp` macro. In the original, the getout copy's sine pair has its lanes the other way round
  ({sclFrom, sclTo}). Its quaternions have DWARF locations, which in our build appear only with
  `-fno-slp-vectorize`. Both point to the getout group's phis being in their declaration order there, not reversed.
  A simulation of mem2reg's walk over SROA's real promotion list (from `-debug-only=sroa`'s
  `Rewriting alloca partition` lines, split slices included) reproduced our phi orders. It showed that the group needs
  about four more phi-path allocas declared before it. The four DWARF-only flags, stored outside the entry block,
  are exactly that. Sweeping the stores over every statement position gave the same bytes everywhere outside the
  entry block (and no change after a `break`/`return`, which is dead before SROA).
- The translate-store order after `UpdateMatrix` (z reload before the x/y `strd` in ours) was already there before
  this change. The pre-RA order is z, y, x in both builds, and the post-RA scheduler keeps the reload first. The
  original's line table puts the `=` of those stores at column 12 (2 tabs), which `matNew.GetTranslate().x = `
  doesn't fit. A shorter lvalue is the lead (not decoded).
- Column calibrations for this function: an assignment's store takes the `=` column (2467:27
  `pPed->m_vecMoveSpeed.z =`). 2435's columns fit `fSidePos*pVehicle->GetRight().z` written without spaces.

## Next

- #1277: where the original stores the four flags.
- ProcessPed: the r5/r8/r10 move cycle around cosf/sinf (+0x79a) and the translate-store order. Try the translate
  statements' real shape (column 12) and `fGravityZStep` holding the sum (lines 2452-2468), then
  `-debug-only=regalloc`.
- `GetPositionToOpenCarDoor`'s 883:75 `orr` and `GetNearestCarPassengerDoor`'s branch columns, as before.
