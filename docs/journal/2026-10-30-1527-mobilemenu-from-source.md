# 2026-10-30: MobileMenu.cpp from source, chunk #47 done

**Done**
- `Code/FrontEnd/MobileMenu.cpp` (75 KB of code, 282 functions, not started before) builds from `src/`, and `make`
  stays identical. 281 of the 282 functions match. The 282nd, `KeyboardControlsScreen()` (C2), is the same size and
  is in `config/nonmatching.csv`: ours stores the three CRects before the SelectScreen constructor's 29-byte memset,
  the original after. The optimised IR already has the original's order, so this is instruction scheduling.
- How it was done: a skeleton (every class from the reference `MobileMenu.cpp.h`, the globals and the data) went
  to six forked helpers, one per segment of the source (downloads/input/MenuScreen, SelectScreen and the confirmation
  screens, KeyboardControlsScreen, the settings and save/load screens, FlowScreen and the main menu, MobileMenu).
  Each worked in a scratch copy of `src/`. Their merged drafts gave 270/280. Six more helpers then took the
  undrafted or unfinished functions, one each: the four `Render`s left as stubs, SelectScreen's
  `Update`/`Render`/`SettingSelection::HandleInput`, and `FlowScreen::Render` (4372 bytes). All of them matched.
- What `make` needed once every function matched:
  - `SetupDataDownload`'s zero stores in line-table order (`TotalDownloadSizeMB` before `TotalDownloadPayloadMB`).
    Their GOT slots, and the instructions using them, were swapped, which funcdiff can't see.
  - `MenuSelection::HandleInput` defined in the class. While it was only declared it was the key function, the
    vtable wasn't emitted, and `MenuSelection::Render` came out in another place.
  - `FlowScreen::Render`'s `pieceU` declared non-`const`, as the DWARF types it, so it isn't a named local symbol.
  - One FAKEMATCH, a no-op `(void)Japenese;` in `LanguageScreen()`. It reproduces the original's function order,
    English then Japenese then French (see below).
- Headers:
  - `MobileMenu.h` now has `MenuScreen` (vtable checked: 1/1), `TextAlign` and all of MobileMenu's members. It
    befriends the screens; how the original gave them access is **unconfirmed**.
  - `MobileSettings.h` gets its inline accessors.
  - `GenericGameStorage.h` befriends `SaveSelectScreen`.
  - `Vector2D.h`: `CVector2D::Normal()` returns a unit-length copy. The old perpendicular body had no user and was
    wrong.
  - `LIBArray.h`:
    - `Add` copy-constructs with a placement new, as `SArray` does. MappingStruct's copy needs it.
    - New bodies for `OSArray`'s copy constructor, `Pop` and `Last`.
- `tools/dwarf2h.py`: the hand-written header check now includes `<new>` before its `#define class struct`
  prelude, as it already did for `<math.h>`. With `LIBArray.h` (and `SArray.h`) including `<new>`, libc++'s
  templates broke under the macros. The check is now 551/551; it was 544/551 before.

**Learned** (symptom files in `docs/symptoms/`)
- Function order follows the first reference at codegen, before optimisation. A declared-only virtual makes a base
  class's vtable (and its inline virtuals) come later. The language callbacks needed a reference that leaves no code.
- A ternary in a call's arguments, where the original duplicates the whole call (or picks a reference's address
  early). Rewriting it as an if/else with two calls matched.
- Clang speculates cheap compares ahead of loads in `&&` chains: try every operand order.
- A clamp belongs to the function the line table puts it in: `DownloadThread` line 487, not the inlined
  `SetPercentage`.
- The helpers' other findings, not filed:
  - `(double)0.1f` in a double compare.
  - Aggregate initialisers instead of element-wise array stores (FlowScreen::Render's constant hoisting).
  - `x -= a * C` comes out as `vmul` by `-C` then `vadd`.
  - A file-static bool only ever set to `true` is shrunk by GlobalOpt (`cmp #1`).
  - A string used by only one function is promoted into that function's literal pool, so single-segment drafts
    differ until the other users exist (already in §4.10).

**Next**
- The FAKEMATCH: find what referenced `LanguageScreen::Japenese` early. A cleanup issue is proposed in the PR; it
  couldn't be created from the session.
- `KeyboardControlsScreen()`'s scheduling.
- `MenuSelection::HandleInput`'s body (`{}`) is **unconfirmed**: it is never emitted.
- So are `YesNoScreen`'s default `hasBack = true` and the local declarations of the OS_AND/MobileMenuImpl
  functions.
