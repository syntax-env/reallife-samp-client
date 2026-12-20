# 2026-11-02: dwcmp --inlined leads in nonmatching.csv's game rows (one logic fix, DWARF fixes)

## Done

Followed the leads that `tools/dwcmp.py --inlined --loclists` (PR #1295) found in the inlined calls of
`config/nonmatching.csv`'s game rows. Before changing anything, each lead was checked against the original's code
(`tools/anno.py`, `tools/lines.py --cols`, `tools/locals.py`). All six objects build identically. No row in
`config/nonmatching.csv` changes: open PRs #1287, #1288 and #1290 rewrite the notes of these rows or the rows next to
them.

- **Logic fix:** `CEventHandler::ComputeChatPartnerResponse` (inlined into `ComputeEventResponseTask`, #1208) now
  calls `GetRandomNumberInRange(3, 7)`, as the DWARF's constant `min`/`max` say. The draft guessed `(2, 5)`. The
  result is unused, so only the `rand()` call is left and the bytes don't change. The header comment no longer lists
  it as a guess.
- `CGroupEventHandler::ComputeResponseLeaderExitedCar` (#1275) and its sibling `ComputeResponsLeaderQuitEnteringCar`
  are **not** logic bugs. The code adds `i * 500 + 250` to the random part in both builds. Ours wrote
  `i * 500 + R(250, 750)`, the original has `R(-250, 250)` and another 500, so the values are the same. The source now
  reads `(i + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250)`. Where the other 500 goes is
  **unconfirmed**: `(i + 1) * 500` and `i * 500 + 500` compile alike.
- `CAEFrontendAudioEntity::AddAudioEvent` (#1191): 47 against 49 is **not** a bug. dwcmp paired case 47's inlined
  `SetAudioEvent` (original line 707) with our case 49's, because our case order differs from the line table. The
  original's cases 47 and 49 set 47 and 49 (`movs r4, #0x2f` / `#0x31` before the shared tail), as ours do. See
  Learned for what the case order showed; it is written up above the switch.
- `CAnimManager::BlendAnimation` (both overloads, #1189): `CMaths::Min(-0.05f, -delta * blend)`.
  `CBike::SetupSuspensionLines` (#1234): `CMaths::Max(0.4f, z - fMinPos)`. The DWARF has the constant as `v1`. The
  bytes are the same; dwcmp's inlined-call difference is gone.
- `CStreaming::MakeSpaceFor` (inlined into `ProcessLoadingChannel`, #1225): `deleted` is `const 0` over the whole
  function in the original. It is now `bool deleted = false;`, never assigned, and the loop tests
  `!RemoveLeastUsedModel(0x20)` directly. Same bytes; dwcmp is clean on both functions.
- `CBirds::Update` (#1221): declared the DWARF's unused `CVector CamPos;` (line 876, no location) and put
  `CandidateCoors` before `DesiredSpeed`. The missing local and the order difference are gone. ATan2's `y` (original
  without a location, ours `d12`) and `Type` (original `const 1`) are left: the instructions are the same apart from
  the known commuted vmul (#1287's note explains that one).

## Learned

- **A `const=` difference in an inlined call's parameter is often a different split of the same arithmetic, not a
  wrong constant.** `R(250, 750)` vs `500 + R(-250, 250)`, `R(0, 20000) + 30000` vs `R(30000, 50000)`
  (`StreamCopModels`), `3 - R(0, 6)` vs `-R(-3, 3)` (`StreamPedsForInterior`). Check the code's add before calling it
  a logic bug. It is also sometimes a mispairing: two copies of the same inlined call in different cases, paired by
  order (AddAudioEvent).
- **AddAudioEvent's case order:** put in the line table's order (44, 45, 101, 47, 48, 49, 50, 51), case 50's second
  request is scheduled as in the original. That is the difference the nonmatching row describes, and with it every
  instruction aligns. But the last literal pool's order changes, and the function becomes 12 bytes shorter (an `ldr`
  instead of an `ldr.w`, two `nop`s fewer). The original's pool lists the constant-pool entries in reverse order: it
  gives the IR block order at ISel as 16, 46, 50, 49, 48, 47, 101, 45, 27, ... 38, 51, 41. That is the draft's source
  order. So in the original something moved those case blocks after source order: 45 to 50 come out reversed, as if
  each was inserted after case 46 in turn. Which pass does that is unknown. (Corrected 2026-11-02 06:36: the pool
  follows the switch's case list, not the block order; SimplifyCFG's `removeCase` reorders the list when it drops
  the empty cases 21-26 and 39. See `2026-11-02-0636-aefrontend-case-list.md`.)
- dwcmp `--inlined` leads in matching functions that this PR didn't touch:
  - `CPedGroups::Process`: the DWARF gives `iDecisionMakerType`'s sentinel as 20, the draft's is -2. The comparison
    is threaded away, so the code doesn't show it.
  - `CStreaming::PossiblyStreamCarOutAfterCreation`: the inlined `CVehicleModelInfo::GetFlag`'s `flag` is `const 0`
    where we pass 1, and the code tests bit 0 (mask 1). The original's `GetFlag` probably takes a bit index
    (**unconfirmed**; check its inlined copies with `tools/inline_code.py`).
  - `ComputeResponsLeaderQuitEnteringCar` has the same range as LeaderExitedCar and is changed here.
    `CGroupEventHandler::ComputeFleePedResponse`'s `(3000, 6000)` vs `(0, 1000)` looks like a mispairing (the
    function matches).

## Next

- `CPedGroups::Process`'s sentinel (20) and `GetFlag`'s parameter: small DWARF fixes in matching functions.
- AddAudioEvent: find what moves case blocks before ISel. Compare the line-order variant's `-print-after-all` block
  order with the pool's.
