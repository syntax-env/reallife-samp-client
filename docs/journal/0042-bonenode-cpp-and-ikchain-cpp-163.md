# 2026-10-19: BoneNode.cpp and IKChain.cpp (#163)

**Done**

- `Code/Ragdoll/BoneNode.cpp` (30 functions: the bone nodes, Euler/quaternion conversion, limits, slerp blending) and
  `IKChain.cpp` (46: the IK chains, the CCD solve in `MoveBonesToTarget` and the look-at and point-arm manager) build
  from source; the library is identical with 85 units from source. gta-reversed's `BoneNode.cpp`, `IKChain.cpp` and
  `IKChainManager.cpp` gave the logic; the mobile build skips the task-type checks and has the limit clamps compiled
  out (`ClampLimits*` are empty).
- RenderWare macros reproduced from RenderWare 3.7 (`rtquat.h`, new `tool/slerp/rtslerp.h`):
  `RtQuatConvertToMatrix`, `RtQuatModulusSquared`, `RtQuatReciprocal`, `RtQuatSlerp` and its sine
  (`RwSinMinusPiToPiMacro`, FreeBSD's `__kernel_sin` polynomial in float; its locals `z`, `v`, `r` are in the DWARF).
  Their bodies match the code term by term; which headers define them is unconfirmed.
- Header changes: `CEntity::GetRwMatrix` checks `m_pRwObject` (Entity.h lines 528 to 530); `List_c::GetHead` and
  `GetNext` are inline (fxList.h lines 122 and 123); the IK tasks in `TaskBasic.h`; `AnimBlendClumpData.h`,
  `RwStuff/handy.h`, `Effects/fxManager.h`; `RWPLUGINOFFSET`, `RwV3dAdd`, `RwV3dCrossProduct`.

**Learned**

- Reassociate canonicalises commutative operands by rank even without fast-math, ranking loads and calls by source
  position. `EulerToQuat` only matched once the cosines were all computed before the sines; the constraints on the
  call order could be solved by brute force from the original's operand orders.
- Four more symptom rows (that one, `180.0f / PI`, a `bool8` passed through a ternary, inline list accessors).

**Next**

- More unit chunks.
