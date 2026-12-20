# 2026-11-30: #2815, the constants in roadblocks, entryexits and garages

**Done**

- `#define`s, names ours (none of these units' remaining numbers has a name in the original's DWARF):
  - `roadblocks.cpp`: the creation and pairing distances, the pairing dot, the peds' and cars' removal-range times,
    the objects' lifetime, the gang road block fires, the up vector's limit.
  - `entryexits.h`/`.cpp`: the visible entity list's size, the search square, the markers' range, the all-day
    shut time, the warp distance.
  - `garages.h`: the garage array's, safe houses' and stored car mods' sizes; `garages.cpp`: the message duration,
    the event delay, the respray and bomb costs, the doors' speeds, the tidy distance.
- Model IDs stay numbers.

**Next**

- The rest of Control (`carctrl.cpp`, `pickups.cpp`, `cheat.cpp`, the script units).
