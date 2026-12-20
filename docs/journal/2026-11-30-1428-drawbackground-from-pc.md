# 2026-11-30: DrawBackground's dead block from the PC executable (#1106)

**Done.** In `CMenuManager::DrawBackground` (`src/Code/FrontEnd/Frontend.cpp`), the invented dead block
(`CRect BackGroundBox(StretchX(0.0f), ...); PrintMap();`) is replaced by the code that the PC 1.0 executable still
has (`gta_sa.exe`, `0x57b750`):

- `CRect BackGroundBox;`, default-constructed (the `0x49742400`/`0xc9742400`, +-1e6, stores at `0x57b7ac`);
- `if (backgroundToDraw) switch (backgroundToDraw) { ... }`, which sets the box per background with
  `StretchX(256.0f)` before `StretchY(256.0f)` (`0x57b7d2`-`0x57b846`; `0x5733e0` is StretchX and `0x573410` is
  StretchY);
- `if (CurrentScreen == SCR_MAP) PrintMap();` after the `DrawRect`.

PC writes `backgroundToDraw`, a static at `0xba8298`, from a switch on `CurrentScreen`. Android doesn't: its static
is never written, so GlobalOpt folds it to 0 and the switch leaves no code, as the original's lines 738-772 leave
none. Because the frontend emits functions in the order it first references them, the calls still give the original's
function order (StretchX, StretchY, PrintMap, DrawStandardMenus). Both builds are identical; on both targets
`funcdiff` gives 45/45 for the unit, `dwcmp -a --loclists --inlined --scopes` reports `OK` for `DrawBackground`, and
`cuenums --brief` reports nothing.

**Learned.** The PC executable has the code that the mobile build compiled out, and that code explains the
function-order references. The "only read, never written" case of the static, which the old comment left open, is
the one that fits.

**Next.** The PC keeps the map scale and offsets around `PrintMap`, and it draws the background sprite. Android's
line table has no room for either (774-779 are free).
