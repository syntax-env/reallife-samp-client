# Constants then a register is an initialiser and one `if`, a register alone an `if`/`else`

Family: 4.11

**Symptom:** the bytes match (the value is a select or a phi either way), but the location lists differ: the original
has `=80 d8`, `=1000 r3`, `=0x3f800000 d0` (a constant, then the register) where ours has only the register, or the
other way round. Or the original has two constants (`=4 =1284`) that ours doesn't have in that order.

**Try:** read the list as the order the source assigned in:
- **Constant(s), then the register:** the local is initialised at its declaration and one `if` overwrites it:
  `float radius = 80.0f; if (currArea != AREA_MAIN_MAP) radius = 40.0f;` (`AddModelsToRequestList`),
  `fFrequencyScaling = 1.0f;` then `if (walk) fFrequencyScaling = 0.75f;`, `fSign = -1.0f; if (bPlus) ...`
  (`ModifyHandlingValue`), `playerId = 0; if (...) playerId = 1;` (Heli and Planes). Not an `if`/`else` or a `?:`.
- **The register alone:** an `if`/`else` that assigns in both arms, with no initialiser: `dir2` in
  `Shop_PlaceEdgeUnits`, `numPedsToCreate` in `UpdateOfficePeds`. `CAnimBlendNode::Update`'s `fAlpha = 0.0f;` then
  `if (dt != 0) fAlpha = ...;` gave an `=0` range the original lacks; `fAlpha = 0.0f` in an `else` gave its single
  register range.
- **Two constants in the other order:** the same initialiser and `if` with the test turned round. The initialiser's
  constant comes first, so the list says which value the source wrote first: a RenderWare flag whose original list
  is `=4 =1284` had its `if` the other way round from the draft's.

When the select is computed before the `if`'s constant takes over, the register can come first instead:
`StoreRealTimeShadow`'s `SHADOW_SCALE_FACTOR` is `d0 =2.25f` for `= 1.5f; if (!GetIsTypePed()) = 2.25f;`.

A probe confirms the three shapes: `float r = 80.0f; if (c) r = 40.0f;` gives `=80 =40 d0`, the mirror `float r =
40.0f; if (!c) r = 80.0f;` gives `=40 =80 d0`, and the `if`/`else` gives `d0` alone. With a call in the `if`, `int n =
5; if (c) n = h();` gives `=+5 r0 r0`, the `if`/`else` gives `r0 r0`.

**Why:** an initialiser's `dbg.value` sits in the entry block, so it gives a range from the declaration on whatever
happens to the `if`. An `if`/`else`'s arms hold nothing but their `dbg.value`s once the stores are promoted, and
SimplifyCFG folds them into the select or phi without them, leaving only its register. Why a lone `if`'s constant
survives in the probe is **unconfirmed** (`tools/cc-debug.sh ... -mllvm -print-after-all` would show which pass
keeps it).

A parameter clamped in place works the same way: `if (limit < 20.0f) limit = 20.0f;` gives
`UpdateCutsceneObjectBoundingBox` its `=20f` range
(`docs/symptoms/inlined-parameter-with-a-constant-range-was-clamped-in-place.md`). A leading constant the code never
loads can also be an `if` that folded away: `Kitchen_FurnishEdges`' `sinkPos = -1; if (m_box->m_tWindowStart != -1)
sinkPos = m_box->m_tWindowStart;` (**unconfirmed** which test).

Sources: `docs/journal/2026-11-29-2156-dwarf-renderer-specialfx-shadows-streaming.md`,
`2026-11-29-2340-dwarf-renderer-effects-interiors.md`, `2026-11-29-2326-dwarf-renderer-animation-1.md`,
`2026-11-30-0010-dwarf-control-scripts-onsctime-curves-carai.md`, `2026-11-29-2336-dwarf-vehicles-core.md`,
`2026-11-29-2337-dwarf-vehicles-rest-buildings.md`, `2026-11-30-0037-dwarf-pedsp-1.md`,
`2026-11-30-0037-dwarf-animq-2.md`, `2026-11-30-0052-dwarf-rw-rest-2.md`.
