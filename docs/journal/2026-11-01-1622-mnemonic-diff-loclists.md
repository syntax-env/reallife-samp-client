# 2026-11-01: idiff.py -m (mnemonic diff) and dwcmp.py --loclists (location-list shapes)

Two techniques behind most of the day's near-miss fixes lived in scratch scripts; they are now options of the
existing tools.

## Done

- **`tools/idiff.py -m`** (`--mnemonics`): aligns our function with the original's by mnemonic only. Registers,
  immediates and offsets are ignored, `.n`/`.w` and the flag-setting `s` of data-processing instructions
  (`movs`/`mov.w`, which follows from whether the registers are low) are folded, and calls (and tail calls) compare
  by callee. Each instruction is printed with its source line on both sides, and a table follows with the
  instructions only one side has per original line (`+N` the original's, `-N` ours, ours attributed to the original
  instruction aligned before them, with our lines in brackets). The summary line adds `by mnemonic: N only in the
  original, M only in ours`; `-l` prints only the summary and the table. An option rather than a new tool: idiff
  already had the alignment, the listing and the static-initializer lookup; only the key and the line columns
  change. The default output is unchanged (checked byte for byte against main's on Weapon.o).
- **`tools/dwcmp.py --loclists`**: each of the function's own parameters and locals as a location-list shape
  (`=N` constants, floats also as `(0.5f)`, registers, `sp+N` slots, `{..}` composites, `const=N` for
  `DW_AT_const_value`, `-` for no location, `[N]` ranges), the original's against ours, printed where the kinds
  differ (`loc!`; `-v` prints all) and summed up as `loclists:NAMES` in the function's line. An option rather than a
  new tool: dwcmp already reads both DWARFs (`tools/locals.py`'s streamed `llvm-dwarfdump` parse) and pairs the
  functions; the shape code sits next to `--frame`'s. The default output is unchanged (checked against main's).
- Documented in `docs/decompiling.md` §4.11 ("Compare the location lists", "Missing code or registers?") and the
  `CLAUDE.md` tool table.

## Learned

- Over every `wip/` draft's non-matching functions (778, the drafts as compiled in the main checkout's
  `build/cc/wip`), 68 have the same mnemonic sequence as the original: registers only. Some are bytes off
  (`CCollision::CameraConeCastVsWorldCollision` 356 against 360; an older `CWeapon::DoWeaponEffect` draft 300
  against 284), the case the option is for.
- `CWeapon::Fire` (`wip/Code/Weapons/Weapon.cpp`, 32 bytes short): 26 instructions only in the original, 10 only
  in ours, among them the original's stores and reloads of `[sp, #0x14]`, the `bUseTimer` spill the draft's first
  comment describes; `--loclists` shows the same story from the DWARF (`pWeaponInfo` r4 against our r9/sp+0x14, `bUseTimer` `const=1` against our `=1 =0`).
- `CVehicle::DoDriveByShootings` (same size, 2 instructions apart): `-m` shows the original's extra `str r0, [sp,
  #0x14]` at line 3747 and `--loclists` that the original's `nAnimIds` starts as `=202 sp+0x14` where ours begins
  with a composite; the draft's `bCanShootFwd = true;` in one branch still leaves our DWARF `const=0` (the original
  has `=0 =1`), so a shape difference doesn't always mean the source differs there.
- Matching `src/` units show location-list differences too: 101 of the 1293 functions in a sample of 60 units
  (`CProjectileInfo::Update`'s `bSuperMissiles`, `=0 =1` against our `const=0` with `bSuperMissiles = ... ==
  VEHICLE_TYPE_PLANE;`). Read them as hints, like dwcmp's renamed locals and macro calls.

## Next

- Run `dwcmp.py --loclists` and `idiff.py -m -l` over the `wip/` drafts in a sweep, as was done for dwcmp's
  first version, and record which shapes paid off as symptoms in `docs/symptoms/`.
- `cbz` against `cmp; beq` (low registers only) still shows up as a difference in `-m`; folding it would need
  pseudo-instructions on one side. Not done: it's rare in the sample and visible in the listing.
