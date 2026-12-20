# 2026-10-20: Code/FrontEnd WidgetMap to WidgetMissionTimers (#53, 6 of 8)

**Done**

- Six FrontEnd units build from `src/`:
  - `WidgetMap`, `WidgetListText`, `WidgetPool`, `WidgetRacing` and `WidgetRaceResults`, all matching.
  - `WidgetMissionTimers`, all matching except `Draw`, which is taken from the original (`config/nonmatching.csv`).
- `onsctime.h` gains `COnscreenCounterEntry::GetColourID` inline.
- **Fixed `tools/graft.py --from-piece`:** a local variable shadowed the list of taken functions, so a taken function
  kept the compiled object's mapping symbols. Earlier taken functions happened to have theirs in the same places;
  `MissionTimers::Draw`'s jump table doesn't.

**Learned**

- `CWidgetRacing` counts its cells as `if (m_nMaxLaps) nCells = 3; else nCells = 2;`, then `if (nCells == 3)`.
  clang folds that test back to `m_nMaxLaps != 0`.
- `MissionTimers::Draw` is the right size, but its counter loop's blocks are placed differently, and `this` stays in
  a register across the loop. Rewriting the loop in equivalent forms gives identical code, and reordering the weight
  switch's cases makes it worse. **Unconfirmed** where the difference comes from.

**Next**

- #53: `WidgetListShop` and `WidgetPlayerInfo`.
