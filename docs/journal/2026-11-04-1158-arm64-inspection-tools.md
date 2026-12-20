# 2026-11-04: idiff, anno, locals and funcdiff on the arm64 binary

## Done

- `tools/elfmodel.py` loads `lib/arm64-v8a/libGTASA.so`. It reads RELA relocations (`.rela.dyn`, `.rela.plt`; the
  value is symbol + addend, a RELATIVE's target) and bfd's AArch64 PLT: a 32-byte header, then 16-byte entries in
  `.rela.plt` order, each checked against the slot its `adrp`/`ldr` loads. It also maps `$x` code and decodes A64
  `b`/`bl` calls. Code ranges come from `config/units-arm64.csv`. Before, the model crashed with
  `KeyError: '.rel.plt'` while building, so every tool that loads it failed on arm64: `idiff.py`, `anno.py`,
  `locals.py`, `lines.py`, `dwcmp.py`, and `funcdiff.py`'s renamed static initializer lookup.
- Data ownership past the DWARF's variables and local symbols (`_refine_data_ownership`) and the GOT/PC-relative
  scans stay Thumb-only. They're skipped on arm64, where `tools/split64.py` has its own model.
- The arm64 cache is `build/.cache/elfmodel-arm64-*`. armv7's cache name is unchanged, and its old caches still load
  (the new attributes are properties), so nothing needs deleting.
- `tools/armdis.py` (used by `anno.py`, `idiff.py`, `switchcases.py`) decodes A64 with capstone. For the original it
  follows `adrp` + `add`/`ldr`/`str` to the GOT slot, symbol, string or float constant, names `bl`/`b` targets
  through the PLT, and undoes ld's erratum 843419 veneers (reusing `funcdiff.a64_erratum_fixes`). For our objects it
  shows each relocation with its addend, constants loaded from the object's own pools, and the local function that a
  call without a relocation lands in. The immediates the linker fills in are marked `pcrel`, and `idiff.py`'s key
  ignores them, so an object's `ldr x8, [x8]` (`:lo12:` 0) aligns with the original's `ldr x8, [x8, #0x5e8]`.
- `idiff.py -m` doesn't fold A64's flag-setting forms (`adds`, `subs`, `ands`): unlike Thumb's `movs`/`mov.w`, they
  aren't an encoding choice. `-b` checks `b.cc`/`cbz`/`tbz`. arm64's jump tables (`br` through a table in `.rodata`)
  aren't split into cases, so `-b` sees only their bounds check.
- `lines.py --obj` reads `.rela.debug_line`. Before, an arm64 object's lines were all `?`.
- `anno.py --ptrs` reads 8-byte pointers on arm64, each from its RELA relocation (the file holds 0 there).
  `gotrefs.py` follows `adrp` + `ldr`/`add` pairs.

## Checked

- arm64, with `font.cpp` and a modified copy compiled as `font_v2.cpp`: `idiff` (plain, `-m`, `-b`, `-m -l`),
  `anno -l` and `--obj`, `locals`, and `funcdiff`/`idiff` on `_GLOBAL__sub_I_font_v2.cpp (as
  _GLOBAL__sub_I_font.cpp)`. `GetCharacterSize`, `ParseToken` and `PrintChar` were tried, plus `RenderFontBuffer`
  for its PLT calls. The PLT names agree with `llvm-objdump`. An erratum veneer (`RQTexture::SetAniso+0x24`) is
  undone.
- armv7: 21 outputs of `idiff` (all modes), `anno` (`-l`, `--obj`, `--ptrs`, `--words`), `locals`, `funcdiff`
  (incl. the renamed initializer), `gotrefs`, `lines`, `switchcases`, `casediff` and `elfmodel.py`'s summary. They
  were captured before the change and diffed after it, with both the old cache and a freshly built model: all
  identical. `make` is still identical (the split re-runs, as the Makefile depends on `elfmodel.py`).

## Next

- `switchcases.py`/`casediff.py` and `idiff -b`'s cases for arm64 jump tables (`adrp`/`add`/`ldrb|ldrh|ldrsw`/`br`,
  the table in `.rodata`).
- `vtables.py` and `storeruns.py` load on arm64 now, but weren't checked there (`storeruns.py` printed no runs for
  `ParseToken`): they may still assume 4-byte slots or Thumb code.
