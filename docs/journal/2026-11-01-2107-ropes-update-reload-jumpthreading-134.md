# 2026-11-01: CRope::Update's reloads come from a merge not threaded before GVN (#134)

**Done:** a third pass over `wip/Code/Core/Ropes.cpp`'s `CRope::Update` (the chunk's last function). Still 19/20, still
in `wip/`. The two reloads of `m_pWinchCarriedObject` the original has (case 2's ped test, case 7's objects test) are
reproduced, with a guessed dead statement marked FAKEMATCH (#1150). Ours is 5484 bytes now (5464 before, the original
5468); register-blind agreement (`tools/idiff.py -m`) 0.933 -> 0.938, with registers 0.715 -> 0.826, and the
register differences before the pickup switch (where the code agrees instruction for instruction) 204 -> 127.
`bCheckController = false;` now comes before the `fMoveDistance` assignment in both crane sections: the DWARF's
location list for it (`=1 =0 =1 =0`) then matches the original's (ours was `const 1`); same code.

**Learned:**

- The mechanism (confirmed with `tools/cc-debug.sh ... -mllvm -debug-only=jump-threading`): when the first
  JumpThreading can't thread the merge after the switch (`Not threading BB 'sw.epilog' - Cost is too high: 7`), GVN
  sees the ped and objects loads with the vehicle code's exits as unavailable predecessors, does no load PRE, and the
  second JumpThreading (after GVN) threads the merges, leaving the reloads. Symptom file
  `docs/symptoms/reload-after-a-switch-merge-not-threaded-before-gvn.md`.
- What blocks it is dead code costing 7 or more that EarlyCSE leaves (it deletes a dead expression's root only, so the
  GEPs and loads under it survive) and the next InstCombine deletes. Every statement tried gives the same object, so the
  statement can't be told from the code; only its position matters: after the switch (5476 bytes, `this` in r10), after
  the vehicle block (5484, `this` in r9, closest registers: kept), after the ped block (5468 but no ped reload), at the
  end of the vehicle or ped block (the GapZ tails merge: 5408). The original has lines with no code at both places
  (815-820, 865-866); the DWARF's unused `CVector` locals (`EndOfRopeSpeed`, `EndOfRopeCoorsLittleHigher`, `ObjUp`, no
  location) hint at dead or removed code but don't pin it.
- What's left is register allocation, and it is global: `this` is r11 in the original (r10 before, r9 now), chosen
  when it is evicted from r4 by the rope loop's values and evicts `&m_pWinchCarriedObject` in turn
  (`-debug-only=regalloc`). In the pickup code the original keeps ConstantHoisting's base -2566 in r12 from the switch
  block through the ped loop (saved in r8 around `CPed::IsPlayer`) and the vehicle loop, and the flags on the stack;
  ours rematerialises -2566 (its interval has the lowest spill weight, 1.2e-5) and keeps two flags in r12/lr, which
  also lays the vehicle pickup block out after the objects code.
- Not it on top of the reloads (identical objects): case 3 falling through into `case 1`, `default: break;`, no
  `case 5`, the vehicle type tests reordered, `i = 0` instead of `break`.

**Next:** find what the original's IR has that gives -2566 a register through the loops (or `this` r11): the pickup
code's IR is the only place left that differs, so something there that leaves no code (more dead statements, block
order from threading) is the lead; then replace the FAKEMATCH with the real statement (#1150).
