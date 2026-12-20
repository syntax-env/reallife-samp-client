# Code/Task: Task, PlayerRelationships and cover from source (part of #169)

## Done

- `src/Code/Task/Task.cpp`: all functions match (CTask, CTaskSimple, CTaskComplex, the task pool's new/delete).
- `src/Code/Task/PlayerRelationships.cpp` and `.h`: 10 of 10 match.
- `src/Code/Task/cover.cpp` and `cover.h`: 18 of 20 match. `DoLineCheckWithinObject` and `FindAndReserveCoverPoint`
  are the same size and differ in register and scheduling details (`config/nonmatching.csv`).
- Headers:
  - `TaskAllocator/formation.h` from the reference; `CPointList`'s constructor is inline and calls `Empty`.
  - `TaskTypes.h`: `CPlayerRelationshipRecorder` is a friend of `CTaskCategories` (its `Is...Task` helpers are private).
  - `PtrList.h`: `~CPtrListDoubleLink` is inline (`{ Flush(); }`). World.o has the weak copy, and CCover's static
    list references `D2`.
- `TaskAnims.cpp`, the chunk's fourth unit (about 70 functions), isn't started.

## Learned

- Three new symptoms:
  - `docs/symptoms/two-compares-merged-it-ne.md`.
  - `docs/symptoms/bool-call-result-cmp-one.md`.
  - `docs/symptoms/destructor-d1-instead-of-d2.md`.
- A `switch`'s case order and an explicit `case 0: break;` decide the order of its hoisted GOT loads in the literal
  pool. `CCover::Update` needed `case 0` first, then the cases in source order 2, 1, 3. The pool came out in the
  reverse of the cases' source order without it.
- `CPlayerRelationshipRecorder::AddRelationship` only ever looks at slot 0: its loop returns after the first
  iteration. `RecordRelationshipWithPlayer` calls `IsKillPedTask` where `IsFleePedTask` was likely meant. Both are the
  original's behaviour.
- `CCoverPoint::CanAccomodateAnotherPed` returns true for a vehicle cover point whose second slot is taken. That
  looks like a bug, but it's what the original does.
- Cover points from vehicles need the vehicle flag `bDoesProvideCover`.

## Next

- `TaskAnims.cpp` for #169.
