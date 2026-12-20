# Object.cpp closed; host-qsort preload on four parked units

**Done:** `Code/Objects/Object.cpp` moved to `src/` (57/57; chunk #146 closed). `CObject::ProcessControl` needed
two source changes, both read from the DWARF: the door-spring tail's static/stuck test is its own early return
(`if (GetIsStatic() || GetIsStuck()) return;`, the `||` column of line 761) before the `Abs(fSwingSpring) < 0.01f`
`if` (columns of line 764), and `SetMoveSpeed(0, 0, 0)` comes before `bIgnoresExplosions = true` (its inlined
call line, 701). The draft's notes called it register allocation (bIsAnimated in r6, the CentreOfBuoyancy ldm/stm);
that all followed from the load GVN couldn't reuse. Moving it to `src/` also needed the unit's four other statics
(`nBodyCastHealth = 1000`, `fDistToNearestTree = 999999.9f`, `bArea51SamSiteDisabled`,
`bAircraftCarrierSamSiteDisabled = true`), in the DWARF's order.

**Host-qsort experiment (PR #750's `experiments/host-qsort/msqsort.c` loaded into `ndk-clang`):** compiled
`wip/` Object.cpp, Floater.cpp, WeaponEffects.cpp and Stats.cpp with and without it. The code is identical in all
four (every `.text` byte, every function count: 56/57, 10/11, 14/15, 50/51 both ways); only `.symtab` order and
`.rel.debug_info` change. So the preload doesn't explain any of their last functions.

**Learned:** two new symptoms (`docs/symptoms/early-return-folded-into-an-and-chain-loses-a-reused-load.md`,
`inlined-call-line-orders-a-setter-among-flag-stores.md`). A "register allocation" note in a draft can hide an IR
difference: idiff's whole listing showed a hoisted reload, which `-S -emit-llvm` confirmed (the load sat behind a
two-successor block, where GVN's load PRE stops).

**Next:** `wip/Code/Vehicles/Floater.cpp`'s ProcessBuoyancyBoat has the same ldm/stm symptom; check it for an IR
difference the same way.
