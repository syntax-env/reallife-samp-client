# Init_overlay builds from src/ (40/40): a dead lineNo++ fixes LoadMeleeData

Chunk #138 (`Code/Core/Init_overlay.cpp`, its only unit), moved from `wip/` to `src/`; `make` is identical.

**Done:**

- `CTaskSimpleFight::LoadMeleeData` matches (1420 -> 1436 bytes), and with it `CPedStats::Initialise` (its tail
  call's target): `lineNo++;` at the end of the `while` body, after the START_COMBO/START_LEVELS `else`. The DWARF
  lists `uint8 lineNo` (and `uint32 filePosn`) as constant 0 and never used, and lines 5284-5291 carry no code. The
  increment dies at InstCombine, but before that it is the one block every non-`continue` pass goes through, so the
  loop header's other backedges are only created when SimplifyCFG folds it, after the `'#'`/`'\0'` switch. The
  switch's edge is then the header's oldest use, LoopSimplify puts the latch after the test block, and switch
  lowering compares `'#'` first (the latch is the next block). Registers and the 8-byte frame difference followed on
  their own: the earlier sessions' greedy weights (&vecHitLevel in r5, nCurrentLine + 1 spilled) were downstream of
  the block order. A dead `filePosn++` compiles the same; `lineNo` is the natural counter of the two (unconfirmed
  which one the original had).
- Moving to `src/` needed three more things `funcdiff` can't see:
  - definition order: `CAnimManager::Initialise`, `ReadAnimAssociationDefinitions`, `InitModelIndices` and
    `CStreaming::ReadIniFile` go after `CCamera::Init`, `CTempColModels::Initialise` after `CHud::Initialise`,
    `cHandlingDataMgr::Initialise` before `LoadHandlingData`, `LoadEventIndices` before `LoadDefaultDecisionMaker`
    (the DWARF's `decl_line`s). `.text` was already in order (first reference), but `.rodata.str1.1` follows the
    definitions: `"pe_bRadiosity"` was after `LoadWeaponData`'s strings. Symptom:
    `docs/symptoms/string-order-follows-definition-order.md`.
  - `InitModelIndices`' 116 `= -1` stores in the line table's order (each GOT load's line from `tools/anno.py -l`;
    the code is the same in any order, only the literal pool's targets move).
  - `CCamera::Init`'s memset through a byte pointer (`(uint8 *)this + sizeof(CPlaceable)`): the original calls
    `__aeabi_memclr`, a member's address gives `__aeabi_memclr4` (`docs/symptoms/memclr4-instead-of-memclr.md`).
    The line table splits it over two lines (3968:25 for the address, 3969:15 for the call); the exact spelling is
    unconfirmed.
- The same dead-increment shape fixes #675's FAKEMATCH: `CStats::LoadActionReactionStats` (`wip/Code/Core/Stats.cpp`)
  matches with `c_num++;` at the end of its loop (`uint32 c_num` constant 0 in the DWARF, lines 2071-2074 empty),
  without the inner `while (*pLine == '#')` and second `LoadLine`. Symptom extended:
  `docs/symptoms/comment-line-test-after-the-loop-body.md`.

**Learned:** when a `LoadLine` loop's skip test sits after the body and compares `'#'` first, look for a local the
DWARF has as a constant it never uses: a dead counter at the end of the body. `FileLoader_overlay.cpp`'s
`ReloadPaths` (its first comment: a dead `lineNum++` gets 4 bytes shorter) may need the increment at another place.

**Next:** chunk #138 is done. Other loaders with the same symptom: check `wip/` drafts' first comments for "'#'".
