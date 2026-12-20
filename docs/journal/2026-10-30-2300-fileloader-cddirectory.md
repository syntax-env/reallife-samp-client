# 2026-10-30: FileLoader_overlay's two LoadCdDirectory functions match

Another pass on `wip/Code/Core/FileLoader_overlay.cpp` (#137), with the line-table columns (`tools/lines.py --cols`
and `tools/locals.py` from the tooling PR #795). The draft goes from 43 to 45 matching functions of 55.

Done:
- `CStreaming::LoadCdDirectory(const char *, int32)`: the line table puts the failure body (line 4856, the second
  `info.name[23] = '\0'`) right after the `pDot` test (line 4854) and the keyword tests after it, so the test is an
  early `continue` rather than an if/else around the whole body. Written as
  `if (!(pDot != NULL && pDot - info.name < 21)) { ...; continue; }` it matches (900 bytes): the `< 21` survives
  as the original's `cmp #21; bge`, where `pDot == NULL || pDot - info.name >= 21` is canonicalised to `> 20`
  (880 bytes). `!pDot || !(pDot - info.name < 21)` also matches; the columns (first test 13, subtraction 20) fit
  neither exactly.
- `CStreaming::LoadCdDirectory()`: the loop is `while (ms_files[i].m_name[0] != '\0' && i < 8)` with `i++` on
  its own line (4719) before `CLoadingScreen::Pump()` (4721): the original tests the first name before the loop
  and compares the old `i` with 6 before reading the next name. Testing `i < 8` first was 152 bytes, the draft's
  `for` with a `break` 156. The DWARF's unused `prevModel` is the constant -1.
- Init2 (still behind `DRAFT_STREAMING_INIT2`) now inlines the matching loop and is 4 bytes over instead of 4
  short: the original stores 2 into the model's flags where `SetFlag(2)` loads and ORs them.

Learned:
- An `if (a && b) { body } else { short }` and an early `if (!(a && b)) { short; continue; }` give different
  branch canonicalisation; the line table's order (which body's lines come first) tells them apart.
- A loop whose condition reads an array before testing the index (`name[i] != 0 && i < 8`) compiles to a test
  of the old index against N - 2 before the next load.

Next: the remaining functions in the draft's first comment (LoadScene's jump tables, Load2dEffect's frame,
MatchAllModelStrings's literal, CObjectData::Initialise, the "end" tests, LoadCollisionFile's registers).
