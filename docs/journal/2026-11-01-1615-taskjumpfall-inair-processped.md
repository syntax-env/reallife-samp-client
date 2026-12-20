# 2026-11-01: TaskJumpFall, CTaskSimpleInAir::ProcessPed matches (#175)

## Done

- `wip/Code/Task/TaskJumpFall.cpp`: 202 to 203 of 206 compiled functions matching. `CTaskSimpleInAir::ProcessPed`
  matched, all from the DWARF and the line table's columns:
  - vecStart and vecEnd are `CVector(pPed->GetMatrix().tx, ...ty, ...tz)` and `CVector(..., ...tz - 4.0f)`: the
    DWARF's CVector(x, y, z) inline at 1081 and no operator+ for vecEnd; 1081:47 and 1082:89 are the `tx`/`tz`
    members after `= CVector(` (vecEnd then has no location and its z is computed at the line test).
  - Logic fixes for the port: in the jump branch the BlendAnimation test is a sibling of the GetAssociation fallback
    (1111 and 1114 at the same depth), so a fading glide anim gets blended again; the last branch is `else { if
    (!m_pAnim) GetAssociation; if (...) BlendAnimation }` (1136, 1139: the second test also runs when m_pAnim was
    already set).
  - `if(!bHitGround) {abseil test} else {landing test}` (1186-1209, the order of the lines); `pParent==NULL ||`
    (1251:20) and `m_fEdgeHeading < -1000.0f && pParent` (1259:38), which keep the pointer test instead of a flag
    (new symptom file).
  - The climb-grab force constant is 0x3b378035, `0.008f * 0.35f` rounded in float; a 0.0028f literal is one ulp
    lower (the factors' spelling is unknown).
- `CTaskSimpleJetPack::ProcessThrust`: the drag is `dragDv = 1.0f - ...Magnitude()` (4056) and `SetMoveSpeed(v *
  CMaths::Pow(dragDv, ts))` (4057, the DWARF's Pow inline line); same code.

## Learned

- `CTaskSimpleClimb::ProcessPed`'s 2498 type load: GVN's trace (`-debug-only=gvn`) removes it as a fully redundant
  non-local load; it's not jump threading's available-load scan (`-available-load-scan-limit` changes nothing), and
  casting m_pClimbEnt in the abort condition or at 2498 changes nothing.
- ProcessThrust has a second difference besides the &m_vecMoveSpeed register: both fChange clamps come out as
  `select(eq, dot, 0)` (`vmov s17, 0; it eq; vmoveq`) where the original has `it ne; vmovne s19, 0`. SimplifyCFG
  forms it from `if (GetIsStanding() || bWasStanding) fChange = 0.0f;`; a ternary, `|` or `== true` don't flip it.
- ScanToGrabSectorList: the piece-type switches (3278 with cases 2/3 and 0/1 and a default, 3289, 3294 and 3299
  under the hoisted `!bLaunch || nFatPed > 0` and `nFatPed > 1 || ...` flags, 3363) written as `switch` statements
  grew the function to 2080 bytes; their exact layout isn't found yet.

## Next

- ScanToGrabSectorList's switch layout, Climb::ProcessPed's 12 bytes, ProcessThrust's 4 bytes and the fChange
  selects.
