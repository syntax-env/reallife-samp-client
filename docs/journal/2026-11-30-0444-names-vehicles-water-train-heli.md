# 2026-11-30: names for the constants in WaterLevel, train, Heli, Planes, Bmx and WaterCreatures (#2815)

## Done

- `#define`s for the literals whose meaning wasn't obvious, all names ours (none of these units' DWARF has a
  name for them; `tools/cuenums.py --brief` reports 0 only in the original and 0 only in ours for each unit):
  - `WaterLevel.cpp` (13): the water map's block size, count and offset, the world edge (float and int forms,
    since the code writes both), the block entries' type shift and index mask, the interior height, the sea bed
    height, the outside-world block list's size, the limited depth and the height above water.
  - `train.cpp` (12) and `train.h` (2): the station count, track node default lighting, track file buffer, the
    station stop timings, the slow-down distance, the speed limit away from stations and the train creation
    checks; `CTrainNode`'s fixed-point coordinate and length scales in the header.
  - `Heli.cpp` (13): the search light's sample time, brightness distances, hours and cone segments; the police
    heli's gun damage and fire timings; the random heli check and the fly-away removal distance.
  - `Planes.cpp` (3), `Bmx.cpp` (3), `WaterCreatures.cpp` (4) and `WaterCreatures.h` (1, the creature pool's
    size).
- Model IDs left as numbers (#2817). Both builds identical.

## Learned

- `Bmx.cpp`'s `ConditionSatisfied(32)` is `CWidgetHelpText::CONDITION_FLAG_BUNNY_HOP`, but the original's
  `Bmx.cpp` doesn't list that constant, so it stays a number with a comment naming it.

## Next

- `Floater.cpp` and anything still left in `Code/Vehicles`.
