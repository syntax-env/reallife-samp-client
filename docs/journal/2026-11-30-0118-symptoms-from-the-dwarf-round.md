# 2026-11-30: symptoms from the DWARF round

**Done.** Read the 54 `docs/journal/2026-11-29-*dwarf*` and `2026-11-30-*dwarf*` entries and staged twelve symptom
files in `docs/symptoms/` for the findings that recur across units, each citing the entries it comes from:

- 4.11: `locals-are-listed-in-the-order-of-their-first-value.md`,
  `a-constant-the-code-never-uses-is-a-dead-initialiser.md`,
  `constants-then-a-register-is-an-initialiser-and-one-if.md`, `an-unused-local-with-no-location-is-just-declared.md`,
  `locals-at-function-scope-after-a-test-mean-an-early-return.md`, `a-block-with-no-condition-is-bare-braces.md`,
  `an-if-condition-declaration-has-its-own-block.md`, `a-case-local-without-braces-lives-in-the-switch-block.md`,
  `two-locals-with-swapped-location-lists-have-swapped-names.md`,
  `inlined-helper-operand-order-from-its-parameter-locations.md`.
- 4.8: `or-assign-against-if-sets-true-in-a-flags-location-list.md`.
- 4.4: `a-clamp-with-no-inlined-helper-whose-macro-changes-the-bytes.md`.

Not duplicated: the folded static in a nested block, the `Serialize` early return and the two spellings of one value
already had files. These are referenced from the new ones.

**Learned.** Two probes compiled with `tools/cc.sh`:
- **The listing order.** Locals with a location are listed in the order of their first `DBG_VALUE`, on one line or on
  separate lines (`int *a;` and `int *b;` on two lines, assigned `b` first, are listed `b, a`). Constants assigned
  together come out reversed from their statements (`float a = 1000.0f, b = 1000.0f;` gives `b, a`, `a = b = 1000.0f;`
  gives `a, b`). Locals with only a `DW_AT_const_value` follow declaration order. This corrects
  `2026-11-29-2157-dwarf-peds-weapon-audio.md`'s "on separate lines, the declaration lines decide" (marked there).
- **Initialiser and `if` against `if`/`else`.** `float r = 80.0f; if (c) r = 40.0f;` gives `=80 =40 d0`, and its
  mirror gives `=40 =80 d0`. The `if`/`else` gives `d0` alone.

**Left out.** One-function quirks (`ZIPFile::Initialize`'s memcpy into a promoted local, `ScanWorld`'s counter that
continues another local's ranges, `KeepUsingThisEntity`'s reset). Also the arm64 caveat: `ReadMetFile`'s `doIt` matched
armv7 as an `if` and missed arm64 by 4 bytes (`2026-11-29-2217-dwarf-renderer-font-glass-realtimeshadow-plates.md`).
That is a workflow rule (check `make ARCH=arm64` even for DWARF-only changes) and belongs in `docs/decompiling.md`,
not in a symptom.

**Next.** `tools/foldsymptoms.py` has 89 staged files to fold.
