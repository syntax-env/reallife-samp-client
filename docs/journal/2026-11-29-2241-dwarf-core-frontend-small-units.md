# 2026-11-29: DWARF of nineteen small Core and FrontEnd units

**Done.** Brought the locals, scopes and inlined calls of 19 Core and FrontEnd units closer to the original's DWARF
(`dwcmp --types --scopes --loclists`). Both builds are still identical. The changes, by kind:

- **The original's names.** The original's names for locals ours had called something else: `ndx`, `Result`,
  `pOldNode` (the `Flush`es keep the old node), `size`, `nNumQueuedMessages`, `fExtraSpace`, `RectUVs`, `pMobileDB`.
  Its typedefs: `Int32` in the quad tree's loops, `int` in `PruneReferences`, `CheckReferences` and `CLoadMonitor`,
  `int32`/`int16` in `CTimeCycle::CalcColoursForPoint` and the `Interp*` helpers, and `const` on `InterpValFloat`'s
  `f` and `CWidget::SetScissor`'s `send`.
- **Counters at function scope.** Declared before their loop, as the original does: `CRopes`' `C` (five functions),
  `CDirectory::FindItem`'s `i`, `CHud::Shutdown`'s `i`, `Menu_ClearSlots`'s `SlotIndex`, `CPtrList`'s `pNode`, and
  `CGame::InitialiseWhenRestarting`'s `i`.
- **Early returns.** Where the original's locals are at function scope: `UpdateStatsWhenFlying`,
  `SCCloudSaveStateUpdate`. Hoisted declarations: `RegisterReference`'s `pEntity`,
  `InitialiseChangedLanguageSettings`' `MissionTextToReload`.
- **Condition declarations.** `if (T *p = ...)` where the original's widget or player pointer has a block of its own:
  `CHud::DrawHelpText`, `DrawAfterFade`, `CWidgetPlayerInfo::Draw`, `CTouchInterface::SetupSteeringMode`.
- **Locals the original doesn't have.** `RepositionAdjustableWidgets` indexes `m_WidgetPosition` in place, and
  `CHIDKeyboard::InternalIsReleased` returns from each branch with no `state`. `SetFontProps` calls `GetWidget` again
  instead of keeping it in a local. Two folded statics in `TimeCycle.cpp`: `TUNNEL_EXTRA_COLOUR` and
  `GreyValuesDuringDay`.

**Learned.** Every call of `CTouchInterface::CreateTapMeterWidget`, `SetupLayoutObjects` and `SetupSteeringMode` that
deletes a widget is a single row (one line, one column) with no inlined `DeleteWidget` in the DWARF, so the original
used a macro there. Its name isn't in the binary, so ours still calls the function.

**Left.** `TimeCycle.cpp`'s count doesn't drop (5), but its typedef and `const` differences are gone.
`FindTimeCycleBox`'s two nested blocks, `CLoadMonitor`'s abstract-only `a` and most location-list shapes are also left.
