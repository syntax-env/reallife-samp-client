# 2026-11-03: trafficlights.cpp's light cycle explained (#1577)

**Done**

- The code already read naturally, with names for the light states and directions, so this pass only adds
  comments:
  - The shared cycle: 16384 ticks of 2 ms, about 33 s. The comment gives each direction's green/yellow/red phases
    and the pedestrians' red/walk/flashing.
  - `ShouldCarStopForLight`: which links it checks and the stopping distance (12 m, or 6 m on the very old link).
  - The `_Visual` variants blink yellow during the LA riots.
  - Each light's corona id is the entity's address plus the effect index.
  - The yellow walk sign falls through to green's draw every other 256 ms (the `default:` falls through on purpose).
- Checks: `make` is identical, and the format check passes.
