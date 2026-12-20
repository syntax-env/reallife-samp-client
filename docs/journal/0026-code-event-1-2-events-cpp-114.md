# 2026-10-19: Code/Event (1/2), Events.cpp (#114)

**Done**

- Every function of `Events.cpp` is written in `wip/Code/Event/Events.cpp` (777 in the compiled unit, including the
  inline copies it emits): 760 match. The 17 that don't are same-size or a few bytes off; the unit stays in `wip/`
  until they do, as `config/nonmatching.csv` takes only one or two.
- Headers the unit needed: partial `Renderer/2DEffect.h`, `Renderer/weather.h`, `Peds/population.h`,
  `Task/TaskCarAccessories.h`, `Task/TaskCarUtils.h`, `Core/Stats.h`, `Core/Haptics.h` (with the TouchSense
  wrappers), `Core/localisation.h`, `Animation/RpAnimBlend.h`; inline bodies for `CMatrix::GetRight/GetUp`, the fight
  and use-gun tasks' accessors, `CTaskComplexWalkRoundCar`'s getters; defines for `MISSION_CHAR` and the abort
  priorities (not in the DWARF).
- `tools/locals.py`: an original function's parameters, locals and inlined calls from the DWARF.

**Learned**

- The DWARF drops an inlined call whose instructions all fold away (an accessor turned into an address, a
  `GetMatrix` CSE'd with an earlier one): its absence from `locals.py`'s list proves nothing.
- More shapes, now in the playbook's symptom table: inline bodies for accessors (an out-of-line one blocks CSE),
  `case` order for the literal pool, `+=` over a fall-through, where a guard sits relative to an inline call, one
  loop vs two, unrolled `||` conditions.
- gta-reversed's reconstruction (PC) gave `ComputeDamageAnim`'s structure; the Android code differs in places
  (random choices through `GetRandomNumberInRange`, a constant knock-down health).

**Next**

- The 17 near misses (most are block layout or register allocation), then move the unit to `src/` and open the PR.
- FAKEMATCH cleanup issue #215 (`InformRespectedFriends`'s index through a second variable).
