# 2026-11-03: pedpath.cpp's route search and phones.cpp's ringing explained (#1560)

**Done**

- Comments only. The units already read naturally.
  - `CPedPath::CalcPedRoute`:
    - a 40x40 grid of 0.7 m cells, centred between the two points
    - the target must be within 85% of the 28 m grid
    - vehicles and objects block cells unless `Flag` is 1
    - the search spreads from the target through a distance-bucketed queue (a straight step costs 5, a diagonal 7)
      until it reaches the start, then walks back down the distances
  - `PossiblyAddThisNode`: moves a node into a shorter bucket (32767: not reached yet).
  - `PhonePickUpCB`: queues the messages (3 s each, controls off until done), then leaves the phone quiet for good,
    or for 60 s when it repeats.
  - `CPhoneInfo::Update`:
    - a ringing phone wobbles in alternate 1.88 s spells and is answered by a player on foot within 1 m
    - a phone counts as nearby within 80 m (checked every 16 frames) until 100 m
- Checks: `make` is identical, and the format check passes.
