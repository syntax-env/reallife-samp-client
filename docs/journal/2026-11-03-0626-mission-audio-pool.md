# 2026-11-03: ProcessMissionAudioEvent matches (#1193)

**Done**

- `CAEScriptAudioEntity::ProcessMissionAudioEvent` matches: two empty labels `case 1037: case 1038: break;` before
  `case 1159:` give the original's literal pool. `AEScriptAudioEntity.o` has no rows left in
  `config/nonmatching.csv` (18/18 functions); the largest partial function left (8652 bytes).
- New symptom: `docs/symptoms/pool-entries-of-one-symbol-hide-from-reloc-order.md`.

**Learned**

- The pool entry the note named belongs to the `ReportFrontendAudioEvent` block several cases share; instruction
  selection's reverse post-order emits it after the first case in the switch's successor list that reaches it.
  `SwitchInst::removeCase` moves the last case into a dropped label's slot, so two labels move 1190 and then 1150 (one
  of the sharing cases) up; one label only moves 1190, which doesn't share the block.
- The relocation order matched from case 56 of the list down, but the bytes only from case 63: three `AudioEngine`
  entries are adjacent, and a (type, symbol) comparison can't see which one moved. `funcdiff` can (the `ldr`'s
  offset). Placements 63-70, 72 and 73 all match; 63 is where the original's line table has a code-less line (746,
  between case 1132's `break` at 745 and case 1159 at 747). The values are unknowable.
- The original's case 1132 body has braces around both branches (rows at 737, 739 and 743).
- With LLVM 14's `llvm-objdump` (this VPS), `tools/emptycases.py`'s `relocs` stops at the first `<$t.N>`/`<$d.N>`
  header and returns nothing, so every placement looks like "no match". Skipping `$` headers fixes it.

**Next**

- #1193 is done. `emptycases.py` could skip mapping-symbol headers and compare with `funcdiff` too.
