# 2026-11-29: DWARF of script4, script5, script11, entryexits and shopping

**Done:** made the locals, scopes and location lists of five `Control/` units say what the original's DWARF says,
bytes unchanged on both architectures (`dwcmp --types --scopes --loclists`, flagged functions): script5 12 -> 2,
script11 8 -> 6, script4 5 -> 5 (13 -> 6 differences), entryexits 8 -> 0, shopping 7 -> 0.

**Learned:**

- The `Locate*Command`s' size locals were the other way round: the original's `TargetHeight`/`HeightFromTarget` is
  the y extent (read in the 2D commands too) and `TargetDepth`/`DepthFromTarget` the z extent. The location lists
  of the two swap exactly, which is what gave it away.
- `IsWithinRange` with no location (or `const=1`) in the original: it has no initialiser and every `if` that sets
  it `TRUE` has an `else` setting it `FALSE`; the jump threading drops the `FALSE`s' values.
- A local declared without an initialiser in a `case` with no braces (`UInt16 VarIndex;`, `RwTexDictionary
  *pTxd;`) lives in the switch's own block: that block then encloses every other case's locals (dwcmp's `nest!`).
- `UpdateCompareFlag` has no local: it flips its parameter.
- Several `CRunningScript` command handlers used locals the drafts spelled as expressions (`ArrayIndex =
  -ModelIndex`, `TempID`, `TotalKills`, `X/Y/ZComponent` for the object velocity commands): the original's location
  ranges, mapped onto our code with `tools/lines.py`, point at the statements.
- `while (true) { p = ...; if (p == NULL) break; ... }` puts `p` in the loop's block; `while (T *p = ...)` doesn't
  (clang 5 emits no block for the condition variable).

**Next:** what's left in these units is listed in the pull request (one-line declaration orders, a few location
lists in the big command handlers, `AddToListOfConnectedLodObjects`'s `free_index`).
