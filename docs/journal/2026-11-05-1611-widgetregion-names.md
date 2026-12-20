# WidgetRegion names (#304)

**Done**: named the WidgetRegion constructors' widget flags with `WIDGET_FLAG_*` (ColorPicker and PoolEnglish 4,
Response 8, Steer 0x20, Gang 0xc0c as four flags OR'ed together), WidgetRegionDriveHybrid's vehicle-type tests as
the DWARF's `VEHICLE_TYPE_BMX`/`PLANE`/`HELI` (10/4/3) and WidgetRegionLook's camera test as `CCam::MODE_AIMWEAPON`
(53).

**Learned**: `CVehicle::GetVehicleType()` returns an `int32`, so comparing with the `VehicleType` enum values gives
the same code.

**Next**: WidgetRegionHydraulics' `GetModelIndex()` switch uses model IDs, which the DWARF doesn't name.
