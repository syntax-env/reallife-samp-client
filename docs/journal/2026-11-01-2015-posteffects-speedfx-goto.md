# 2026-11-01: PostEffects Render's SpeedFX block: a goto and `||` (idiff 0.962 → 0.996)

**Done**

- `CPostEffects::Render` (#73, `wip/Code/Renderer/PostEffects.cpp`): 3608 → 3632 bytes of 3656, idiff 0.962 →
  0.996. All that's left is the six re-stores at 2711-2716 (24 bytes); the unit stays at 36/45 (the seven tail-call
  functions need Render's and MobileRender's sizes).
  - The fFwdSpeed path ends in `goto manualSpeed;` to a label on the else's `SpeedFX(m_fSpeedFXManualSpeedCurrentFrame)`
    (2830): the original's `vmov r0, s0` on that path keeps 2830:4, so it ran that statement's code, and it skips the
    cutscene test with no flag; no re-test of the manual speed can be folded on that path (the stored clamp may be 0).
    The Magnitude call is then cold at the end sharing only the `blx`, as in the original
    (`docs/symptoms/call-on-a-deep-path-keeping-the-else-line-is-a-goto.md`).
  - After the block: `m_fSpeedFXManualSpeedCurrentFrame = 0.0f;` (2834) before `m_bSpeedFXUserFlagCurrentFrame =
    true;` (2835), the line table's order (the draft had them swapped), and `m_bInCutscene = false; if
    (IsCutsceneRunning() || IsCutsceneProcessing()) m_bInCutscene = true;`: the short-circuit branch on ms_running is
    what lets JumpThreading build a phi of it with the cutscene test's load (the original's `bne` into the middle of
    the after-block, and the no-vehicle path's own copy of 2819's load)
    (`docs/symptoms/or-short-circuit-flag-load-phi-from-jump-threading.md`). `MobileRender` uses `||` too (same
    bytes, same columns).

**Learned**

- InstCombine's `visitFCmpInst` doesn't fold an fcmp that feeds a min/max select of its own operands, so
  `MIN((float)x, 255.0f)` on a `UInt8` folds only while it's still a branch; that is why the re-store spellings that
  survive to GVN keep a `vmin` (added to `docs/symptoms/re-store-of-a-just-stored-value-dies-before-gvn.md`).
- JumpThreading's partially-redundant-load PRE (`SimplifyPartiallyRedundantLoad`) handles several predecessors
  without the value (it splits them into one block), GVN's only one; it needs the load to feed the block's branch.
- A store with no debug location (speculated by SimplifyCFG) takes the row of whatever precedes it in the final
  layout: a store "on" an unrelated `if` line is one.

**Next**

- Render and MobileRender: the re-stores (the draft's first comment has the mechanism and what's been tried; the
  nearest spelling keeps every store but leaves the MIN). MobileRender: red/green/blue's stack slots.
- Then the seven tail-call functions follow, and the unit can move to `src/`.
