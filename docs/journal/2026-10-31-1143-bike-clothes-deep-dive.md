# 2026-10-31: Bike.cpp and ClothesBuilder.cpp deep dive

**Done:** chunk #185's `wip/Code/Vehicles/Bike.cpp` went from 59 to 61 of 69 functions (`PlaceOnRoadProperly` and
`ProcessBuoyancy` match); chunk #147's `wip/Code/Clothes/ClothesBuilder.cpp` stays at 29 of 37 (nothing found; the
leads are below). Chunk #191 (`train.cpp`) was skipped: #884 has it open.

- `PlaceOnRoadProperly`: `CarLengthRear` is negated at its declaration and subtracted where it's used
  (`docs/symptoms/negated-local-folded-commutes-its-users.md`). Evidence: the local has no location in the
  original's DWARF while `CarLengthFront` has one, its `GetColModel()` call starts one column later than the
  front one's, and Reassociate's ranks need its load after the direction and position loads.
- `ProcessBuoyancy`: the clamp in `fBuoyancyFraction`'s denominator is `MAX(...)` (no inlined `CMaths::Max` on
  that line; `docs/symptoms/max-macro-in-a-denominator-commutes-a-later-multiply.md`), and the outer `else` clears
  `bIsInWater`, `bIsDrowning`, `bForceFullWaterCheck` in that order (lines 1649 and 1650 are the second and third:
  the load of `m_nPhysicalFlags` is then hoisted above the branch as in the original).
- DWARF-evidenced shapes with no code change: clamps are `MIN`/`MAX` macros wherever the original's DWARF has no
  inlined `CMaths::Min`/`Max` (ProcessControl, ProcessRiderAnims, DamageKnockOffRider, part of PreRender),
  `fabsf` for ProcessControlInputs' `Forwardness`, ProcessRiderAnims' initial values (`fBlendMult = 1.0f`,
  `fForwardSpeed = 0.0f`, `fReqLeanLeft = 0.0f`) from the location lists' first entries.
- PreRender (3036 to 3080 bytes against 3100, ratio 0.828 to 0.863): `bDoFrontSkidSmoke` starts false (the DWARF
  has it as `DW_AT_const_value 0`: the conditional `= true` became a select and lost its debug value),
  `int32 nExtendToLine = -1, nUseWheelLine;`, and each wheel-line choice is one `||` test (columns 8/52/55: two
  compares in one condition).

**Learned:**

- **Compare the inlined subroutines, not only the locals.** Counting `DW_TAG_inlined_subroutine` origins per
  function in the original and in ours (from `llvm-dwarfdump --name=MANGLED --show-children`) found the macro clamps
  in one pass: Bike's drafts had 21 inlined `CMaths::Min`/`Max` the original doesn't have. It also lists inline
  helpers the original calls where a draft spells them out (`TreatAsPlayerForCollisions`,
  `GetDamageImpulseMagnitude`, `CVector / float` in ProcessControl). Most of these swaps change no code; the one in
  ProcessBuoyancy did. Worth a tool next to `dwcmp.py`.
- **A local's stack offset is a frame-size oracle.** ProcessControl's original frame is 8 bytes bigger; the DWARF's
  stack offsets (`DW_OP_breg13 SP+N`, in location lists too) of every named local are exactly 8 above ours, down to
  `pModelInfo` at sp+64 against sp+56. So the 8 bytes are spill slots below the locals, not a missing local, and only
  register allocation will close it. Adding the DWARF's unused locals (`nBumpWheel`, `nWheelNum` const 0,
  `fForwardSpeed`, `fMoveSpeedMag`) changed nothing.
- **Switch case lines can be read from the jump table.** Map each `tbb` entry to its first line with a line (not line
  0): `PreprocessClothesDesc`'s cases are in source order IGNORE_ADD, IGNORE_REMOVE, EXCLUSIVE_ADD, EXCLUSIVE_REMOVE,
  CUTSCENE_REPLACE, CLOTHES_REPLACE, CLOTHES_TEXTURE, HIDE_CLOTHES (lines 411 to 480), not enum order. Reordering
  the draft's cases that way changed nothing (0.522 either way), so not shipped; the block-order difference is
  elsewhere.

**Leads left:**

- ClothesBuilder `BlendTextures` (all three): the DWARF has `pSrcPixels2`/`pDestPixels2` (and `pSrc2Pixels2`,
  `pTattooPixels2`) declared right after the locks, each in its base pointer's register for the whole function, so
  they're copies that are never advanced; reading or writing through them changes no code. The loop body is three
  tabs deep (columns 22/23 of the reads, aligned `destColour.red   =` style) under a one-tab `for(i=0; i<...; i++)`,
  so there may be a block or an `if` around the body; LSR's separate byte-offset induction variable is still ours.
- ClothesBuilder `CopyGeometry`: the second, increment-only loop declares its own `int32 i` (line 1637, a block with
  `i` const 0); same code as the outer `i`. The original's `mtVerts`, `mtNormals`, `mtTexCoords` live in spill slots
  in the vertex loop (register pressure), not unpromoted arrays.
- Bike `SetupSuspensionLines`: case order 2, 3, 0, 1 puts case 2's phi values before the `tbb` as in the original
  (0.945 to 0.959) but swaps the frame and scale address registers; its case blocks carry no lines.
- Bike `ProcessEntityCollision`: `aOldWheelRatios` is declared at line 4435 in the original (60 lines after the
  other locals, its copy on 4435/4436); the IV registers still differ.

**Decided:** nothing new.

**Next:** the inlined-subroutine comparison as a tool, run over every `wip/` draft.
