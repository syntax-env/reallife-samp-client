# Vehicles and Audio closing pass: inlined helpers the original lacks, same-line declaration order

**Done** (#2291 and this PR): #1654 (Bmx, boat), #1661 (WaterLevel) and #1501 (Audio 1/10) taken to their
definition of done: each unit's `tools/cuenums.py` list equals the original's, and `tools/dwcmp.py -a --types
--inlined` is down to scheduling hints (local order, location lists) and a few explained items.

**Learned**

- `dwcmp`'s `calls-extra` for `CEntity::GetModelIndex`, `CMaths::Min`/`Max`/`Abs`, `CMatrix::GetRwMatrix` and
  `CPhysical::SetMoveSpeed` almost always means the original wrote the member (`m_nModelIndex`, `m_pRwMat`,
  `m_vecMoveSpeed`) or the macro (`MIN`/`MAX`/`ABS`); most swaps keep the bytes. Where they don't, the original has
  another shape, and the line table says which:
  - boat's damage position: `m_nModelIndex` compared twice gives `ldrh` where the original has `ldrsh`, and the
    original's compare sits on one line, so it is a `switch (m_nModelIndex)` (the switch keeps the `int16`'s sign).
  - Bmx's suspension ratios: `MIN` changes the code, but the line table has the test alone on a line with an `if`'s
    column, so it is an if/else whose branches InstCombine merges into `vmin`.
  - WaterLevel's `CMaths::Max` in `CalculateWavesForCoordinate`: `MAX` in either operand order changes three
    functions; still open.
- Several locals on one line: `DWORD dwFileSize = 0, dwBytesRead = 0;` lists `dwBytesRead` first in the DWARF, so
  the original's listing order on one line is the reverse of the declaration order when both are initialised there
  (AEBankLoader). Uninitialised ones are listed by their first value instead, which the source order doesn't set.
- A local the original lists without a location (`pModelInfo` in `CBoat::SetupModelNodes`, `PlayerPos` in
  `HandleBeachToysStuff`, `bIgnore*` in `RenderTransparentWater`) is an unused declaration; adding it keeps the
  bytes and fixes the inlined copies' entries too.
- Renaming a template's local in a shared header (`OSArray::Realloc`'s `newPtr`, `LIBArray.h`) fixes its
  `inlined-missing` entry in every unit that inlines it, with no byte change anywhere.

**Next**

- WaterLevel's `CalculateWavesForCoordinate` `Max` (13 lines between the shading and highlight statements in the
  original that ours lacks); `AEMP3TrackLoader::LoadTrackLookupTable`'s swap loop has a counter `i` the original's
  DWARF doesn't list.
