# 2026-11-04: arm64, Code/Core wave 6 (Entity, QuadTree, ControllerConfig, Init_overlay)

**Done:** five more functions match arm64, each checked on both builds (armv7 stays at every function matching,
`make` and `make ARCH=arm64` identical). No unit links yet: each of the four still has functions left.

- `CQuadTreeNode::InSector` (#1856): its inlined `CRect::DoesIntersect(const CRect &)` (Rect.h:169, one line) is the
  negated tests joined by `||`, `if (left > r.right || right < r.left || bottom > r.top || top < r.bottom) return
  false; return true;`: the member loads sit at the members' columns (14, 33, 52, 67) and the branches at the `||`s
  (20, 38, 56), with all four failures going to one `return false` block. The `&&` form tail-duplicated a `return` per
  test on arm64. Its other users (IplStore, ColStore, Radar) are unchanged on both builds.
- `CControllerConfigManager::AffectControllerStateOn_ButtonDown` (#1848): `CurrentPedState` is `= const 0` in the
  DWARF; declaring it `= NO_STATE_YET` (still unused) changes arm64's block layout to the original's (the shared
  argument setup of the two calls after `if (PlayerDriving == true)` is hoisted above the test).
- `CEntity::PreRender` (#1850): `switch (m_info.nType)` instead of `switch (GetType())` (the line table has no
  inlined getter there; `docs/symptoms/arm64-switch-on-the-bitfield-keeps-the-raw-byte.md`), and
  `CBaseModelInfo::IncreaseAlpha` tests `m_alpha < 239` with the increment as the then-branch (BaseModelInfo.h:220
  test, 222 increment at the `+=` column; `cmp #0xef; csinv lo`).
- `CPedStats::LoadPedStats` (#1863): the DWARF has `CurrentPedStat = const 43` (`PEDSTAT_NUM`, never used) and a
  `uint32 i` (3169) as the index: arm64's `umull`/`umaddl` (ours multiplied a 64-bit enum index).
- `ValidateVersion` (#1863): the loop is a `while (i < 128)` with `i = 0` at the declaration and `i++` before the
  `Seek` (line 484 then 485: arm64 computes `i + 1` before the call).

**Found, not fixed (leads for the next pass):**
- `CQuadTreeNode::FindSector(const CVector2D &)`: an IR experiment (`docs/decompiling.md` §5) matches when the
  `centreX`/`centreY` computations stay in the entry block in source order (MachineSink then sinks them in order);
  ours has InstCombine sink them into the `m_Depth != 0` block, which reverses them (centreY first). Moving centreX's
  instructions before centreY's in the sunk block also matches. Source not found: the nested-return shape the line
  table shows (`if(` without a space, returns at depth 3, `ChildIndex = -1` const), `if (m_Depth != 0) {...} return
  ChildIndex;`, a second `x >= centreX` test, `&&` forms: none keeps them unsunk. `ForAllMatching` and
  `GetAllMatching` inline it (same register differences), so the three are one fix.
- `CControllerConfigManager::GetControllerSettingTextKeyBoard`: matches when the inlined
  `GetControllerKeyAssociatedWithAction`'s zexts and GEP come before the `ActionText` memset in the IR (the original
  keeps the entry's address in one callee-saved register instead of `this`, `Action`, `ArrayToEnter`). The memset is
  at 3947:16, the `<` of `for (i = 0; i < 50; i++)` with `i` declared at 3944 (`= const 0`); declaring `i` early alone
  doesn't move the GEP. `LoadSettings`: the original sign-extends `FileHandle` again before the loops (GVN didn't see
  a dominating `sxtw`); the line table puts the `Seek`/`ReadEndian` at depth 3 and the loops' locals at depth 2,
  `FileIsValid` is `= const 1`; flattening the `if`s that way didn't change it.
- `CEntity::ModifyMatrixForTreeInWind`: the original computes `CWeather::Wind < 0.2f` before the `sinf` call (kept in
  `w21`) and selects the constant after it; the `?:` at 1876:23 seems to come first on the line, but writing it first
  loads the constant before the call too (worse). `GetIsBoundingBoxOnScreen`: one `add x20, x19, #8` placed before
  `Invert` in the original (after it in ours). `CreateEffects` not looked at.
- `CWeaponInfo::Initialise` (Init_overlay): the original merges `m_fAccuracy`/`m_fMoveSpeed`'s two `1.0f` stores into
  one 64-bit store and keeps `m_nReqStatLevel`'s separate (lines 4531/4532); ours pairs the first two.
- `CPopulation::LoadCarGroups`: only two zero-initialised registers swapped (`w19`/`w25`: `carsingroup` and the
  loop counter); swapping `end = 0`/`carsingroup = 0` doesn't change it (the DWARF: `start = const 0`, `end` no
  location). `cHandlingDataMgr::LoadHandlingData`, `CCamera::Init`: not looked at.
- Not looked at: Collision (#1807, 14), Physical (#1853, 12).
