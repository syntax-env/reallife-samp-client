# Two architectures disagree on a store's path: an empty-looking branch that kept the early sink out

Family: 4.3

**Symptom:** the same store seems to sit on different paths per architecture. One binary has a phi of two local
vectors' addresses and both vectors on the stack; the other has them in registers, and the phi-free spelling that fits
it doesn't fit the first. Written the way the phi needs, the pre-inlining SimplifyCFG sinks the store from two arms of an
`if`/`else if`/`else` (the middle arm empty, so the join has two unconditional predecessors and one conditional),
SROA can't split the vectors and the frame grows. The line table has a gap in the middle arm in both binaries. The
sink is the same on both architectures, so no per-architecture spelling explains it: the frontend IR of those blocks
is the same.

**Try:** give the middle arm something that survives until inlining and then dies: with three unconditional
predecessors the sink needs all three blocks to end alike, so it stops. Armv7 then promotes the vectors, and arm64,
whose allocas survive SROA for another reason (its `operator-`s return in registers, so the two `DoorFront =` arms sink
into a `select` of addresses; armv7's `sret` temporaries don't), still gets the phi from the post-inlining SimplifyCFG.
Tell candidates apart with `tools/dwcmp.py --inlined` on the binary with the phi: in `CCamera::CamControl` (#2032) an
empty `CVector tmp;` matched both, but only a read of `pDoor2->GetPosition()` also gave the original's `this` for the
sunk inlined `GetPosition`. Check with `-mllvm -print-after-all`: the phi's first dump says which SimplifyCFG made it.
