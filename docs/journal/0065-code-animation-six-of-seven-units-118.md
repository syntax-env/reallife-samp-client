# 2026-10-20: Code/Animation, six of seven units (#118)

**Done**

- `AnimBlendAssocGroup`, `AnimBlendAssociation`, `AnimBlendClumpData`, `AnimBlendHierarchy`, `AnimBlendNode` and
  `AnimBlendSequence` build from `src/`: 107 functions, all matching. `AnimBlendUpdate` (seven frame-update
  callbacks of 0.8 to 2 KB) is left for later.
- Headers:
  - `AnimBlendNode.h` is new.
  - The keyframe, sequence, hierarchy, association, clump-data and association-group headers have the
    declarations and inline accessors these units use.
  - `CAnimBlock` and the animation array are in `AnimManager.h`.
  - Compressed keyframes and their (de)compression inlines are in `AnimBlendKeyFrame.h` and `AnimBlendSequence.h`.
  - `IsClumpSkinned` and `AtomicRemoveAnimFromSkinCB` are in `handy.h`.
- `CQuaternion`'s `QuaternionData` and four-float constructors are inline and call `Set`. `CVector * float` calls
  `float * CVector`. Both follow the DWARF's inlined-call trees; the whole build stays identical.

**Learned**

- Constructors whose stores come out in the wrong order, with the vtable store last in the DWARF line table, use a
  member initializer list. The `ClearListLink` call goes in the body.
- A global defined in a unit that no function uses (`gbInAnimCallback`) still has to be defined there. If it
  isn't, `.dynsym` loses an entry and the whole link shifts. Comparing each piece's symbols with our object's
  (`llvm-nm`) finds it.
- The operand order of a compare against a call decides whether a load is redone after the call (the original
  reloads `pHierarchy->GetHashKey()` after `CKeyGen::GetUppercaseKey`, so the call comes first).
- The select polarity of `if (!flag) x *= y` depends on how the flag is tested. `!(bits & F)` gives the inverted
  `it` predicate; `!IsFlagSet(F)` (an inline returning `bool`) gives the original's. That held in all six callers.
- `strcmpIgnoringDigits`' order of tests came from an empty `if` with an `else if (a != b) return false;`.

**Next**

- `AnimBlendUpdate` (#118's last unit), then the next chunks.
