# Frontend: DrawStandardMenus matches, Frontend.cpp builds from src/ (chunk #56)

## Done

- `CMenuManager::DrawStandardMenus` matches (8980 of 9016 bytes, idiff 0.81, before), so `Frontend.cpp` (45/45
  functions) moved from `wip/` to `src/Code/FrontEnd/` and `make` is identical. The "register allocation only" gap
  was source: logic slips and a misplaced block, found from the mnemonic counts, the line table's columns and the
  hoisted constants.
  - Logic slips: the save slots' `CRGBA(0, 204, 255)` colour is for slots 8/9 when they're *not* the current option
    (`OptionLoop != CurrentOption`, the original's `bne` to the `SetColor`); `if (pMainString) Y += ...` and
    `if (m_nAction == 32) Y += 70.0f;` belong inside the body's `if (m_nAction != 1 && m_szName[0])` (depth 3 by
    their columns); `ArrowPosition` is reset to 0 at the top of each iteration (the original zeroes it on the paths
    that don't set it).
  - Source shapes: the control-method text is an `if`/`else if` chain (its `ldrb` against our switch's `ldrsb`;
    lines 1193/1194/1196/1198); the steering setting's check calls `MobileSettings::Get(MS_SteerType)` with the
    constant (a `[base, #0x68]` load); `!pMainString[0]` (its load is one column further than `pMainString[0] == 0`'s;
    same code).
  - Moving the `Y` statements into the `if` gave the original's preheader exactly (constants in the same order and
    `s` registers): MachineLICM had hoisted `70.0` early because the statement sat in a block the dominator-tree walk
    reaches first. The `ArrowPosition` reset then matched the whole function.
- Moving to `src/` needed two more things for `make`:
  - `DrawBackground`'s `static int dir` (the DWARF's type; it was `bool8`): GlobalOpt shrinks it to a flag but keeps
    the `int` alignment, which puts it at `+4` in `.bss`.
  - The function order: the original emits `StretchX`, `StretchY`, `PrintMap` before `DrawStandardMenus`.
    `DrawBackground`'s lines 731-772 leave no code but declare `backgroundToDraw` and `BackGroundBox` (no locations);
    dead code with those locals that references `StretchX`, `StretchY` and `PrintMap` in that order stands in for
    it, marked FAKEMATCH (cleanup issue #1106).

## Learned

- A 36-byte shortfall with the same instruction count (2533 against 2534) was mostly narrow/wide encodings from other
  registers; counting mnemonics (ignoring registers) first separated the few real differences (`bleq`, `ldrb` against
  `ldrsb`, `cmpeq`) from the allocation noise.
- The preheader's hoisted constants are an oracle for where statements sit
  (`docs/symptoms/licm-hoist-order-shows-a-statements-nesting.md`); a loop-carried spill where the original zeroes
  a register on some paths is a missing per-iteration reset (`loop-local-reset-each-iteration.md`); an `int` static
  shrunk to a flag keeps its alignment (`static-int-shrunk-to-bool-keeps-its-alignment.md`); an inline getter called
  with the constant instead of the equal variable (`inline-getter-called-with-the-constant.md`).
- Corrected: the 2026-11-01-0113 entry's reasoning that each `movs r0, #0xff` "carries its own line, which a
  rematerialised copy of one hoisted instruction would not": a rematerialised copy at a block's start shows the line
  of the statement it's in (ours did too); the alpha constants weren't the cause.
- The original mixes `if (` and `if(` (line 1167's `if(` puts the condition at tabs+4), and indents `case` labels, so
  depth from columns needs one calibration per region.

## Next

- #1106: find the original's shape for `DrawBackground`'s lines 731-772.
