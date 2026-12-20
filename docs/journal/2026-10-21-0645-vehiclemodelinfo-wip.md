# Code/ModelInfo VehicleModelInfo.cpp in wip (#117, part 3)

## Done

- `VehicleModelInfo.cpp` is decompiled in `wip/` (84 of its 89 functions match; its first comment lists the rest).
  With it, all of Code/ModelInfo except that unit builds from source.
- Headers: `CVehicleModelInfo::CLinkedUpgradeList`'s constructor is inline (`VehicleModelInfo.h:313` in the static
  initializer), `handy.h` declares `GetSecondObject` and `GetFirstChild`, `rpmatfx.h` the MatFX setters the unit
  calls.

## Learned

- `VehicleModelInfo.cpp`'s functions sit in the order the unit first mentions them: `SetClump` is followed by the
  functions it calls (`SetAtomicRenderCallbacks`, `SetRenderPipelines`, `PreprocessHierarchy`, ...), though they're
  defined much later. Writing them in source order reproduces it: LLVM keeps a function where its first declaration
  or call put it.
- The frame-ID tables (`carIds` ... `trailerIds`) are file-scope statics in `.data`; their flags are frame/atomic
  flag combinations not named yet (naming issue). Model indices 407, 425, 431, 437, 441, 508, 564 and -1 in
  `GetMaximumNumberOfPassengersFromNumberOfDoors` are unnamed too.
- New symptoms: `switch-case-order-block-layout.md`, `countdown-loop-while-decrement.md`,
  `repeated-expression-not-local.md`. `IsValidCompRule` needed the `if (...) return true; return false;` form
  (`inline-bool-helper-if-return-true.md`).

## Next

- The remaining functions of `wip/Code/ModelInfo/VehicleModelInfo.cpp` (see its first comment).
