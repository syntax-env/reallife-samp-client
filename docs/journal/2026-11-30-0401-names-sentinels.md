# 2026-11-30: #2815, our names for the "unset" sentinel values in Vehicles and Peds

## Done

- `FLYING_CONTROL_FROM_PAD` (`-9999.99f`, Vehicle.h): FlyingControl reads a control given as this from the pad
  (Vehicle's twelve tests, Automobile's and boat's calls). boat.cpp's `BOAT_HEADING_NOT_LOCKED` (fLockedHeading),
  Bike.cpp's `BIKE_LINE_UNSET_Z` (the wheel lines' start z before setup), Ped.cpp's `PED_NO_HIT_HEAD_HEIGHT`
  (m_fHitHeadHeight). Ours, marked unconfirmed.
