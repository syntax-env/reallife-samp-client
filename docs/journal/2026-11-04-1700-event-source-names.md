# 2026-11-04: the Event units' source types and event limit from the DWARF (#321)

**Done**

- `CEventSource` gets the DWARF's anonymous enum in the class (`EventSources.h:11`): `EVENT_SOURCE_UNDEFINED` 0,
  `_PLAYER`, `_FRIEND`, `_THREAT`, then `MAX_NUM_EVENT_SOURCES`.
  - `ComputeEventSourceType` returns `EVENT_SOURCE_THREAT`, `_FRIEND` and `_UNDEFINED` by name.
  - `return pSourcePed->IsPlayer();` stays: its 1 is `EVENT_SOURCE_PLAYER` and its 0 `_UNDEFINED`. The comment says
    so, replacing the numbers #1583's comment listed.
- `CEventGroup` gets the DWARF's `MAX_NUM_EVENTS` (16, an anonymous enum in the class, `EventGroup.h:23`). It sizes
  `m_events` and `Reorganise`'s local copy and bounds the constructor's loop and `Add`'s room test.
- Checks: `make` is identical, and the format check passes.

**Next**

- Events.cpp stores `ComputeEventSourceType`'s result in `iEventSourceType` (4 places). Its uses there can take the
  names in that unit's chunk.
