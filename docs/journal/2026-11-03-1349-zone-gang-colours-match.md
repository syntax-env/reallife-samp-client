# 2026-11-03: Zone gang colours match (#1205)

**Done**
- Iterate the ten gang entries and accumulate colours only for gang indices 0, 1
  and 2, rather than using an unconditional three-iteration loop. The contributing
  entries and resulting colours stay the same. Remove the last `zones.o` row from
  `config/nonmatching.csv`.
- Actual Windows r15c: 23/23 functions match (4676/4676 bytes).
  DWARF types, scopes, frame, local locations and inlined-call checks are clean.
  Formatting and `git diff --check` pass.
- ARM64 cross-check: the target function matches before and after. The whole
  object remains 22/23, with only the pre-existing
  `FindSmallestZoneForPosition` difference.
- Grafting the whole compiled object without function overrides into a verified
  relink graph produces a library byte-identical to the original. SHA256:
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.

**Learned**
- The line-table clue was the extra indentation already recorded in sweep 10:
  the accumulation statements sit one level deeper than the gang loop, and the
  lines between the loop and `StrengthOfThisGang` have no emitted code.
  A conditional filtering the gang indices explains that level. Both the colour
  tables and `aGangStrengths` have ten entries.
- The guard folds during optimization, but affects the block ordering that reaches
  register allocation. The pre-RA scheduler dumps show the arithmetic block at
  BB#2 in the baseline and BB#7 with the filter. The order of its blue loads and
  green multiply-adds is unchanged, despite the register allocation now matching.
  Thus the earlier inference that the local instruction schedule had to change
  was too restrictive; block order and live-interval positions matter too.
- A bare brace block does not suffice. A ten-entry loop filtered by `Gang < 3`
  also matches; the retained explicit 0/1/2 filter expresses the selected gangs.
  The optimized code cannot uniquely establish the original spelling or loop
  bound, so the ten-entry form is a reconstruction supported by the table sizes
  and the missing conditional level, not a uniquely recovered source listing.

**Next**
- Submit the verified fix for #1205.
