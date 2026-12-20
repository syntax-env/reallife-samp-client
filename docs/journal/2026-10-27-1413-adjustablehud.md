# Code/FrontEnd/AdjustableHUD.cpp from source (#44)

## Done

- `src/Code/FrontEnd/AdjustableHUD.cpp`: all 13 functions match (15 symbols with the constructor and destructor
  aliases, 20,120 bytes), with `WidgetIDs`, `PositionIDs`, `nAdjustmentModeFlags`, `m_pInstance`, `bUsedKeyboard`
  and `Draw`'s two function statics. `make` is identical; no `config/nonmatching.csv` entries, no FAKEMATCHes.
- Headers: `AdjustableHUD.h` gets `GetMode`/`GetInstance` inline (confirmed from their copies in
  `MobileMenu::Render`); `Widget.h` gets `GetSprite`/`GetSpriteTextureName` inline; `TouchInterface.h` gets
  `GetWidgetPositionName`/`GetWidgetTextureName` inline and declares `LoadDefaultConfigFile`, `LoadFromFile` and
  `RepositionAdjustableWidgets`; `OS_BASE/LIB/LIBInput.h` declares `LIB_KeyboardPressed`.

## Learned

- The touch layout's coordinates use a 640x448 virtual screen with 30 units cut off wide screens
  (`(W - (IsWideAspect() ? 30 : 0)) / 640`); sizes on screens wider than 1.8 average the two scales. Written as
  macros, the original's repeated call sequences come out exactly.
- The size steps (`SCALE_LARGEST_PHONE` 42 ... `SCALE_SMALLEST` 11.5, the names `Adjustable.cfg` uses) are written
  `x * (IsWideAspect() ? 0.85f : 1.0f)`: clang folds that into a select of `x * 0.85f` and `x`, which is why
  SaveToDisk's pool has `29.0f * 0.85f` (0x41c53334), not `24.65f`. Where a branch hoists the first check, the
  unfolded select of 0.85/1.0 shows instead (Update's line 324).
- EnableButtons' DWARF is there (`tools/locals.py` missed it; `llvm-dwarfdump --name=EnableButtons` finds it), and
  its line table gave the statement order that matched (one assignment per button per line).
- `vecObstruction` is initialised to (0, 0): the original copies the 0.0 constant register into its second half.
- Reproduced quirks: the overlap dialog measures the `HUD_FOT` label instead of the `HUD_OVR` message it prints;
  `GetTopAreaHeight` uses `fScaleX` for the player info widget's height.

## Next

- Nothing left in #44.
