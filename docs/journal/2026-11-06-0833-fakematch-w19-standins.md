# 2026-11-06: FAKEMATCH cleanup, wave 19: #2196's stand-ins, #1068's shared target, #731's gap

**Done**
- #2196 (four unconfirmed stand-ins): each checked with `clang.exe` on both builds (objects, `tools/dwcmp.py -a --loclists
  --scopes --inlined --types`, and the rows from `tools/lines.py --cols` with the file name masked). The FAKEMATCH tags
  go; each spot keeps a comment with its evidence and what can't be read:
  - `RtPNGImageRead`'s `else image = NULL;`: without it armv7 misses (arm64 doesn't care). The null on that edge is the
    code; `(RwImage *)NULL` with braces is the same object.
  - `CAutomobile::PreRender`'s `case 400: break;`: the slot is confirmed now. With the label before 599, 407, 416 or 427,
    or without it, arm64's `.rodata.cst4` comes out in another order; only first in the list gives the original's. Its
    value (0, 400, 9999) and its form (empty, with its own body, or as the first label of 596's group) give identical
    objects and DWARF on both builds. The old comment's "any slot before 407" was wrong for `clang.exe`.
  - `CCam::Process_1rstPersonPedOnPC`'s `TempTorsoVec`: adding `TorsoLength = TempTorsoVec.Magnitude()` gives the same
    objects, DWARF and rows on both builds.
  - `CCamera::CamControl`'s `pDoor2->GetPosition();`: a `CVector` local or one `float` from it give the same objects,
    DWARF and rows on both builds.
- #1068 (`TriStripFollow`), no source change: per-arm `goto`s to one shared block, with the inner `if` conditions the
  columns ask for, match armv7 and arm64 with dwcmp clean, for both halves. The second half needs its shared target
  too: per-arm `turnResult = TRUE;` matches the bytes but loses turnResult's `=0 =1` location list on both builds. What
  the original wrote for the shared target is still open (clang 5 emits no `DW_TAG_label`). Details on the issue.
- #731 (dummy-slot read), no source change: the five `Process*` functions with the `RequestBankSlot` block all have
  exactly 10 code-less lines between the block's `}` and the `IsSoundBankLoaded` call; `ProcessPlayerVehicleEngine`
  has 11 after its locals and `ProcessPlayerBicycle` 5. A copy-pasted stretch, but nothing shows its text.

**Learned**
- `funcdiff.py` compares function bytes only: an arm64 difference in `.rodata.cst4`'s order (switch case order, isel
  order of float constants) only shows in `readelf -x .rodata.cst4` or `make ARCH=arm64`. Check the section when a
  FAKEMATCH is about constant order.
- `tools/lines.py --obj` prints the object's source path in every row header, so compare two variants' rows with
  the path masked (`sed 's/variant\.cpp/X/'`), not by checksum.

**Next**
- #1068: find the construct that sends each arm's test to one shared block (the turn code in the first half, one
  `turnResult = TRUE;` in the second) at the depths the columns give (turn code at depth 3, ~line 951).
- #2034's columns: tests' `&&` 15 and stores' `=` 9 columns past the plain spelling; with tabs, that needs the left
  operand 9 characters longer than `pTempMatrix->right.x` and the test's operand 14 characters longer than that (not
  `RwMatrixGetRight(...)`, which adds 12 to both). Unresolved.
