# 2026-11-03: Mission-pack text loading matches (#1233, #802)

**Done**
- Account for bytes skipped from unknown chunks with
  `NumOfCharactersRead += SizeRead` immediately after `ReadBytes`.
- Restore Key-first declaration and initialization of the two reading flags,
  remove the FAKEMATCH comment, and remove the object's final nonmatching row.
- The actual Windows r15c compiler matches all 24 functions (3812/3812 bytes).
  A whole-object graft without function overrides into a verified relink graph
  produces a library byte-identical to the original. SHA256:
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
  Formatting and `git diff --check` pass.
- DWARF types, scopes, frame and local locations agree. The extended inline-location
  comparison reports only the pre-existing `CKeyArray::Update.p` discrepancy
  (original has no location, ours has r0), identical before and after this change.

**Learned**
- The missing byte count is dead in the final code, but remains live through loop
  rotation. Pass dumps show that it changes the ignore loop's block structure:
  without it the rotated loop has `for.cond37` and `for.body41`; with it,
  `for.body41` and `for.inc48`. The count disappears later, before code generation.
  The resulting layout also fixes the outer chunk loop, previously 4 bytes long
  with Key-first flags. The failure-tail-merging analysis described the symptom
  downstream of this missing counter update.
- An inner `do ... while` was a useful diagnostic: it matched the code too, but
  the original's line 1406 columns 26/44/60 fit exactly the condition, Size member
  and postfix increment in a four-tab-indented
  `for (IgnoreLoop = 0; IgnoreLoop < Head.Size; IgnoreLoop++)`.
  The retained change preserves that for loop and accounts for the skipped bytes.
- Adding the count before or after the read-failure check gives the same object;
  incrementing by one also matches. The retained form accounts for the actual
  returned byte count, consistent with the other loader accounting. The original
  has no emitted code on the intervening lines, so these codeless source details
  cannot be distinguished by the line table alone.

**Next**
- Submit the verified fix, closing #1233 and the flag-order cleanup #802.
