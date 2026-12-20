# 2026-10-31: switch case-order FAKEMATCHes are empty case labels, not the host's qsort

A pass over the FAKEMATCH family where a `switch`'s cases had to be written in an order the line table contradicts
(or an extra label added) for the literal pool order or a hoisting order: #813, #810, #805, #678, #568, #564, #460,
#242, #233, and #702's `!= 0` spelling.

Done:
- Tested the host-`qsort` hypothesis (`experiments/host-qsort/msqsort.c`, MSVC-CRT-style `qsort` preloaded into
  `ndk-clang`): with the cases put back in line order, `ProcessCommands300To399`, `StoreShadowToBeRendered`,
  `ProcessMenuOptions`, `ProcessFileActions` (plain truth test), `IsItTimeForNewcam`, `RpGeometry2dEffectStreamRead`,
  `CPhoneInfo::Update` and `ProcessEvents` build byte- and relocation-identical with and without the preload. It
  explains none of them. (The declaration-order family was tested with the preload in parallel by another session;
  its results are in its own pull request.)
- Found the general cause: empty case labels the original had. Clang adds `case V: break;` to the switch pointing
  straight at the default's block (`-disable-llvm-passes` IR of `StoreShadowToBeRendered` shows `i32 0, label
  %default`); the first SimplifyCFG (`ConstantFoldTerminator`) drops it with `SwitchInst::removeCase`, which moves
  the switch's last case into the hole, so after it the case list is `6 1 2 3 4 5`. The case list is the switch's
  successor order: instruction selection's reverse post-order (pool entry creation), LICM's walk, which tail the
  DFS reaches first. Front to back, a second label takes the case that is last by then.
- Fixed in source, cases back in the line table's order plus labels in line-table gaps:
  - #460 `ProcessCommands300To399`: `case 336: break;` between 335 (lines 975-976) and 337 (1011-1012).
  - #568 `StoreShadowToBeRendered`: `case 0: break;` first (the cases' calls are 3 lines apart from 520; 517-518 are
    free).
  - #564 `ProcessMenuOptions`: two labels, before case 23 (2061-2062 free) and before case 3 (2098-2105); they move
    70, then 14. Exactly one label before 36 or 3, plus one anywhere before it, matches.
  - #242 `RpGeometry2dEffectStreamRead`: one label before ET_TRIGGERPOINT (the original has four more lines between
    the cover point and trigger point cases than ours); one before COVERPOINT or ESCALATOR works too.
  - #805 `ProcessEvents`: CHAR and TOUCH (the unhandled event types, next to KEY in the enum) after KEY, then QUIT
    (which leaves no line) before RESUME; the line table has a few spare lines between KEY (131) and RESUME (143).
- `tools/emptycases.py`: tries every placement of up to `-k` empty labels (several at one place too) in a switch
  written in line order and reports the ones whose bytes and relocation order match (relocations against our own
  locals left out, the piece has them resolved). A few seconds per small unit; Camera.cpp's 31 places at `-k 3`
  take ~15 minutes.

Learned:
- funcdiff alone isn't enough here: GOT entries in another pool order are the same bytes. The tool compares the
  relocations' order too (`llvm-objdump -dr`).
- Only placements are recoverable, not values: any unhandled value matches. Plausible placements are where the line
  table leaves room; I took those.

Still open:
- #813 `IsItTimeForNewcam`: in line order with the 9-14 labels between 8 and 15 (lines 11625-11670 are free), the GOT
  entries come out in the original's order, but one float constant (15000.0, at +0x6e6) is loaded from the end pool
  where the original reuses the copy in the first constant island. No placement of up to three more labels (distinct
  places, then with several at one place: 5456 placements) fixes it.
- #233 `CPhoneInfo::Update`: no placement of up to five labels (VACANT..SCRIPT_DISABLED, QUIET_MESSAGEONCE) in the
  line-order switch matches; the differences there include the hoisting order and the blocks, so it needs another
  shape (the issue's if-chain ideas).
- #678 (`GetActionType`'s group order) has no line-table evidence either way, #810 already is an empty label (only
  its value is unknown), and #702 (`!= 0`) isn't a case-order problem; none changed with the preload.

Next:
- Use `tools/emptycases.py` before `permuter.py --cases` when a case has to move against the line table.
