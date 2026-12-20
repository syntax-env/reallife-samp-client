# 2026-11-04: the water creatures' ids from the DWARF (#341)

**Done**

- `WaterCreatures.h` now has the DWARF's anonymous enum (`WaterCreatures.h:37`): `WC_FISH1` 0 to `WC_DOLPHIN` 6, then
  `MAX_WATER_CREATURE_MODELS`. It's the index into `WaterCreatureManager_c::ms_waterCreatureInfos`, whose size it
  now gives.
- `WaterCreatures.cpp`:
  - The jellyfish tests (`id == 3 || id == 4`, in `Init` and `Update`) are `WC_JELLYFISH1` / `WC_JELLYFISH2`.
  - `GetRandomWaterCreatureId` reads as the weighted pick it is: a fish 80% of the time (`WC_FISH1` up to
    `WC_JELLYFISH1`), a jellyfish 10%, the turtle 7%, the dolphin 3%. Enum arguments still pick
    `GetRandomNumberInRange`'s `int32` overload.
- Checks: `make` is identical, and the format check passes.

**Learned**

- Nothing else in the chunk has a DWARF name:
  - Transmission.cpp's `nFasterCheat` is a plain `uint8` parameter.
  - VehicleAnimGroupData.cpp's offset indices (`k`, `offsetType`) are plain ints.
  - WaterCreatures.cpp's `ObjectCreatedBy = 5` is the value `Object.h` calls `HAND_OBJECT`. That name is ours and
    unconfirmed, and it doesn't fit a fish, so it stays a number. The value has more users than hand objects.
