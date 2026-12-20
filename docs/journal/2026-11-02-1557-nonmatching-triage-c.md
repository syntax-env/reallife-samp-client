# 2026-11-02: nonmatching rows, batch C (RenderWare and pipes)

**Done**

- `RQ_Command_rqSelectShader` (RQES2Shader.cpp, #1243) matches; the object has no rows left. A plain
  `while (ct != RQCT_MAX)` with the pop before it and at the body's end, `GLint uniformID = shad->bonesLocation;`
  at the body's top, and a braced `if / else if (ct == RQCT_Attribute) uniformID = 0; / else` chain with the test
  `if (uniformID >= 0)`.
- `CCustomCarEnvMapPipeline::CustomPipeRenderCB` (#1218) matches; the object has no rows left.
  `if (pEnvMatData == NULL) useEnvMap = false;`, then `if (useEnvMap && carLodLerp < 1.0f)` (twice).
  `_rpMatFXSyncEnvMap1Data`'s DWARF types came in with #1349.
- `RtTileRender` (rttilerd.cpp, #1249): the header swap loop counts down from the word count, so `i`'s location list
  is now the original's (`=8 =7 =8`). The code is the same and the row stays (the tileScaleX reload).
- `_rwOpenGLGetRasterFormat` (baintogl.cpp, #1240): still the branch direction. The row's note has pass 4's
  findings.

**Learned**

- The line table's columns gave both matches. In RQES2Shader, line 400's test is at column 15 (`} else if (ct`)
  and the vBindings load is two lines after it. That made room for a branch that gives the attribute a constant
  `uniformID`. In CustomCarEnvMapPipeline, lines 623 and 713 are `if (useEnvMap && carLodLerp < 1.0f)` (`useEnvMap`
  at 7, `&&` at 17, `carLodLerp` at 20), and the `and` is on its own line (618).
- One inlined call whose ranges cover both the pop before a loop and the latch's pop means the source had two pops.
  SimplifyCFG sank them into the header, and loop rotation cloned that header back in front of the loop. See
  `docs/symptoms/one-inlined-pop-for-the-pre-loop-and-latch-pops.md`.
- Reassociate sorts an `and`'s operands by rank, and a phi outranks a compare of an earlier load. An `and` that
  SimplifyCFG only forms after Reassociate keeps the source order. See
  `docs/symptoms/and-formed-after-reassociate-keeps-the-source-order.md`.
- For baintogl:
  - With neither successor next in the layout, block placement branches to the likelier successor. The `and`'s
    50/50 survives if-conversion.
  - Instruction selection branches to the IR branch's true successor unless that successor is the next block.
  - A 62.5% error edge gives the original's layout. Two IR branches give 75%, which makes the error the
    fallthrough instead.
  - The ARM backend runs its own SimplifyCFG (`-arm-atomic-cfg-tidy`), which would merge two such branches anyway.

**Next**

- baintogl: find a source shape whose IR branch favours the error edge (between 50% and 75%), or whose test block
  is followed by its success block, without moving the other error blocks. `if (format == rwRASTERFORMAT16 &&
  zdepth == 16)` two nesting levels deeper also fits column 52 (unconfirmed which nesting).
- rttilerd: the reload sits before the archive test's branch in the original. Lines 591 to 601 and 570 to 586 are
  each 4 lines longer than ours, so the failure paths hold more than `result = NULL; break;` (comments or
  statements, unconfirmed).
