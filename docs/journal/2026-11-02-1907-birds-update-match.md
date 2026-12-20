# 2026-11-02: CBirds::Update matches (#1221)

**Done**

- `CBirds::Update` matches from source, so `birds.o` has no rows left in `config/nonmatching.csv` (7/7 functions).
  The flight update copies `pBird->DesiredSpeed` into the DWARF's `DesiredSpeed` local before `SpeedChange` and
  uses the copy, and the circling rotation's constant is `0.002f` (ours had `0.003f`, which the function graft hid).
- New symptom: `docs/symptoms/unused-dwarf-local-copy-reorders-loads-for-rank.md`.

**Learned**

- The row's note had the mechanism right (`Speed.z` ranked above `1 - SpeedChange` in the join block). The fix
  was to move `DesiredSpeed`'s three loads ahead of `ms_fTimeStep`'s: the original's line 922 has a
  `DesiredSpeed.z` load, and the DWARF has the otherwise unused `DesiredSpeed` local (no location).
- A row in `config/nonmatching.csv` can hide more than the difference its note describes: check the whole function
  with `funcdiff` once the first difference is gone.

**Next**

- Nothing left in #1221.
