# 2026-10-30: Code/FrontEnd hud from source (29/29 matching), chunk #58 done

**Done**

- Finished `hud.cpp` (the last unit of chunk #58) and moved it from `wip/` to `src/Code/FrontEnd/hud.cpp`; `make` is
  identical. The five functions that were left:
  - `DrawVehicleName` and `DrawAreaName`: case 4 reads `m_pLastVehicleName` (`m_pLastZoneName`), not the current
    name, when it sets the name to print. On the path where the two names compared equal, that read becomes a phi of
    the other operand (`mov r0, r2` in the original), which keeps the shared state load from being hoisted into the
    compare block. The line table also gave the outer shape: `if (m_pVehicleName == NULL) { reset } else { ... }`,
    and the second switch plus the message drawing sit inside `if (m_VehicleState)` (`if (m_ZoneState)`) at depth 2.
    These don't change the code, but they follow the line table.
  - `Draw`: the inlined `DrawMissionTimers` is an early return
    (`if ((m_BigMessage[4][0] && !bScriptForceDisplayWithCounters) || CGarages::MessageIDString[0] || !...ClockOrCountersToDisplay) return;`),
    with the call at the function's depth. That gets the call if-converted (`blxeq`) where the inlined copy is
    used. The columns give the operand order (big message, force flag, garage string, timer).
  - `DrawCrossHairs`: four separate fixes. (1) The drawing is the body of
    `if (bOrig1stPersonMode || bExtraCrossHairMode || CTheScripts::bDrawCrossHair != SCRIPT_CROSSHAIR_OFF)`, not
    after an early return. `fCenterX` and `fCenterY` are in a DWARF lexical block, and the columns fit that order
    exactly. This alone fixed the size and the block layout. (2) `bExtraCrossHairMode` is declared `false` (line 981)
    and set by `if (...) bExtraCrossHairMode = true;` (line 983). (3) The free-aim weapon range ends at
    `WEAPONTYPE_COUNTRYRIFLE`, not the sniper rifle (`cmp #0xb`). (4) The texture name is
    `(WeaponType == WEAPONTYPE_CAMERA || bDrawCrossHair == SCRIPT_CROSSHAIR_CAMERA) ? ... : ...`. And `fSizey` is
    real: it's set from `fSizex` in both branches, and `RenderOneXLUSprite`'s y positions and heights use it. The
    DWARF gives `fSizey` a location list in `fSizex`'s register. Its extra phi changes Reassociate's ranks, so the
    third sprite's `fCenterY + fSizey * 0.5f + fOffsety` keeps its operand order.
  - `DrawAfterFade`: the original's function order (by DWARF decl line) is DrawScriptText, DrawSubtitles,
    DrawSuccessFailedMessage, DrawBustedWastedMessage, DrawOddJobMessage, DrawMissionTitle, Draw, DrawAfterFade,
    DrawFadeState. The draft had a different order, so the tail call to `DrawMissionTitle` had the wrong
    displacement.

**Learned**

- `DrawCrossHairs` is written with `if ( cond )` (spaces inside the parentheses) in places: its `if` conditions
  start one column later than `tabs + 5`. Check both spellings before concluding the nesting depth is different.
- The line table's file column matters: `976` in `DrawCrossHairs` is `Ped.h`'s `GetPedState`, not a `hud.cpp` line.
- **Unconfirmed:** a call whose arguments span lines seems to take the line of its last argument (`RwTextureRead`'s
  `""` and the call are both on 1096, the name select on 1095). To check, compile a two-line call and read its line
  table.
- New symptoms in `docs/symptoms/`: `other-operand-of-an-equality-read-later.md`,
  `assigned-local-that-looks-unused-adds-a-phi.md`, `early-return-gets-an-inlined-call-if-converted.md`,
  `body-in-an-if-instead-of-an-early-return.md`.

**Decided**

- No FAKEMATCH: every change follows the DWARF (lexical blocks, location lists, declaration lines) or the line
  table. The `if (m_ZoneState)` condition's column (13) in `DrawAreaName` is unexplained; the `if` itself is
  certain, because the message `if` is at depth 3.

**Next**

- Chunk #58 is complete with this PR.
