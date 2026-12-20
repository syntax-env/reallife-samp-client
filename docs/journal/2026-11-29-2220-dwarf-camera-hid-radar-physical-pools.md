# 2026-11-29: DWARF of Camera, HID, Radar, Physical and Pools

**Done.** Brought five units' locals, scopes and inlined calls closer to the original's DWARF (`dwcmp --types --scopes
--loclists`), with both builds still identical:

- `Camera.cpp` (36 to 31): `Process_1rstPersonPedOnPC` and `Process_M16_1stPerson` have their bodies in a block of
  their own (the first as bare braces, the second as the `if (GetIsTypePed())` body instead of an early return);
  `GetBoatLook_L_R_HeightOffset` returns early from an `else` (`nModelIndex = 0` at the start); `SetZoomValueCamStringScript`
  and `CameraGenericModeSpecialCases` return early so their locals are at function scope; `Process` uses
  `TestTempRight` where it had `Right` and the other way round, and declares `Right` first; thirteen tuning values
  (`StartTransition`'s `fTest*`, `USE_BIKE_TRANSITION_SPEED`, `maxTimeForAnyCam`, `clampTrans`, `TOPDOWNANGLE`...)
  are statics.
- `HID.cpp` (20 to 0): the static wrappers index `m_pInstance[currentInstanceIndex]` themselves (the original has no
  `GetInstance` inlined anywhere in the unit); `GetMappingByName`'s counter is `int ndx`.
- `Radar.cpp` (16 to 12): `pWidgetRadar` is declared in the `if` condition (its own block) in `DrawRadarMap`,
  `DrawRadarSprite` and both of `ShowRadarTraceWithHeight`'s tests, the alpha as a `?:` on one line;
  `SetMapCentreToPlayerCoords` and `RemoveMapSection` return early.
- `Physical.cpp` (10 to 6): `ApplyFriction`'s two sets of `TEST_*` values are statics; one `uint16 j` for the three
  wheel loops in `ProcessCollision`; `CheckCollision_SimpleCar` walks with a `while`; `ProcessEntityCollision`'s body
  is a block.
- `Pools.cpp` (8 to 2): the `Get*`/`Get*Ref` accessors use the pool pointers directly.

**Learned.** A local that the original has at function scope with no location, while ours holds a constant, is a
static that GlobalOpt folded: clang scopes static locals to the function whatever block declares them
(`docs/symptoms/a-function-scope-local-with-no-location-is-a-folded-static.md`). A block that only holds other blocks
is dropped from the DWARF (its children are hoisted), so a block in the original whose only local sits in the
condition of an `if` is the `if (T *p = ...)` form.

Re-indenting a block (the extra braces) makes clang-format wrap long lines elsewhere, which moves rows; the two
sums in `Process_1rstPersonPedOnPC` and `Process_M16_1stPerson` are kept on one line with `clang-format off`.

**Left.** `CamControl`'s five and `Process`'s `InterpolatorNotInitialised` folded statics (their values aren't in
the binary); `LookRight`'s `fpClipInCar` (at function scope in the original although its `else if` body has code) and
its `GetBoundBoxMax` call; `Process_DW_PlaneCam1`'s `theCameraRoughDistToGround`/`nearClip`; `Process_DW_HeliChaseCam`'s
`continue` form (it changes the code); the multi-declarator lines whose DWARF listing order is reversed in ours
(`AlphaStep, AlphaMultiplier, ...`); most location-list shapes. `DrawEntityBlip`'s `entity_dir` block (two nested
blocks with no visible source).
