# 2026-11-06: FAKEMATCH #1106: `DrawBackground`'s `backgroundToDraw` is a static; the dead block stays marked

**Done:** `CMenuManager::DrawBackground`: `backgroundToDraw` is declared `static uint8` and no longer assigned, the
missing `bool ScanFinished;` (line 861) is back, and `dir` is the `static int` stepping by -1/+1 it was
(`anim_x -= dir;`). The `BackGroundBox` initialiser and `PrintMap()` stay under `// FAKEMATCH:`, narrowed.

**Learned:**

- `llvm-dwarfdump --name=backgroundToDraw` on both libraries shows a global's attribute order (name, type, file,
  line), as for the other statics; `BackGroundBox` and `ScanFinished` have a local's. That's also why
  `tools/locals.py` lists it `#1` and `BackGroundBox` `#8`, after every static. `tools/graft.py` hid that the draft's
  DIE was wrong; the raw object in `build/cc/` shows it. `docs/symptoms/static-local-listed-first-in-the-dwarf.md`.
- There's no `_ZGVZ...backgroundToDraw` in `.symtab`, so its initialiser was constant or absent.
- `dwcmp --scopes` found the missing `ScanFinished`. `= false` and `= true` give `DW_AT_const_value`, which the
  original lacks, so a constant initialiser is ruled out; the plain declaration is clean. If it had a non-constant
  one or uses in dead code, the binary can't say.
- Line rows: `dir ? 1 : -1` left rows at +0x1e8 to +0x1fc (arm64: +0x26c, +0x278) that the original lacks.
  `docs/symptoms/static-shrunk-to-bool-select-has-no-column.md`. `anim_x += dir` gives an `add`, and doesn't match.
- Forms tried for the dead block, all 45/45 on the unit (armv7) with nothing new from `dwcmp --loclists --inlined
  --scopes --types`: declaration only, stored only, `CRect BackGroundBox;` then assigned, field by field, and a
  constant-initialised static only read by `if (backgroundToDraw == 1) { ... }`. So the DWARF can't choose among them.
  A local in that `if`'s block leaves no DIE at all, so no block or local can show the shape. Refuted: a static stored
  non-constant and read by a `switch` survives (1216 bytes, `DW_AT_location`); a guarded initialiser.
- `PrintMap`'s reference can also be a `case SCR_MAP: PrintMap();` falling into `default:` at the original's free
  line 815 (both builds 45/45, same rows). **Unconfirmed**, no way to tell it from the dead block. `StretchX`'s
  reference can't move there: it has to come before line 785.

**Left:** the rows at +0x86, +0x324 and +0x34c (armv7 only): the original's `StretchX`/`StretchY` load the screen size
at the `if` condition's column (2005:6, 1986:6), which suggests a macro in the condition, where
`RsGlobal.screenHeight` spelled out has two columns. Same code; not changed, **unconfirmed**. Verify: a macro in
`StretchX`/`StretchY`, then `tools/lines.py --obj --cols`.

**Next:** the FAKEMATCH needs a source for what lines 738-772 did; nothing in the binary has it.
