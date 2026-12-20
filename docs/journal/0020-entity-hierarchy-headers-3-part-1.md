# 2026-10-21: Entity hierarchy headers (#3, part 1)

**Done**

- Merged #208 (FAKEMATCH, playbook, skill) and #209 (RenderWare headers); #2 closed.
- #3: the entity hierarchy's 44 headers (the classes and what they include), all passing `--check-src`;
  `tools/vtables.py` checks vtables against the original's, and all 21 match. `CPlaceable`'s most-used inline bodies
  written from their users' code.

**Learned**

- A derived class's trivial destructor is an alias of its base's (constructor aliases), so the original's vtable
  slot carries the base's name.
- Game headers shouldn't take the generator's `X.cpp.h` declarations wholesale (data definitions, include cycles).

**Next**

- The remaining 549 inline bodies of #3, most-used first; then #4 (core systems).
