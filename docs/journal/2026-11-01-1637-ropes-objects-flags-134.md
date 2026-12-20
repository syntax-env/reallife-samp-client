# 2026-11-01: CRope::Update's objects test, one flag per model; the reload still open (#134)

**Done:** a second pass over `wip/Code/Core/Ropes.cpp`'s `CRope::Update` (the chunk's last function). Still 19/20,
still 5464 bytes of the original's 5468, still in `wip/`; two source-shape fixes the line table supports:

- The objects test's last group is `(bPickUpObjects4 && WONG_DISH) || (bPickUpObjects5 && KMB_ROCK) ||
  (bPickUpObjects6 && KMB_PLANK) || (bPickUpObjects7 && KMB_BOMB)`: lines 917-920 each hold one model test (the
  `MI_` global's load at column 60, as on line 915's `(bPickUpObjects2 && (pObject->GetModelIndex() == ...))`), and
  only 917 has a flag test (column 28). The draft had all four models under `bPickUpObjects4`, leaving 5-7 used only
  by the outer test. Same behaviour (case 3 sets 4-7 together), but one branch now has the original's sense
  (`cmp #1; bne`); symptom file `docs/symptoms/flags-always-set-together-each-guard-one-term.md`.
- `if (pVehicle->WinchType == 0)`: 834:24 is ten columns after the condition start (834:14), so no `!`. Same code.

Measured with a register-blind instruction diff (difflib over `tools/lines.py` mnemonics, registers and immediates
blanked, `bl`/`blx` equated): 0.9197 -> 0.9203. With immediates kept (except stack and PC offsets) and the literal
pools compared, no constant differs. Everything before the pickup switch (line 785) agrees.

**Learned:**

- Walking the whole line table (predicted column = ours minus three per indentation level, as ours indents four
  spaces and the original one tab) finds only spacing differences elsewhere: `while(i--)`, `if(pVehicle && (`,
  `if ( (bPickUpObjects1 || ...) && !m_pWinchCarriedObject)` (904:147), `if ( (!bPickUpRCTiger) || (... == 564) )`
  (831:14/831:32), `(!pPed->IsPlayer())` inside line 875, `if ( (!bUpdatedThisFrame) && ...)` (512, 995). Also line
  741/743: `DoControlsApply()` is inlined at 741 and `CTheScripts::bEnableCraneRelease && CPad::GetPad(0)->
  CraneReleaseJustDown()` starts at 743:10, five tabs deep; the release condition spans two lines (same code).
- The reloads drive the register allocation: a compiler barrier right after the switch (experiment only) makes case
  2 reload the member, lifts the agreement to 0.926 and keeps -2566 (ConstantHoisting's base) in a register through
  the vehicle loop as the original does. A barrier before the switch or before the ped test is worse.
- `-debug-only=jump-threading`: the first JumpThreading pass threads the switch's merge block (`if (bPickUpCars)`,
  cost 0) and the merge after the vehicle block (cost 0), then case 7 into the objects test (cost 3); so the
  original's IR must differ before GVN, not in a pass threshold. Blocking that threading by IR surgery (lifetime
  markers on an escaped alloca in the merge block) moves too much else to tell.
- Original vs ours DWARF: `bPickUpCars`'s const-1 range starts in case 3's block in ours but in the case 4/6 tail
  (0x4134b8) in the original, and `bPickUpObjects1` is const 0 there (its case 4 DBG_VALUE dropped). Both follow
  from the original tail-merging cases 4 and 6 (their last copy is `movs r5, #0` there, not in ours): register
  allocation again. Case 3 falling through into `case 1: bPickUpCars = true;` gives the same bytes.

**Not it:** `bPickUpCars && !m_pWinchCarriedObject` (adds a real test), `-memdep-block-scan-limit=4..40`, a barrier
before the switch or before the ped test.

**Next:** the source shape behind the reloads in case 2's ped test and case 7's objects test (the merges after the
switch not threaded before GVN, or something that makes line 738's value unavailable after the switch without leaving
code); the draft's first comment has the details.
