# 2026-11-30: #2815, our names for the ped creation and removal distances

## Done

- population.h: `PED_CREATION_MIN_RADIUS` (42.5f), `PED_CREATION_MAX_RADIUS` (50.5f), `PED_CREATION_CLOSE_RADIUS`
  (25.0f), `PED_CREATION_CLOSE_DEPTH` (10.0f), `PED_CULL_EXTRA_FAR_RADIUS` (105.0f) and `PED_CULL_RADIUS` (75.5f),
  from AddToPopulation's and GeneratePedsAtAttractors' radius parameters and ManagePed's removal tests; used in
  Population.cpp and PedGroup.cpp. Ours, marked unconfirmed.

## Learned

- The world-sector arithmetic (`x / 50.0f + 60.0f`, clamped to 119; `CWorld::GetSector`'s 120) repeats in 22 units
  across Core, Control, Renderer, Collision, Peds, Task and Vehicles: its names belong in Core's World.h, so they're
  left to that directory's sweep rather than copied into each unit.

## Next

- PlayerPed's and PedIntelligence's tuning values.
