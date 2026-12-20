# 2026-10-31: Following the DWARF-locals sweep's leads

**Done:** followed the leads `tools/dwcmp.py`'s sweep left: locals the DWARF has (or lacks) whose DWARF-correct
form made the function worse, and `CVector2D::Normalise`'s `MagSqr`. One draft changed; the others are recorded here.
TaskAttack's `CTaskComplexKillPedOnFoot::CreateFirstSubTask` (`pTargetVehicle`) was left out: #874 has
`wip/Code/Task/TaskAttack.cpp` open.

| Lead | Outcome |
|---|---|
| TaskSeekEntity `CTaskComplexFollowPedFootsteps::ControlSubTask` (`vLastDir`, extra) | Fixed shape, same bytes (0.998, the one `movs r1, #1` left). Dropping `vLastDir` alone cost 32 bytes; the DWARF also has no `vec = diff` copies: `vec` (sp+24) is only written by `FromSubtract`, `diff` (sp+36) is the vector normalised, `d2` takes the second `MagnitudeSqr` (its location list moves to s12 at the 1152 compare), and `Abs(diff.z)`. With all of that, `dwcmp` agrees and the bytes are the earlier draft's |
| `CVector2D::Normalise` (`MagSqr`) | No code change anywhere: the DWARF form (defined out of the class at Vector2D.h:61, `float MagSqr` on 63, `*this *= CMaths::RecipSqrt(MagSqr)` on 71 with `operator*=` inlined, `else x = 1.0f`) compiles to the same code in `Ped.o` and `TaskGoTo.o`, the drafts with non-matching users (checked for the out-of-class form), and the tree (`make` identical, `wip-matching.csv` unchanged, in-class or out-of-class). Not shipped: nothing measurable |
| AnimManager `CAnimManager::BlendAnimation(..., AssocGroupId, AnimationId, float)` (`blendOut`, missing) | No shape found. 20 variants all give 524 bytes (0.842) against the draft's 544 (0.971) |
| TaskGoTo `CTaskComplexWander::CreateNextSubTask` (`iSubTaskType`, extra) | No shape found. Without the local, the four `CreateSubTask` calls (constant arguments) are inlined: 1356 bytes. A ternary argument gives one call: 1072 bytes (0.842). The draft's 0.931 stays |

**Learned:**

- **A block-scoped local that a `continue` leaves adds a cleanup.** Even an unused `bool8 blendOut = true;` in
  BlendAnimation's `else if` body (which ends in `continue`) costs 20 bytes: its lifetime markers make clang route the
  `continue` through a cleanup block with a `cleanup.dest` slot, which changes the blocks SimplifyCFG and jump
  threading see. Wrapping the body in `if (blendOut)` instead (no `continue`) gives the same 524 bytes. After
  CodeGenPrepare the only IR difference from the draft is the order of two blocks (the loop latch before the facial
  test), so it's the block order, through ISel and register allocation, that costs the 20 bytes. blendOut's location
  list in the original is `1` over the facial test's `!isFacial` computation, then `0` from the `teq` (line 567) to the
  end. Both values are in one block, so the source assigns it twice before the test. The `==`/`!=` forms with
  blendOut (if/else, the flag tested after the if, `== true`, `!= false`) all give 524 bytes with ours' polarity.
- **`CreateNextSubTask`'s single `CreateSubTask` call wasn't made by sinking.** The original tail-calls
  `CreateSubTask` once at line 3121 with r2 a phi of 421/225/227/900 (`movw`s on line 0), while every constant-argument
  call elsewhere in the function is inlined. With four calls, early SimplifyCFG (before SROA and the inliner) can't
  sink them: their join block is the end of `lastNode`'s scope (IR after the first SimplifyCFG), whose fifth
  predecessor is the sequence branch. So the call had a non-constant argument from the start. The draft's `iSubTaskType` does that,
  but the DWARF has no such local (and no nested block it could have been dropped with).
  **Unconfirmed** what the source had; check a `switch`-free expression form whose condition lines are 3119, 3123
  and 3127 (all column 22) with the call between them on 3121 (column 27).
- `tools/lines.py --cols` shows the original's Route.h is space-indented (`m_iRouteSize++` at 87:25, the store
  at 86:13), unlike the tab-indented `.cpp` files. Column arithmetic in headers needs that.

**Next:** TaskAttack's `pTargetVehicle` lead once #874 is merged. BlendAnimation probably needs a structure
where the facial test doesn't leave a scope with a local (no `continue` out of blendOut's block) and blendOut
is assigned twice before the `teq`. IR block-order experiments (`-S -emit-llvm`, swap the latch and the facial test,
`docs/symptoms/bool-test-polarity-follows-ir-block-order.md`) would show whether the order alone gives 544.
