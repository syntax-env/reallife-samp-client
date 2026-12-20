# 2026-10-31: sweep for cbz blocked by a pending dbg.value

**Done**

- Scanned every compiled `wip/` draft (69 objects) and the `src/` objects with `config/nonmatching.csv` entries for
  non-matching functions where ours has `cbz`/`cbnz` and the original `cmp rN, #0` + `beq`/`bne` (aligned as
  `tools/idiff.py` does, plus an alignment-free count of both forms). 28 functions; the inventory is below.
- `wip/Code/Task/TaskBasic.cpp` (#166), from the line table: `CTaskComplexDieInCar::ControlSubTask` (a
  `pReturnTask` local, the timer test in its own `if` at line 634 with no extra `IsSet()`), `CreateSubTask` (the
  DIE_IN_CAR case as an if/else on `IsDriver`, one constructor per branch at lines 694 and 698, as the DWARF's two
  inlined constructors say), `CTaskComplexSequence::CreateNextSubTask(pPed, int&, int&)` (plain mode first, clones at
  depths 2 and 3, one `pNextSubTask` return) and its inlined copy in `CTaskComplexUseSequence::CreateNextSubTask`.
  TaskBasic 635 -> 641 of 685.

**Learned**

- The pattern alone doesn't point at a debug value: both TaskBasic hits were the draft's shape (an extra test that
  the original's inline already does, a missing if/else). `tools/lines.py --cols` first, then the dangling
  `dbg.value` (`docs/symptoms/cbz-blocked-by-a-dangling-dbg-value.md`, extended). Per PR #949's finding, only
  constant or argument `dbg.value`s can split a compare from its branch (CodeGenPrepare moves instruction ones next to
  their definitions).
- The pure instances (nothing else differing) are all in files other sessions hold: `CCarCtrl::CreateConvoy`
  (carctrl), `CTrain::ReadAndInterpretTrackFile` (train), and close to it `nvGetSystemCapabilities` (OSWrapperInt,
  #32 claimed; also a loop increment order and a register swap) and `CTaskSimpleGangDriveBy::ProcessPed` (TaskAttack,
  #165 held by another contributor).
- `CTaskComplexUseSequence::CreateFirstSubTask` (TaskBasic): the original's `cmp r4, #0; itt ne; ldrne; addsne; beq`
  comes from its null test of `p` branching to the block that returns `p` (so it if-converts with the
  `m_iProgress2 != -1` test); ours jumps to the shared `return NULL` block and keeps `cbz`. Every instruction of the
  original's test is at 6368:5, which looks like one merged branch (FoldBranchToCommonDest); `if (p && ...)`,
  nested `if`s and a `pTaskUseSequence` block (the DWARF has one at 6372) didn't change it. **Unconfirmed** which
  shape gives it. Our IR (`-mllvm -print-after-all`): the `p` test and the `m_iProgress2 != -1` test both branch to
  the return block, but SimplifyCFG's FoldBranchToCommonDest doesn't merge them (probably because the
  `m_iProgress2` GEP has a second use, `SetProgress`'s argument, and a bonus instruction must have one use), so
  Value Propagation later replaces `p` with NULL on the `p == NULL` edge and that edge joins the `return NULL` block.
  The original's merged `select`-like test (`itt ne` and one location for all of it) suggests the two tests were
  merged before that.

**Inventory** (ours `cbz`/`cbnz` against the original's `cmp #0; b`; "other" is the number of differing aligned
instructions besides the pattern, from the scan; files marked * are held by other sessions or pull requests)

| other | function | unit | note |
|---|---|---|---|
| 1 | `CCarCtrl::CreateConvoy` | carctrl* | the vehicle type test; the only difference |
| 6 | `CTrain::ReadAndInterpretTrackFile` | train* | Node's dbg.value |
| 9 | `nvGetSystemCapabilities` | OSWrapperInt* | line 490's `findDataString` result test; also a loop increment order, a register swap |
| 22 | `CTaskSimpleGangDriveBy::ProcessPed` | TaskAttack* | `GetWeaponInfo` test (the original if-converts it with `itt ne`), `m_pTargetEntity` test |
| 66 | `CAnimManager::LoadAnimFile` | AnimManager* | case 4 (a constant dbg.value from `SetCompressed(false)`, PR #949) |
| 72 | `CBmx::ProcessAI` | Bmx | float register swaps and a block order too |
| 81 | `CTaskComplexDestroyCar::CreateFirstSubTask` | TaskAttack* | draft far off |
| 97 | `CCam::Process` | Camera* | |
| 108 | `CCarEnterExit::GetNearestCarPassengerDoor` | TaskCarUtils* | |
| 142, 377 | `CTaskSimpleUseGun::SetMoveAnim`, `CTaskComplexKillPedOnFootArmed::CreateSubTask` | TaskAttack* | |
| 165 | `CPlayerPed::ProcessWeaponSwitch` | PlayerPed* | |
| 275 | `CRadar::DrawEntityBlip` | Radar* | |
| 276, 316 | `CTaskSimpleInAir::ProcessPed`, `CTaskSimpleClimb::ScanToGrabSectorList` | TaskJumpFall | both directions; far off |
| 286 | `CTaskComplexSeekEntity<T>::Serialize` | TaskSeekEntity.h* | a stub (133 of 364 instructions) in every user |
| 473 | `CPed::ProcessEntityCollision` | Ped* | |
| 538 | `RpTriStripMeshQuick` | bameshop | far off |
| 604, 829 | `CBike::ProcessRiderAnims`, `CBike::ProcessControl`, `DamageKnockOffRider` | Bike* | |
| 835 | `CEntity::IsEntityOccluded` | occlusion | far off |
| ~ | `CFileLoader::LoadScene` | FileLoader_overlay | far off (switch layout) |
| ~ | `CTrain::ProcessControl` | train* | |
| 1643, 1809 | `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`, `CMenuManager::DrawStandardMenus` | TaskPlayer*, Frontend* | |
| 12 bytes | `CTaskComplexUseSequence::CreateFirstSubTask` | TaskBasic | see above |

The reverse (the original's `cbz` against our `cmp #0; b`) with sizes within 10 bytes: `CStreaming::RequestModelStream`,
`CTaskSimpleFight::GetAvailableComboSet`, `CTaskSimpleDie::ProcessPed` (TaskBasic: bitfield tests as `ldrb`/merged
`tst` where the original loads the word and tests each bit), `CTaskSimpleDuckToggle::ProcessPed`,
`CTaskSimpleIKManager::ProcessPed`, `CAEPedSpeechAudioEntity::AddSayEvent` (block layout), `CTaskSimpleInAir::ProcessPed`,
`CPathFind::DoPathSearch`, `CTaskSimpleFall::ProcessFall`.

**Next**

- The held files' instances, by their sessions: `CreateConvoy` first (nothing else differs).
- `CTaskComplexUseSequence::CreateFirstSubTask` (above).
