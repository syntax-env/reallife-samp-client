# 2026-10-19: Code/Event (2/2) decompiled (#115)

**Done**

- `Code/Event/EventGroup.cpp` (25 functions), `EventSources.cpp` (1) and the code-less `EventCounter.cpp` build from
  source; the library is identical with 17 units from source. Branched from #5's PR for its headers.
- `tools/graft.py` puts the mapping symbols before a function's static (a named local symbol), as the original
  does; the first unit with one (`GetEventGlobalGroup`'s `pEventGlobalGroup`).

**Learned**

- Shapes that mattered (now in the playbook's symptom table): a pointer kept in a local before a loop, an array
  element written again instead of the local, flags declared in reverse order, a separate `n++`, and
  `if (!a && !b) x = false;` over a default.

**Next**

- More `Code/Event`-related units: `Events.cpp` (#114) has 102 of its 149 functions in `wip/`.
