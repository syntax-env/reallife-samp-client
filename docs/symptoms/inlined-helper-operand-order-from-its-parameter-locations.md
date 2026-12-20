# An inlined helper's operand order shows in its parameters' locations

Family: 4.11

**Symptom:** the bytes match (the helper is commutative, or its operands end up in the same registers), but
`tools/dwcmp.py --inlined` flags one of its parameters: `inl!  MultNorm@231: a` with a register in the original and
no location in ours, or `Max@224: v1` with `=0` on one side only. Every copy of the helper in the function can show
it.

**Try:** swap the call's arguments so that each parameter gets the original's shape. A parameter bound to a constant
shows `const=N`/`=N`, one bound to a named local or a load shows a register, one bound to a temporary that folded
away shows nothing. `MultNorm@231: a` with a register in the original was `CMaths::MultNorm(aLights[Light].Red,
Multiplier)` against the draft's `MultNorm(Multiplier, aLights[Light].Red)` (`CPointLights::
GenerateLightsAffectingObject`), and `Max@224`'s `v1 =0` was `CMaths::Max(0.0f, ...)`. `RQES2ATCConversion`'s and
`DXTTextureSwizzler`'s `Max` is called `Max<unsigned int>(1, width / 4)`: the original's `x` is the constant 1. The
same reading gave `formation.cpp`'s `0.75f * Temp` and `vec * f` from the inlined `operator*` records.

§4.11 already reads a constant in `v1` on one side and `v2` on the other as the arguments the other way round. This
extends it to a register against none, which needs no constant.

Sources: `docs/journal/2026-11-30-0047-dwarf-animq-3.md`, `2026-11-30-0038-dwarf-rw-rest-1.md`,
`2026-11-29-2241-dwarf-task-allocator-gangs-player-seek.md`.
