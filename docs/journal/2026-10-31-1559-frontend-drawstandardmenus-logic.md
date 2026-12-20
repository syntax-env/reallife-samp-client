# Frontend: DrawStandardMenus follows the original's logic (chunk #56)

## Done

- `CMenuManager::DrawStandardMenus` (the only function of `wip/Code/FrontEnd/Frontend.cpp` left): 8144 to 8980
  bytes of 9016, idiff ratio 0.48 to 0.81, the frame now 0x250 as in the original. Fixed, from the binary, the DWARF
  and the line table:
  - no `pEntry` local (the DWARF has none): every use spells `aScreens[CurrentScreen].m_aEntries[OptionLoop]`, which
    gives the original's per-mention GOT loads hoisted into the preheader;
  - `starting_count` (no location in the DWARF, line 1012) is set before the loop from
    `aScreens[CurrentScreen].m_aEntries[0].m_nAction == 1` (line 1013, hoisted value) and the position reset tests
    `OptionLoop == 1 && starting_count == 1`;
  - the save-slot block: `tempOptionLoop`, the cloud tests written out (`IsCloudSlot` is `const 0` in the DWARF and
    is declared, `= false`, at the block's top), `GetNameOfSavedGame` only in the `else` (the empty-slot path still
    runs the length check and `GetSavedGameDateAndTime`), and the empty-slot fallback sets `ArrowPosition =
    StretchX(40.0f)` (it was `MenuOptionTextSpace`, a `const 30` in the DWARF);
  - mission packs test the `id` byte and convert the name into `gGxtString`; `m_nY` is copied only when there's none;
  - the ON/OFF options are `if`/`else` pairs with two `TheText.Get` calls each (the `TheText` GOT count, 66), in the
    original's case order; `m_PrefsMarketing`'s is one line per arm (columns 71 and 34);
  - logic slips: the anti-aliasing option reads `m_PrefsAntiAliasingDisp`, the helper-text resets test
    `CurrentScreen == 27 || CurrentScreen == 4` (not `CurrentHelperMessage`), the `Disp` member is the left operand
    of those comparisons, the arrow's `CRect` is `(ArrowPosition, y - StretchX(5), StretchX(32) + ArrowPosition,
    y + StretchX(47))` with `y` the screen-height scaled `m_nY`, `PIXELSPERLINE` (29, unsigned) scales the line count,
    and `sMenuEntry::m_Unknown10` is signed (`ldrsb`, `src/Code/FrontEnd/Menus.h`).

## Learned

- Counting each global's GOT loads in a function against ours counts its mentions in the source
  (`docs/symptoms/got-load-count-is-the-mention-count.md`): it found the missing `pEntry`-less spelling and the
  if/else ON/OFF pairs here.

## Next

- Only register allocation is left in `DrawStandardMenus` (the original has `this` in r8 and spills `OptionLoop`;
  ours swaps them), see the draft's first comment.
