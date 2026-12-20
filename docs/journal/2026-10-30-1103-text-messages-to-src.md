# 2026-10-30: Code/Text messages and text from source (chunk #183)

**Done**
- `src/Code/Text/messages.cpp`: 29/29 functions match (was 23/29 in `wip/`), and the unit builds byte-identical
  (`TextColourTable` and `BrightTextColourTable` are initialised `.data`).
- `src/Code/Text/text.cpp`: 23/24 match (was 17/24); `CText::LoadMissionPackText` is the same size only with a
  FAKEMATCH declaration order and is in `config/nonmatching.csv`. With `pager.cpp` already in `src/`, the chunk's
  three units all build from source.
- Fixes along the way, mostly from the line table's columns and the DWARF's locals:
  - `ClearThisBigPrint` looped forever once a string was cleared (the draft never reset `bAStringHasBeenCleared`):
    it is `bAStringHasBeenCleared = true; while (bAStringHasBeenCleared) { bAStringHasBeenCleared = false; ... }`
    (the back edge is on line 1280, the loop's first line). Both clear functions match with the condition orders in
    `docs/symptoms/loop-condition-order-sets-threading.md`.
  - `CText::Get` has two separate error-string clears (lines 1718 and 1741) that the branch folder tail-merges, an
    early `return` for an empty key, a `Found` flag initialised `false`, and the unused locals `ErrorString[25]` and
    `loop`.
  - `LoadMissionText` returns early on `CGame::bMissionPackGame` before its declarations (line 1451; the declarations
    are on 1453-1467) and has an unused `SizeRead`; `LoadMissionPackText` has no `if (FileId)` nesting: it returns
    early (setting `bMissionTextIsLoaded = false`) on each failure, and its `Found` is never set (constant 0 in the
    DWARF).
  - `InsertStringInString` returns early, copies back with `NewCharLoop` (columns of lines 935-942) and counts an
    unused `NumberOfSubstringsInserted`; `InsertNumberInString` adds 3 to `CharLoop` before copying the number and has
    an `UpdatedStringLength`.
  - `GxtStringCompare` tests `pGxtString1[loop] != 0` before `loop < NumOfCharsToCompare`;
    `AddToPreviousBriefArray` clamps `copy_loop` inside `if (NumberOfPreviousBriefs > 0)` (lines 609-618).

**Learned** (new files in `docs/symptoms/`): `&&` operand order in search loops decides jump threading; a speculated
compare is reassociated one place early; range-test polarity follows an outer `if`; `||` order turns a test chain
into conditional moves; two flags' declaration order swaps a loop's bodies; a dead counter still shapes a preheader.

**Next**
- `LoadMissionPackText`: a cleanup issue should track its FAKEMATCH (the session couldn't create it; text in the PR
  description). Key-first flags give 0.98 of the original's layout, 4 bytes long; the TKEY body's flag copy block
  is placed before the body instead of falling into the loop header.
