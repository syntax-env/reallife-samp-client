# PC forms, wave 22: hud, weapon, audio, cheat, garages, save (#2483, #2484, #2485, #2493, #2494, #2495, #2505)

## Done

Every item of the seven issues tried in Android's source and decided on Android's binary (both builds identical,
`dwcmp -a --types --inlined --scopes --loclists` and `lines.py --cols` before and after):

- **#2483 `CHud::DrawCrossHairs`**: `ch_size_y` as `fScopeSizeMult * SCREEN_SCALE_Y(64.0f)`, the macro defined in
  `hud.cpp` and marked as our name. The column count fits: `\t\t\tfloat ch_size_y = fScopeSizeMult * ` puts the `*` at
  37 and the macro at 39. The other branch's `ch_size_y` (hud.cpp:1049:22, load, convert, divide and multiply on
  one column too) is the same macro, adopted as well. Our rows now have one column per expansion, as the original's do.
- **#2484 `FireOneInstantHitRound`**: dropped the braces round `vBulletPath`/`fDotP`. `dwcmp --scopes` had a
  `nest!` (the original's block also holds the ped branch's block). It's clean now.
- **#2485 `CAEAudioEnvironment::GetPositionRelativeToCamera`**: adopted the translation and dot products in each
  case, `pPlayer` straight in the switch's block, and PC's `if (!pPlayer) { fDistToPlayer =
  AE_MIN_MIKE_DIST_TO_PLAYER; } else { ... }`. The braces fit the rows: test 148, `CamToPlayer` 154. Both forms of
  the constant give the same code (the static is never written). The three DotProducts' call lines now pair with
  the original's (138, 141, 142). Still different: the merged `operator-` keeps the default case's call line where
  the original keeps the first case's (136), and its `v1` has `r5` where the original has none. This was already
  the case before. Same bytes either way.
- **#2493 `CCheat::MayhemCheat`**: one `int i;` for the type loop and the pool walk. The pedestrian loop's `k` is
  the same (the original's `k`, 1790, is directly in the `if` block). `dwcmp` is now OK on both builds.
- **#2494 `CGarages::PrintMessages`**: `GxtChar *pString;` at the top of the timed block. The first two arms do
  `pString = TheText.Get(MessageIDString);` (rows 3214:22 and 3220:22, each a line of its own; the column puts `=`
  with spaces). The third arm keeps the `Get` nested: its call is at 3226:65, on the `PrintString` row. `dwcmp` is OK.
- **#2495 `C_PcSave::PopulateSlotInfo`**: `TempCorruptedMessage = TheText.Get("FEC_SLC");` before the
  `InsertNumberInString`. The column (274:34) puts the `=` without spaces. Also added the other locals the DWARF
  lists: `TextPointer`, `FileDataNotCorrupt = true`, `SlotTimeAndDateString`, `TempSaveDateMonth`, and `tag` in the
  loop body. `FileHandle` is now `= 0` (the original's `=0 r10`), and `slotData` moved into the loop body, after the
  `OpenFile` (the original's block starts with the loop body's first call). `dwcmp` is OK on both builds, the
  local order included.
- **#2505 `CAEPedAudioEntity::Service`**: `bOnBike = true;` as the vehicle block's first statement. `bOnBike` now
  has the original's `=0 =1` on both builds.

## Learned

- When SimplifyCFG sinks common code from two predecessors, the sunk instruction keeps the debug location of the
  first predecessor in the block's predecessor list (the most recently added use). Inlined copies of one header line
  can't be told apart, so their `inlinedAt` (the call line) comes from that predecessor. In
  `GetPositionRelativeToCamera` the DotProducts and the `operator-` are sunk in different rounds, and the order
  flips between them: one comes out with the first case's call lines, the other with the default's. An early
  `return` in place of the `if (pOriginalPosition)` block flips the DotProducts too. No form tried (braces round
  either case, no final `break`) gave both the first case's lines.

## Decided

- A macro the rows show but the DWARF can't name gets a name of ours, marked `name ours, not the original's
  (unconfirmed)`.

## Next

- `GetPositionRelativeToCamera`'s `operator-` call line (136 against ours 106) and its `v1` location: something in
  the original makes the first case's copy win both sinking rounds.
