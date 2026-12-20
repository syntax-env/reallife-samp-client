#include "VehicleModelInfo.h"
#include "ModelInfo.h"
#include "../Animation/AnimManager.h"
#include "../Control/cheat.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/weather.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include "../../RWMBR/SDK/plugin/matfx/rpmatfx.h"
#include "../../RWMBR/SDK/src/texdb/batexdb.h"
#include "../../RWMBR/SDK/world/bamatlst.h"
#include "../../RWMBR/SDK/world/bamesh.h"
#include <string.h>
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
// the marker colours a vehicle's materials are painted with: which light a lights material is (SetEditableMaterialsCB)
#define LIGHT_COLOUR_FRONT_LEFT 0x00afff
#define LIGHT_COLOUR_FRONT_RIGHT 0xc8ff00
#define LIGHT_COLOUR_REAR_LEFT 0x00ffb9
#define LIGHT_COLOUR_REAR_RIGHT 0x003cff
// and which of the vehicle's four colours a body material takes
#define BODY_COLOUR_1 0x00ff3c
#define BODY_COLOUR_2 0xaf00ff
#define BODY_COLOUR_3 0xffff00
#define BODY_COLOUR_4 0xff00ff
#define PINK_CAR_COLOUR 126  // the colour index the pink cars cheat paints every colour
#define ENVMAP_DISABLE 0xffff  // SetEnvironmentMapAtomicCB's data: no material effects
#define COMPONENT_NONE 15  // a component rule's empty four-bit slot

// defined in NodeNamePlugin.cpp; which header declares it isn't in the DWARF
const char *GetFrameNodeName(RwFrame *pFrame);

int8 CVehicleModelInfo::ms_compsToUse[2] = {-2, -2};

bool gbUseCarColTex;

CPool<CVehicleModelInfo::CVehicleStructure, CVehicleModelInfo::CVehicleStructure>
    *CVehicleModelInfo::CVehicleStructure::m_pInfoPool;

RwSurfaceProperties gLightSurfProps = {5.0f, 0.0f, 1.0f};
RwSurfaceProperties gLightOffSurfProps = {0.0f, 0.0f, 1.0f};

RwRGBA CVehicleModelInfo::ms_vehicleColourTable[128];
RwTexture *CVehicleModelInfo::ms_pLightsTexture;
RwTexture *CVehicleModelInfo::ms_pLightsOnTexture;
int16 CVehicleModelInfo::ms_numWheelUpgrades[4];
int16 CVehicleModelInfo::ms_upgradeWheels[4][15];
int8 CVehicleModelInfo::ms_compsUsed[2];
uint8 CVehicleModelInfo::ms_currentCol[4];
RwTexture *CVehicleModelInfo::ms_pRemapTexture;
CVehicleModelInfo::CLinkedUpgradeList CVehicleModelInfo::ms_linkedUpgrades;

RwTexture *gpWhiteTexture;

bool CVehicleModelInfo::ms_lightsOn[4];

static RwObjectNameIdAssocation carIds[] = {
    {"chassis", 1, 0},
    {"wheel_rf_dummy", 2, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", 3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", 4, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", 5, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", 6, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", 7, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", 8,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR | VEHCOMP_TOP},
    {"door_rr_dummy", 9,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR | VEHCOMP_TOP},
    {"door_lf_dummy", 10,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR | VEHCOMP_TOP},
    {"door_lr_dummy", 11,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR | VEHCOMP_TOP},
    {"bump_front_dummy", 12, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", 13, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", 14, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", 15, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", 16, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", 17, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR | VEHCOMP_TOP},
    {"windscreen_dummy", 18, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"exhaust_ok", 19, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", 20, 0},
    {"misc_b", 21, 0},
    {"misc_c", 22, 0},
    {"misc_d", 23, 0},
    {"misc_e", 24, 0},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 13, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 14, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"ug_bonnet", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_left", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_right", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_dam", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_left_dam", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_right_dam", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_spoiler", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_spoiler_dam", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_wing_left", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_wing_right", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_frontbullbar", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_backbullbar", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_lights", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_lights_dam", 13, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_roof", 14, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_nitro", 15, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation truckIds[] = {
    {"chassis", 1, 0},
    {"wheel_rf_dummy", 2, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", 3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", 4, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", 5, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", 6, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", 7, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", 8, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", 9,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", 10, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", 11,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"bump_front_dummy", 12, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", 13, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", 14, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", 15, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", 16, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", 17, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"windscreen_dummy", 18, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"transmission_f", 19, 0},
    {"transmission_r", 20, 0},
    {"loadbay", 21, VEHCOMP_DAMAGEABLE},
    {"misc_a", 22, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 13, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 14, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation quadIds[] = {
    {"chassis", 1, 0},
    {"wheel_rf_dummy", 2, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", 3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", 4, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", 5, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", 6, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", 7, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", 8, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", 9,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", 10, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", 11,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"body_front_dummy", 12, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"body_rear_dummy", 13, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"suspension_rf", 14, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"suspension_lf", 15, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"rear_axle", 16, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"handlebars", 17, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"misc_a", 18, VEHCOMP_DAMAGEABLE},
    {"misc_b", 19, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 13, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 14, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation heliIds[] = {
    {"chassis", 1, 0},
    {"wheel_rf_dummy", 2, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", 3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", 4, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", 5, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", 6, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", 7, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", 8, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FRONTDOOR | VEHCOMP_DONTCULL},
    {"door_rr_dummy", 9,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_REARDOOR | VEHCOMP_DONTCULL},
    {"door_lf_dummy", 10, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FRONTDOOR | VEHCOMP_DONTCULL},
    {"door_lr_dummy", 11,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_REARDOOR | VEHCOMP_DONTCULL},
    {"static_rotor", 12, VEHCOMP_DAMAGEABLE | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_rotor", 13, VEHCOMP_DAMAGEABLE | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"static_rotor2", 14, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_rotor2", 15, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"rudder", 16, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevators", 17, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", 18, VEHCOMP_DAMAGEABLE},
    {"misc_b", 19, VEHCOMP_DAMAGEABLE},
    {"misc_c", 20, VEHCOMP_DAMAGEABLE},
    {"misc_d", 21, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 13, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 14, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation planeIds[] = {
    {"chassis", 1, 0},
    {"wheel_rf_dummy", 2, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", 3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", 4, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", 5, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", 6, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", 7, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", 8, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_rr_dummy", 9, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_lf_dummy", 10, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_lr_dummy", 11, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"static_prop", 12, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop", 13, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"static_prop2", 14, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop2", 15, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"rudder", 16, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevator_l", 17, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevator_r", 18, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"aileron_l", 19, VEHCOMP_DAMAGEABLE},
    {"aileron_r", 20, VEHCOMP_DAMAGEABLE},
    {"gear_l", 21, 0},
    {"gear_r", 22, 0},
    {"misc_a", 23, 0},
    {"misc_b", 24, 0},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"aileron_pos", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"elevator_pos", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"rudder_pos", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"wingtip_pos", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 13, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 14, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation boatIds[] = {
    {"boat_moving_hi", 1, 0},
    {"boat_rudder_hi", 3, 0},
    {"boat_flap_left", 4, 0},
    {"boat_flap_right", 5, 0},
    {"boat_rearflap_left", 6, 0},
    {"boat_rearflap_right", 7, 0},
    {"static_prop", 8, VEHCOMP_REAR | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop", 9, VEHCOMP_REAR | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"static_prop2", 10, VEHCOMP_REAR | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop2", 11, VEHCOMP_REAR | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"windscreen_hi_ok", 2, VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"ped_frontseat", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation trainIds[] = {
    {"door_lf_dummy", 1, VEHCOMP_DAMAGEABLE | VEHCOMP_LEFT},
    {"door_rf_dummy", 2, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT},
    {"wheel_rf1_dummy", 3, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rf2_dummy", 4, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rf3_dummy", 5, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb1_dummy", 6, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb2_dummy", 7, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb3_dummy", 8, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf1_dummy", 9, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lf2_dummy", 10, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lf3_dummy", 11, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb1_dummy", 12, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb2_dummy", 13, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb3_dummy", 14, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"bogie_front", 15, VEHCOMP_PARENT_CLONE},
    {"bogie_rear", 16, VEHCOMP_CLONE},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_left_entry", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {"ped_mid_entry", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {"ped_right_entry", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation fakeHeliIds[] = {
    {"chassis_dummy", 1, VEHCOMP_DAMAGEABLE},
    {"toprotor", 2, VEHCOMP_ALPHA},
    {"backrotor", 3, VEHCOMP_ALPHA},
    {"tail", 4, 0},
    {"topknot", 5, 0},
    {"skid_left", 6, 0},
    {"skid_right", 7, 0},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation fakePlaneIds[] = {
    {"wheel_front_dummy", 2, 0},
    {"wheel_rear_dummy", 3, 0},
    {"propeller", 4, VEHCOMP_FRONT | VEHCOMP_ALPHA},
    {"light_tailplane", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"light_left", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"light_right", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation bikeIds[] = {
    {"chassis_dummy", 1, 0},
    {"forks_front", 2, 0},
    {"forks_rear", 3, 0},
    {"wheel_front", 4, 0},
    {"wheel_rear", 5, 0},
    {"mudguard", 6, 0},
    {"handlebars", 7, 0},
    {"misc_a", 8, 0},
    {"misc_b", 9, 0},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"bargrip", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation bmxIds[] = {
    {"chassis_dummy", 1, 0},
    {"forks_front", 2, 0},
    {"forks_rear", 3, 0},
    {"wheel_front", 4, 0},
    {"wheel_rear", 5, 0},
    {"handlebars", 6, 0},
    {"chainset", 7, 0},
    {"pedal_r", 8, 0},
    {"pedal_l", 9, 0},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"bargrip", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation trailerIds[] = {
    {"chassis", 1, 0},
    {"wheel_rf_dummy", 2, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", 3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", 4, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", 5, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", 6, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", 7, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", 8, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", 9,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", 10, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", 11,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"bump_front_dummy", 12, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", 13, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", 14, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", 15, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", 16, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", 17, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"windscreen_dummy", 18, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"exhaust_ok", 19, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", 20, VEHCOMP_DAMAGEABLE},
    {"misc_b", 21, VEHCOMP_DAMAGEABLE},
    {"misc_c", 22, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", 4, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", 5, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", 1, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", 2, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", 3, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", 6, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", 7, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", 8, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", 9, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", 10, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", 11, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", 12, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", 13, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", 14, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};
VehicleDesc CVehicleModelInfo::ms_vehicleDescs[] = {
    {carIds},   {truckIds},    {quadIds},      {heliIds}, {planeIds}, {boatIds},
    {trainIds}, {fakeHeliIds}, {fakePlaneIds}, {bikeIds}, {bmxIds},   {trailerIds},
};

CVehicleModelInfo::CVehicleStructure::CVehicleStructure()
{
    int32 i;

    for (i = 0; i < VEHICLE_MAX_POSNS; i++)
        m_positions[i] = CVector(0.0f, 0.0f, 0.0f);

    for (i = 0; i < VEH_UPGRADE_MAX; i++)
        m_upgrades[i].parentCompId = -1;

    for (i = 0; i < 6; i++)
    {
        m_pXtraAtomic[i] = NULL;
        m_pXtraAtomicLOD[i] = NULL;
    }
    m_numXtraAtomics = 0;

    m_nFlagDamageModelsAvailable = 0;
}

CVehicleModelInfo::CVehicleStructure::~CVehicleStructure()
{
    for (int32 i = 0; i < m_numXtraAtomics; i++)
    {
        RwFrame *pFrame = RpAtomicGetFrame(m_pXtraAtomic[i]);
        RpAtomicDestroy(m_pXtraAtomic[i]);

        if (m_pXtraAtomicLOD[i])
            RpAtomicDestroy(m_pXtraAtomicLOD[i]);

        RwFrameDestroy(pFrame);
    }
}

void CVehicleModelInfo::ShutdownLightTexture()
{
    if (ms_pLightsTexture)
    {
        RwTextureDestroy(ms_pLightsTexture);
        ms_pLightsTexture = NULL;
    }

    if (ms_pLightsOnTexture)
    {
        RwTextureDestroy(ms_pLightsOnTexture);
        ms_pLightsOnTexture = NULL;
    }
}

void CVehicleModelInfo::CLinkedUpgradeList::AddUpgradeLink(int16 m1, int16 m2)
{
    m_model1[m_number] = m1;
    m_model2[m_number] = m2;
    m_number++;
}

int16 CVehicleModelInfo::CLinkedUpgradeList::FindOtherUpgrade(int16 modelId) const
{
    int32 i = m_number;

    while (i--)
    {
        if (m_model1[i] == modelId)
            return m_model2[i];
        if (m_model2[i] == modelId)
            return m_model1[i];
    }

    return -1;
}

static RwTextureCallBackFind gDefaultFindCB;

RwTexture *CVehicleModelInfo::FindTextureCB(const char *pTexname)
{
    TextureDatabaseRuntime::Register(TextureDatabaseRuntime::GetDatabase("txd"));
    RwTexture *pTexture = TextureDatabaseRuntime::GetTexture(pTexname);
    return pTexture;
}

void CVehicleModelInfo::UseCommonVehicleTexDicationary()
{
    gDefaultFindCB = RwTextureGetFindCallBack();
    RwTextureSetFindCallBack(FindTextureCB);
}

void CVehicleModelInfo::StopUsingCommonVehicleTexDicationary()
{
    RwTextureSetFindCallBack(gDefaultFindCB);
    gDefaultFindCB = NULL;
}

CVehicleModelInfo::CVehicleModelInfo()
{
    m_pStructure = NULL;
    m_numPossibleColours = 0;
    m_animFileIndex = -1;
    m_flags = 0;

    for (int32 i = 0; i < VEH_UPGRADE_MAX; i++)
        m_upgradeModels[i] = -1;

    for (int32 i = 0; i < 4; i++)
        m_remaps[i] = NULL;
}

void CVehicleModelInfo::SetAnimFile(const char *pName)
{
    if (!strcasecmp(pName, "null"))
    {
        m_animFileIndex = -1;
        return;
    }

    m_animFileIndex = (u_native) new char[strlen(pName) + 1];
    strcpy((char *)m_animFileIndex, pName);
}

void CVehicleModelInfo::ConvertAnimFileIndex()
{
    if (m_animFileIndex == -1)
        return;

    int32 index = CAnimManager::GetAnimationBlockIndex((char *)m_animFileIndex);

    delete[] (char *)m_animFileIndex;
    m_animFileIndex = index;
}

void CVehicleModelInfo::SetClump(RpClump *pClump)
{
    m_pStructure = new CVehicleStructure;

    CClumpModelInfo::SetClump(pClump);
    SetAtomicRenderCallbacks();
    SetFrameIds(ms_vehicleDescs[m_vehicleType].pAssocArray);
    SetRenderPipelines();

    PreprocessHierarchy();

    ReduceMaterialsInVehicle();

    FindEditableMaterialList();

    SetCarCustomPlate();
}

RwObject *CVehicleModelInfo::CreateInstance()
{
    RpClump *pClump = (RpClump *)CClumpModelInfo::CreateInstance();

    if (m_pStructure->m_numXtraAtomics)
    {
        RwFrame *pParentFrame;

        if (m_vehicleType < VEHICLE_TYPE_BOAT || m_vehicleType == VEHICLE_TYPE_BIKE ||
            m_vehicleType == VEHICLE_TYPE_BMX)
        {
            pParentFrame = CClumpModelInfo::GetFrameFromId(pClump, CAR_CHASSIS);

            if (pParentFrame == NULL)
                pParentFrame = RpClumpGetFrame(pClump);
        }
        else
            pParentFrame = RpClumpGetFrame(pClump);

        int32 index = ChooseComponent();
        if (index != -1 && m_pStructure->m_pXtraAtomic[index])
        {
            RpAtomic *pAtomic = RpAtomicClone(m_pStructure->m_pXtraAtomic[index]);
            RwFrame *pFrame = RwFrameCreate();

            RwFrameTransform(pFrame, RwFrameGetMatrix(RpAtomicGetFrame(m_pStructure->m_pXtraAtomic[index])),
                             rwCOMBINEREPLACE);
            RpAtomicSetFrame(pAtomic, pFrame);

            RpClumpAddAtomic(pClump, pAtomic);

            if (m_pStructure->m_pXtraAtomicLOD[index])
            {
                RpAtomic *pAtomic2 = RpAtomicClone(m_pStructure->m_pXtraAtomicLOD[index]);
                RpAtomicSetFrame(pAtomic2, pFrame);
                RpClumpAddAtomic(pClump, pAtomic2);
            }

            RwFrameAddChild(pParentFrame, pFrame);
        }
        ms_compsUsed[0] = index;

        index = ChooseSecondComponent();
        if (index != -1 && m_pStructure->m_pXtraAtomic[index])
        {
            RpAtomic *pAtomic = RpAtomicClone(m_pStructure->m_pXtraAtomic[index]);
            RwFrame *pFrame = RwFrameCreate();

            RwFrameTransform(pFrame, RwFrameGetMatrix(RpAtomicGetFrame(m_pStructure->m_pXtraAtomic[index])),
                             rwCOMBINEREPLACE);
            RpAtomicSetFrame(pAtomic, pFrame);

            RpClumpAddAtomic(pClump, pAtomic);

            if (m_pStructure->m_pXtraAtomicLOD[index])
            {
                RpAtomic *pAtomic2 = RpAtomicClone(m_pStructure->m_pXtraAtomicLOD[index]);
                RpAtomicSetFrame(pAtomic2, pFrame);
                RpClumpAddAtomic(pClump, pAtomic2);
            }

            RwFrameAddChild(pParentFrame, pFrame);
        }
        ms_compsUsed[1] = index;
    }
    else
    {
        ms_compsUsed[0] = -1;
        ms_compsUsed[1] = -1;
    }

    RpClumpForAllAtomics(pClump, SetEnvironmentMapAtomicCB, (void *)0);

    return (RwObject *)pClump;
}

void CVehicleModelInfo::DisableEnvMap()
{
    if (m_pRwObject)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetEnvironmentMapAtomicCB, (void *)ENVMAP_DISABLE);
}

void CVehicleModelInfo::SetEnvMapCoeff(float coeff)
{
    UInt32 intCoeff = CMaths::Floor(coeff * 1000.0f);

    if (m_pRwObject)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetEnvMapCoeffAtomicCB, (void *)intCoeff);
}

void CVehicleModelInfo::DeleteRwObject()
{
    if (m_pStructure)
    {
        delete m_pStructure;
        m_pStructure = NULL;
    }

    CClumpModelInfo::DeleteRwObject();
}

RwFrame *CVehicleModelInfo::CollapseFramesCB(RwFrame *pFrame, void *pData)
{
    RwFrameForAllChildren(pFrame, CollapseFramesCB, pData);
    RwFrameForAllObjects(pFrame, MoveObjectsCB, pData);
    RwFrameDestroy(pFrame);

    return pFrame;
}

RwObject *CVehicleModelInfo::MoveObjectsCB(RwObject *pObj, void *pData)
{
    RpAtomicSetFrame((RpAtomic *)pObj, (RwFrame *)pData);

    return pObj;
}

RpAtomic *CVehicleModelInfo::HideDamagedAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

    if (strstr(GetFrameNodeName(pFrame), "_dam"))
    {
        rwObjectSetFlags(pAtomic, 0);
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    }
    else if (strstr(GetFrameNodeName(pFrame), "_ok"))
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_OK);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::HideAllComponentsAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);  // unused

    if (CVisibilityPlugins::GetAtomicId(pAtomic) & (u_native)pData)
        rwObjectSetFlags(pAtomic, 0);
    else
        rwObjectSetFlags(pAtomic, rpATOMICRENDER);

    return pAtomic;
}

RpMaterial *CVehicleModelInfo::HasAlphaMaterialCB(RpMaterial *pMaterial, void *pData)
{
    const RwRGBA *pColour = RpMaterialGetColor(pMaterial);

    if (pColour->alpha != 255)
    {
        *(bool *)pData = true;
        return NULL;
    }

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else if (!strncmp(pName, "windscreen", 10))
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_RealHeli(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (!strcmp(pName, "moving_rotor"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliRotorAlphaCB);
    else if (!strcmp(pName, "moving_rotor2"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliTailRotorAlphaCB);
    else if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else if (!strncmp(pName, "windscreen", 10))
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_BigVehicle(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                    CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                        CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_BigVehicle);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                        CVisibilityPlugins::RenderVehicleHiDetailCB_BigVehicle);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_Boat(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);
    bool hasAlpha = false;

    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

    if (!strcmp(pName, "boat_hi"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB_Boat);
    else if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleLoDetailCB_Boat);
    else if (hasAlpha)
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_Boat);
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB_Boat);

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_Heli(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (!strncmp(pName, "toprotor", 8))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliRotorAlphaCB);
    else if (!strncmp(pName, "rearrotor", 9))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliTailRotorAlphaCB);
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_Train(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                    CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderTrainHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderTrainHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

void CVehicleModelInfo::SetAtomicRenderCallbacks()
{
    switch (GetVehicleClass())
    {
    case VEHICLE_TYPE_TRAIN:
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_Train, NULL);
        break;
    case VEHICLE_TYPE_PLANE:
    case VEHICLE_TYPE_FAKE_PLANE:
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_BigVehicle, NULL);
        break;
    case VEHICLE_TYPE_BOAT:
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_Boat, m_pRwObject);
        break;
    default:
        if (GetVehicleClass() == VEHICLE_TYPE_HELI)
            RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_RealHeli, m_pRwObject);
        else
            RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB, m_pRwObject);
        break;
    }
}

RwObject *CVehicleModelInfo::SetAtomicFlagCB(RwObject *pObj, void *pData)
{
    CVisibilityPlugins::SetAtomicFlag((RpAtomic *)pObj, (u_native)pData);

    return pObj;
}

RwObject *CVehicleModelInfo::ClearAtomicFlagCB(RwObject *pObj, void *pData)
{
    CVisibilityPlugins::ClearAtomicFlag((RpAtomic *)pObj, (u_native)pData);

    return pObj;
}

RwObject *GetOkAndDamagedAtomicCB(RwObject *pObj, void *pData)
{
    if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObj) & VEHICLE_ATOMIC_OK)
        ((RpAtomic **)pData)[0] = (RpAtomic *)pObj;
    else if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObj) & VEHICLE_ATOMIC_DAMAGED)
        ((RpAtomic **)pData)[1] = (RpAtomic *)pObj;

    return pObj;
}

void CVehicleModelInfo::SetVehicleComponentFlags(RwFrame *pFrame, uint32 flags)
{
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(m_handlingId);

    if (flags & VEHCOMP_FLAT)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_FLAT);

    if (flags & VEHCOMP_DONTCULL)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);

    if (flags & VEHCOMP_UNIQUE_MATERIALS)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_UNIQUE_MATERIALS);

    if (flags & VEHCOMP_FRONT)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_FRONT);
    else
    {
        if ((flags & VEHCOMP_REAR) && ((pHandling->mFlags & MF_IS_VAN) || !(flags & (VEHCOMP_LEFT | VEHCOMP_RIGHT))))
            RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_REAR);
        else if (flags & VEHCOMP_LEFT)
            RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_LEFT);
        else if (flags & VEHCOMP_RIGHT)
            RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_RIGHT);
    }

    if ((flags & VEHCOMP_TOP) &&
        ((pHandling->mFlags & MF_IS_HATCHBACK) || (flags & (VEHCOMP_REARDOOR | VEHCOMP_FRONTDOOR))))
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_TOP);

    if (flags & VEHCOMP_REARDOOR)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_REARDOOR);
    else if (flags & VEHCOMP_FRONTDOOR)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_FRONTDOOR);

    if (flags & VEHCOMP_ALPHA)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_ALPHA);
}

void CVehicleModelInfo::PreprocessHierarchy()
{
    VehicleDesc *pVehicle = &ms_vehicleDescs[m_vehicleType];
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(m_handlingId);
    int32 i;
    RwFrame *pFrame;
    RwMatrix *pMatrix;
    RpAtomic *pAtomic;
    RpAtomic *pParentWheelAtomic = NULL;
    RpAtomic *pParentCloneAtomic = NULL;

    m_numDoors = 0;

    for (i = 0; pVehicle->pAssocArray[i].pName != NULL; i++)
    {
        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_POSITION | VEHCOMP_EXTRA | VEHCOMP_UPGRADE_POSN))
        {
            RwObjectNameAssoc nameAssoc;

            nameAssoc.pObject = NULL;
            nameAssoc.pName = pVehicle->pAssocArray[i].pName;
            RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromNameWithoutIdCB, &nameAssoc);
            if (nameAssoc.pObject)
            {
                pFrame = (RwFrame *)nameAssoc.pObject;
                if (pVehicle->pAssocArray[i].flags & VEHCOMP_POSITION)
                {
                    pMatrix = RwFrameGetMatrix(pFrame);

                    m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId] = CVector(*RwMatrixGetPos(pMatrix));

                    pFrame = RwFrameGetParent(pFrame);
                    if (pFrame)
                    {
                        while (RwFrameGetParent(pFrame))
                        {
                            pMatrix = RwFrameGetMatrix(pFrame);
                            RwV3dTransformPoints(&m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId],
                                                 &m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId], 1,
                                                 pMatrix);
                            pFrame = RwFrameGetParent(pFrame);
                        }
                    }

                    RwFrameDestroy((RwFrame *)nameAssoc.pObject);
                }
                else if (pVehicle->pAssocArray[i].flags & VEHCOMP_UPGRADE_POSN)
                {
                    const int32 id = pVehicle->pAssocArray[i].hierId;
                    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
                    RwFrame *pParentFrame = RwFrameGetParent(pFrame);
                    const int32 parentId = CVisibilityPlugins::GetFrameHierarchyId(pParentFrame);

                    m_pStructure->m_upgrades[id].posn = CVector(*RwMatrixGetPos(pMatrix));
                    m_pStructure->m_upgrades[id].quat.Set(*pMatrix);
                    m_pStructure->m_upgrades[id].parentCompId = parentId;
                }
                else
                {
                    RpAtomic *pAtomic1 = (RpAtomic *)GetFirstObject(pFrame);
                    RpAtomic *pAtomic2 = (RpAtomic *)GetSecondObject(pFrame);

                    RpClumpRemoveAtomic((RpClump *)m_pRwObject, pAtomic1);

                    if (RpGeometryGetFlags(RpAtomicGetGeometry(pAtomic1)) & rpGEOMETRYISLOD)
                    {
                        RpClumpRemoveAtomic((RpClump *)m_pRwObject, pAtomic2);

                        SetVehicleComponentFlags(pFrame, pVehicle->pAssocArray[i].flags);

                        m_pStructure->m_pXtraAtomicLOD[m_pStructure->m_numXtraAtomics] = pAtomic1;
                        m_pStructure->m_pXtraAtomic[m_pStructure->m_numXtraAtomics++] = pAtomic2;
                    }
                    else
                    {
                        SetVehicleComponentFlags(pFrame, pVehicle->pAssocArray[i].flags);
                        m_pStructure->m_pXtraAtomicLOD[m_pStructure->m_numXtraAtomics] = NULL;
                        m_pStructure->m_pXtraAtomic[m_pStructure->m_numXtraAtomics++] = pAtomic1;
                    }

                    RwFrameRemoveChild(pFrame);
                }
            }
        }

        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_PARENT_WHEEL | VEHCOMP_PARENT_CLONE))
        {
            RwObjectIdAssoc assoc;

            assoc.pObject = NULL;
            assoc.id = pVehicle->pAssocArray[i].hierId;
            RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromIdCB, &assoc);
            pFrame = (RwFrame *)assoc.pObject;

            while (pFrame)
            {
                if (GetFirstObject(pFrame))
                {
                    if (pVehicle->pAssocArray[i].flags & VEHCOMP_PARENT_WHEEL)
                        pParentWheelAtomic = (RpAtomic *)GetFirstObject(pFrame);
                    else
                        pParentCloneAtomic = (RpAtomic *)GetFirstObject(pFrame);
                    break;
                }

                pFrame = GetFirstChild(pFrame);
            }
        }
    }

    for (i = 0; pVehicle->pAssocArray[i].pName != NULL; i++)
    {
        RwObjectIdAssoc assoc;

        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_POSITION | VEHCOMP_EXTRA | VEHCOMP_UPGRADE_POSN))
            continue;

        assoc.pObject = NULL;
        assoc.id = pVehicle->pAssocArray[i].hierId;
        RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromIdCB, &assoc);

        if (assoc.pObject == NULL)
            continue;

        if (pVehicle->pAssocArray[i].flags & VEHCOMP_DOOR)
            m_numDoors++;

        if (pVehicle->pAssocArray[i].flags & VEHCOMP_DAMAGEABLE)
        {
            RpAtomic *pAtomics[2] = {NULL, NULL};

            RwFrameForAllChildren((RwFrame *)assoc.pObject, CollapseFramesCB, assoc.pObject);
            RwFrameUpdateObjects((RwFrame *)assoc.pObject);

            RwFrameForAllObjects((RwFrame *)assoc.pObject, GetOkAndDamagedAtomicCB, pAtomics);
            if (pAtomics[0] && pAtomics[1])
            {
                RpAtomicSetRenderCallBack(pAtomics[1], RpAtomicGetRenderCallBack(pAtomics[0]));

                m_pStructure->m_nFlagDamageModelsAvailable |= (1 << pVehicle->pAssocArray[i].hierId);
            }
        }

        SetVehicleComponentFlags((RwFrame *)assoc.pObject, pVehicle->pAssocArray[i].flags);

        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_WHEEL | VEHCOMP_PARENT_WHEEL))
        {
            if (pParentWheelAtomic)
            {
                if (!(pVehicle->pAssocArray[i].flags & VEHCOMP_PARENT_WHEEL))
                {
                    pAtomic = RpAtomicClone(pParentWheelAtomic);
                    RpAtomicSetFrame(pAtomic, (RwFrame *)assoc.pObject);
                    RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);

                    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);

                    if (pVehicle->pAssocArray[i].hierId != CAR_WHEEL_RF &&
                        pVehicle->pAssocArray[i].hierId != CAR_WHEEL_LF && (pHandling->mFlags & MF_DOUBLE_REAR_WHEELS))
                    {
                        pAtomic = RpAtomicClone(pParentWheelAtomic);
                        RwFrame *pExtraFrame = RwFrameCreate();
                        RpAtomicSetFrame(pAtomic, pExtraFrame);
                        RwFrameAddChild((RwFrame *)assoc.pObject, pExtraFrame);
                        RwMatrix *pExtraMatrix = RwFrameGetMatrix(pExtraFrame);
                        RwMatrixSetIdentityMacro(pExtraMatrix);
                        static float DOUBLE_WHEEL_POS_MULT = 1.15f;
                        RwMatrixGetPos(pExtraMatrix)->x = -0.25f * DOUBLE_WHEEL_POS_MULT;

                        RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);

                        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);
                    }
                }
                else
                {
                    RwFrameForAllChildren((RwFrame *)assoc.pObject, CollapseFramesCB, assoc.pObject);
                    RwFrameUpdateObjects((RwFrame *)assoc.pObject);
                    CVisibilityPlugins::SetAtomicRenderCallback(pParentWheelAtomic,
                                                                CVisibilityPlugins::RenderWheelAtomicCB);
                }
            }
        }
        else if ((pVehicle->pAssocArray[i].flags & VEHCOMP_CLONE) && pParentCloneAtomic)
        {
            pAtomic = RpAtomicClone(pParentCloneAtomic);
            RpAtomicSetFrame(pAtomic, (RwFrame *)assoc.pObject);
            RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);
        }
    }
}

// the frame ids (carIds) of wheel_lf, wheel_lb, wheel_rf and wheel_rb
static int32 wheelIds[4] = {CAR_WHEEL_LF, CAR_WHEEL_LR, CAR_WHEEL_RF, CAR_WHEEL_RR};

void CVehicleModelInfo::GetWheelPosn(int32 num, CVector &posn, bool bSkipTransforms)
{
    RwFrame *pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, wheelIds[num]);

    if (m_vehicleType == VEHICLE_TYPE_PLANE && !bSkipTransforms)
    {
        RwMatrix *pNodeLTM = RwMatrixCreate();
        *pNodeLTM = *RwFrameGetMatrix(pFrame);

        for (pFrame = RwFrameGetParent(pFrame); pFrame; pFrame = RwFrameGetParent(pFrame))
            RwMatrixTransform(pNodeLTM, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

        posn = *RwMatrixGetPos(pNodeLTM);

        RwMatrixDestroy(pNodeLTM);
    }
    else
    {
        RwMatrix *pMat = RwFrameGetMatrix(pFrame);
        posn.x = pMat->pos.x;
        posn.y = pMat->pos.y;
        posn.z = pMat->pos.z;
    }
}

bool CVehicleModelInfo::GetOriginalCompPosition(CVector &posn, int32 nId)
{
    RwFrame *pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, nId);
    if (pFrame)
    {
        RwMatrix *pMat = RwFrameGetMatrix(pFrame);
        posn.x = pMat->pos.x;
        posn.y = pMat->pos.y;
        posn.z = pMat->pos.z;

        return true;
    }

    return false;
}

bool IsValidCompRule(int32 rule)
{
    if (rule == COMPRULE_ONE_OF_IF_RAIN)
    {
        if (CWeather::OldWeatherType == WEATHER_RAINY_SF || CWeather::OldWeatherType == WEATHER_RAINY_COUNTRYSIDE ||
            CWeather::NewWeatherType == WEATHER_RAINY_SF || CWeather::NewWeatherType == WEATHER_RAINY_COUNTRYSIDE)
            return true;

        return false;
    }

    return true;
}

int32 GetListOfComponentsNotUsedByRules(uint32 mask, int32 numComps, int32 *pArray)
{
    int32 value;
    int32 array[6] = {0, 1, 2, 3, 4, 5};
    int32 i;
    int32 count = 0;

    // the first rule's extras (and any extra at all for COMPRULE_ANY) are taken
    if (((mask >> 12) & 0xf) && IsValidCompRule((mask >> 12) & 0xf))
    {
        if (((mask >> 12) & 0xf) == COMPRULE_ANY)
            return 0;

        for (i = 0; i < 3; i++)
        {
            value = (mask >> (4 * i)) & 0xf;
            if (value != COMPONENT_NONE)
                array[value] = COMPONENT_NONE;
        }
    }

    // and the second rule's
    if ((mask >> 28) && IsValidCompRule(mask >> 28))
    {
        for (i = 0; i < 3; i++)
        {
            value = (mask >> (4 * i + 16)) & 0xf;
            if (value != COMPONENT_NONE)
                array[value] = COMPONENT_NONE;
        }
    }

    for (i = 0; i < numComps; i++)
    {
        if (array[i] != COMPONENT_NONE)
        {
            *pArray++ = i;
            count++;
        }
    }

    return count;
}

int32 CountCompsInRule(int32 comps)
{
    int32 count = 0;

    while (comps)
    {
        if ((comps & 0xf) != COMPONENT_NONE)
            count++;
        comps >>= 4;
    }

    return count;
}

int32 ChooseComponent(int32 rule, int32 comps)
{
    int32 numComps;
    int32 rnd;

    switch (rule)
    {
    case COMPRULE_ONE_OF:
        numComps = CountCompsInRule(comps);
        rnd = CGeneral::GetRandomNumberInRange(0, numComps);
        return (comps >> (4 * rnd)) & 0xf;
    case COMPRULE_ONE_OF_IF_RAIN:
        numComps = CountCompsInRule(comps);
        rnd = CGeneral::GetRandomNumberInRange(0, numComps);
        return (comps >> (4 * rnd)) & 0xf;
    case COMPRULE_ONE_OF_OR_NONE:
        numComps = CountCompsInRule(comps);
        rnd = CGeneral::GetRandomNumberInRange(-1, numComps);
        if (rnd == -1)
            return -1;
        return (comps >> (4 * rnd)) & 0xf;
    case COMPRULE_ANY:
        return CGeneral::GetRandomNumberInRange(0, 5);
    }

    return -1;
}

int32 CVehicleModelInfo::ChooseComponent()
{
    int32 compArray[6];
    int32 number;
    int32 index = -1;

    if (ms_compsToUse[0] != -2)
    {
        index = ms_compsToUse[0];
        ms_compsToUse[0] = -2;
        return index;
    }

    if (((m_compRules >> 12) & 0xf) && IsValidCompRule((m_compRules >> 12) & 0xf))
        index = ::ChooseComponent((m_compRules >> 12) & 0xf, m_compRules & 0xfff);
    else if (CGeneral::GetRandomNumberInRange(0, 3) < 2)
    {
        number = GetListOfComponentsNotUsedByRules(m_compRules, m_pStructure->m_numXtraAtomics, compArray);
        if (number)
            index = compArray[CGeneral::GetRandomNumberInRange(0, number)];
    }

    return index;
}

int32 CVehicleModelInfo::ChooseSecondComponent()
{
    int32 compArray[6];
    int32 number;
    int32 index = -1;

    if (ms_compsToUse[1] != -2)
    {
        index = ms_compsToUse[1];
        ms_compsToUse[1] = -2;
        return index;
    }

    if ((m_compRules >> 28) && IsValidCompRule(m_compRules >> 28))
        index = ::ChooseComponent(m_compRules >> 28, (m_compRules >> 16) & 0xfff);
    else if (((m_compRules >> 12) & 0xf) && IsValidCompRule((m_compRules >> 12) & 0xf) &&
             CGeneral::GetRandomNumberInRange(0, 3) < 2)
    {
        number = GetListOfComponentsNotUsedByRules(m_compRules, m_pStructure->m_numXtraAtomics, compArray);
        if (number)
            index = compArray[CGeneral::GetRandomNumberInRange(0, number)];
    }

    return index;
}

bool CVehicleModelInfo::IsUpgradeAvailable(VehicleUpgradePosn upgrade)
{
    return m_pStructure->m_upgrades[upgrade].parentCompId >= 0;
}

// Gives a vehicle's materials their colours, lights and remap before it's rendered, storing each value it changes
// (gStoredMaterials: the address, the value's size, 4 or 8, and the old value) for ResetEditableMaterials. The
// modellers mark the materials by colour; matCol is the colour's red, green and blue as one little-endian word
// (0xBBGGRR)
RpMaterial *CVehicleModelInfo::SetEditableMaterialsCB(RpMaterial *pMat, void *pData)
{
    u_native **ppData = (u_native **)pData;
    int32 index;
    uint32 matCol = *(uint32 *)RpMaterialGetColor(pMat) & 0xffffff;

    if (ms_pRemapTexture && RpMaterialGetTexture(pMat) && !strncmp(RpMaterialGetTexture(pMat)->name, "remap", 5))
    {
        *(*ppData)++ = (u_native)&pMat->texture;
        *(*ppData)++ = 8;
        *(*ppData)++ = (u_native)pMat->texture;
        pMat->texture = ms_pRemapTexture;
    }

    if (RpMaterialGetTexture(pMat) == ms_pLightsTexture)
    {
        // a light: which one from its colour; it's drawn white, with the lit texture while the light is on
        switch (matCol)
        {
        case LIGHT_COLOUR_FRONT_LEFT:
            index = FRONT_LEFT_LIGHT;
            break;
        case LIGHT_COLOUR_FRONT_RIGHT:
            index = FRONT_RIGHT_LIGHT;
            break;
        case LIGHT_COLOUR_REAR_LEFT:
            index = REAR_LEFT_LIGHT;
            break;
        case LIGHT_COLOUR_REAR_RIGHT:
            index = REAR_RIGHT_LIGHT;
            break;
        default:
            index = -1;
            break;
        }

        *(*ppData)++ = (u_native)RpMaterialGetColor(pMat);
        *(*ppData)++ = 4;
        *(*ppData)++ = *(uint32 *)RpMaterialGetColor(pMat);

        *(uint32 *)RpMaterialGetColor(pMat) |= 0xffffff;

        if (index != -1 && ms_lightsOn[index])
        {
            *(*ppData)++ = (u_native)&pMat->texture;
            *(*ppData)++ = 8;
            *(*ppData)++ = (u_native)pMat->texture;
            *(*ppData)++ = (u_native)&pMat->surfaceProps;
            *(*ppData)++ = 8;
            *(*ppData)++ = *(u_native *)&pMat->surfaceProps;
            pMat->texture = ms_pLightsOnTexture;
            pMat->surfaceProps = gLightSurfProps;
        }
    }
    else
    {
        // a body colour: its four marker colours pick one of the vehicle's four colours (SetVehicleColour)
        switch (matCol)
        {
        case BODY_COLOUR_1:
            index = ms_currentCol[0];
            break;
        case BODY_COLOUR_2:
            index = ms_currentCol[1];
            break;
        case BODY_COLOUR_3:
            index = ms_currentCol[2];
            break;
        case BODY_COLOUR_4:
            index = ms_currentCol[3];
            break;
        default:
            return pMat;
        }

        *(*ppData)++ = (u_native)RpMaterialGetColor(pMat);
        *(*ppData)++ = 4;
        *(*ppData)++ = *(uint32 *)RpMaterialGetColor(pMat);
        RpMaterialGetColor(pMat)->red = ms_vehicleColourTable[index].red;
        RpMaterialGetColor(pMat)->green = ms_vehicleColourTable[index].green;
        RpMaterialGetColor(pMat)->blue = ms_vehicleColourTable[index].blue;
    }

    return pMat;
}

RpMaterial *RemoveWindowAlphaCB(RpMaterial *pMat, void *pData)
{
    u_native **ppData = (u_native **)pData;

    if (RpMaterialGetColor(pMat)->alpha != 255)
    {
        *(*ppData)++ = (u_native)RpMaterialGetColor(pMat);
        *(*ppData)++ = 4;
        *(*ppData)++ = *(uint32 *)RpMaterialGetColor(pMat);
        *(uint32 *)RpMaterialGetColor(pMat) = 0;
    }

    return pMat;
}

RpAtomic *CVehicleModelInfo::SetEditableMaterialsCB(RpAtomic *pAtomic, void *pData)
{
    if (RpAtomicGetFlags(pAtomic) & rpATOMICRENDER)
    {
        if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_DONTRENDERALPHA)
            RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), RemoveWindowAlphaCB, pData);

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetEditableMaterialsCB, pData);
    }

    return pAtomic;
}

static u_native gStoredMaterials[512];

void CVehicleModelInfo::SetEditableMaterials(RpClump *pClump)
{
    u_native *pData = gStoredMaterials;
    RpClumpForAllAtomics(pClump, SetEditableMaterialsCB, &pData);
    *pData = 0;
}

void CVehicleModelInfo::ResetEditableMaterials(RpClump *pClump)
{
    u_native *pData = gStoredMaterials;

    for (; pData[0]; pData += 3)
    {
        u_native *pValue = (u_native *)pData[0];
        int T = pData[1];
        if (T == 8)
            *pValue = pData[2];
        else
            *(uint32 *)pValue = pData[2];
    }
}

RpMaterial *CVehicleModelInfo::GetEditableMaterialListCB(RpMaterial *pMaterial, void *pData)
{
    VehicleColourCBData *pColourData = (VehicleColourCBData *)pData;
    RwTexture *pTex = RpMaterialGetTexture(pMaterial);

    if (pTex && !rwstrcmp(RwTextureGetName(pTex), "vehiclegrunge256"))
        pColourData->pModelInfo->m_aDirtMaterials[pColourData->numDirt++] = pMaterial;

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::GetEditableMaterialListCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, GetEditableMaterialListCB, pData);

    return pAtomic;
}

static int32 maxNumMat1;
static int32 maxNumMat2;
static int32 maxNumMat3;
static int32 maxNumMat4;
static int32 maxNumDirt;

void CVehicleModelInfo::FindEditableMaterialList()
{
    VehicleColourCBData cbData;

    cbData.pModelInfo = this;
    cbData.numMat1 = cbData.numMat2 = cbData.numMat3 = cbData.numMat4 = 0;
    cbData.numDirt = 0;

    RpClumpForAllAtomics(GetClump(), GetEditableMaterialListCB, &cbData);

    for (int32 i = 0; i < m_pStructure->m_numXtraAtomics; i++)
    {
        GetEditableMaterialListCB(m_pStructure->m_pXtraAtomic[i], &cbData);
        if (m_pStructure->m_pXtraAtomicLOD[i])
            GetEditableMaterialListCB(m_pStructure->m_pXtraAtomicLOD[i], &cbData);
    }

    m_firstColour[cbData.numMat1] = NULL;
    m_secondColour[cbData.numMat2] = NULL;
    m_thirdColour[cbData.numMat3] = NULL;
    m_fourthColour[cbData.numMat4] = NULL;
    if (cbData.numMat1 > maxNumMat1)
        maxNumMat1 = cbData.numMat1;
    if (cbData.numMat2 > maxNumMat2)
        maxNumMat2 = cbData.numMat2;
    if (cbData.numMat3 > maxNumMat3)
        maxNumMat3 = cbData.numMat3;
    if (cbData.numMat4 > maxNumMat4)
        maxNumMat4 = cbData.numMat4;
    if (cbData.numDirt > maxNumDirt)
        maxNumDirt = cbData.numDirt;

    m_lastCol[0] = 255;
    m_lastCol[1] = 255;
    m_lastCol[2] = 255;
    m_lastCol[3] = 255;
}

void CVehicleModelInfo::SetVehicleColour(uint8 col1, uint8 col2, uint8 col3, uint8 col4)
{
    ms_currentCol[0] = col1;
    ms_currentCol[1] = col2;
    ms_currentCol[2] = col3;
    ms_currentCol[3] = col4;
    m_lastCol[0] = col1;
    m_lastCol[1] = col2;
    m_lastCol[2] = col3;
    m_lastCol[3] = col4;
}

void CVehicleModelInfo::ChooseVehicleColour(uint8 &col1, uint8 &col2, uint8 &col3, uint8 &col4, int32 inc)
{
    if (m_numPossibleColours == 0 || CCheat::IsCheatActive(CCheat::BLACKCARS_CHEAT))
    {
        col1 = 0;
        col2 = 0;
        col3 = 0;
        col4 = 0;
        return;
    }

    if (CCheat::IsCheatActive(CCheat::PINKCARS_CHEAT))
    {
        col1 = PINK_CAR_COLOUR;
        col2 = PINK_CAR_COLOUR;
        col3 = PINK_CAR_COLOUR;
        col4 = PINK_CAR_COLOUR;
        return;
    }

    m_lastColUsed = (m_lastColUsed + inc) % m_numPossibleColours;
    col1 = m_possibleColours[0][m_lastColUsed];
    col2 = m_possibleColours[1][m_lastColUsed];
    col3 = m_possibleColours[2][m_lastColUsed];
    col4 = m_possibleColours[3][m_lastColUsed];

    // with a choice of colours, don't give a car of the player's model the player's colours: take the next ones
    if (m_numPossibleColours > 1)
    {
        CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);
        if (pPlayerVehicle && CModelInfo::GetModelInfo(pPlayerVehicle->GetModelIndex()) == this)
        {
            if (pPlayerVehicle->m_colour1 == col1 && pPlayerVehicle->m_colour2 == col2 &&
                pPlayerVehicle->m_colour3 == col3 && pPlayerVehicle->m_colour4 == col4)
            {
                m_lastColUsed = (m_lastColUsed + inc) % m_numPossibleColours;
                col1 = m_possibleColours[0][m_lastColUsed];
                col2 = m_possibleColours[1][m_lastColUsed];
                col3 = m_possibleColours[2][m_lastColUsed];
                col4 = m_possibleColours[3][m_lastColUsed];
            }
        }
    }
}

int32 CVehicleModelInfo::GetNumRemaps()
{
    int32 count = 0;

    while (m_remaps[count] != NULL && count < 4)
        count++;

    return count;
}

void CVehicleModelInfo::AddRemap(const char *textureName)
{
    int32 index = GetNumRemaps();
    m_remaps[index] = textureName;
}

void CVehicleModelInfo::AddWheelUpgrade(int32 wheelClass, int32 model)
{
    ms_upgradeWheels[wheelClass][ms_numWheelUpgrades[wheelClass]] = model;
    ms_numWheelUpgrades[wheelClass]++;
}

int32 CVehicleModelInfo::GetNumWheelUpgrades(int32 wheelClass)
{
    return ms_numWheelUpgrades[wheelClass];
}

int32 CVehicleModelInfo::GetWheelUpgrade(int32 wheelClass, int32 index)
{
    return ms_upgradeWheels[wheelClass][index];
}

void CVehicleModelInfo::DeleteVehicleColourTextures()
{
}

void CVehicleModelInfo::LoadEnvironmentMaps()
{
    char *environmentMapNames[6];  // unused

    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId, NULL);

    if (gpWhiteTexture == NULL)
    {
        gpWhiteTexture = RwTextureRead("white", NULL);
        *(uint8 *)&gpWhiteTexture->filterAddressing = rwFILTERLINEAR;
    }

    CTxdStore::PopCurrentTxd();
}

static RwFrame *pMatFxIdentityFrame;

void CVehicleModelInfo::ShutdownEnvironmentMaps()
{
    RwTextureDestroy(gpWhiteTexture);
    gpWhiteTexture = NULL;

    if (pMatFxIdentityFrame)
        RwFrameDestroy(pMatFxIdentityFrame);
    pMatFxIdentityFrame = NULL;
}

RpMaterial *CVehicleModelInfo::GetMatFXEffectMaterialCB(RpMaterial *pMaterial, void *pData)
{
    if (RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTNULL)
        return pMaterial;

    *(int32 *)pData = RpMatFXMaterialGetEffects(pMaterial);
    return NULL;
}

RpAtomic *CVehicleModelInfo::SetEnvironmentMapAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetEnvironmentMapCB, pData);

    return pAtomic;
}

RpMaterial *CVehicleModelInfo::SetEnvironmentMapCB(RpMaterial *pMaterial, void *pData)
{
    float coeff;  // unused

    // DisableEnvMap passes 0xffff: no effects at all
    if ((u_native)pData == ENVMAP_DISABLE)
    {
        RpMatFXMaterialSetEffects(pMaterial, rpMATFXEFFECTNULL);
    }
    else if (RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTENVMAP)
    {
        RpMatFXMaterialSetEnvMapFrame(pMaterial, pMatFxIdentityFrame);

        if (RpMaterialGetTexture(pMaterial) == NULL)
            RpMaterialSetTexture(pMaterial, gpWhiteTexture);

        RpMatFXMaterialSetEnvMapCoefficient(pMaterial, 0.25f);
    }

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::SetEnvMapCoeffAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetEnvMapCoeffCB, pData);

    return pAtomic;
}

RpMaterial *CVehicleModelInfo::SetEnvMapCoeffCB(RpMaterial *pMaterial, void *pData)
{
    UInt32 coeff = (u_native)pData;

    if (RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTENVMAP)
        RpMatFXMaterialSetEnvMapCoefficient(pMaterial, coeff / 1000.0f);

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::SetRenderPipelinesCB(RpAtomic *pAtomic, void *pData)
{
    return pAtomic;
}

void CVehicleModelInfo::SetRenderPipelines()
{
    CCarFXRenderer::CustomCarPipeClumpSetup((RpClump *)m_pRwObject);

    if (pMatFxIdentityFrame == NULL)
    {
        RwV3d axis = {1.0f, 0.0f, 0.0f};

        pMatFxIdentityFrame = RwFrameCreate();
        RwMatrixRotate(RwFrameGetMatrix(pMatFxIdentityFrame), &axis, 60.0f, rwCOMBINEREPLACE);

        RwFrameUpdateObjects(pMatFxIdentityFrame);
        RwFrameGetLTM(pMatFxIdentityFrame);
    }
}

void CVehicleModelInfo::SetCarCustomPlate()
{
    pCustomPlateMaterial = NULL;
    SetCustomCarPlateText(NULL);
    SetCustomCarPlateDesign(CARPLATE_DESIGN_DEFAULT);

    char plateText[9] = "DEFAULT";
    CCustomCarPlateMgr::GeneratePlateText(plateText, 8);

    RpMaterial *pMaterial =
        CCustomCarPlateMgr::SetupClump((RpClump *)m_pRwObject, plateText, GetCustomCarPlateDesign());
    if (pMaterial)
        pCustomPlateMaterial = pMaterial;
}

char *CVehicleModelInfo::GetCustomCarPlateText()
{
    if (tabCustomPlateText[0] == 0)
        return NULL;

    return tabCustomPlateText;
}

void CVehicleModelInfo::SetCustomCarPlateText(char *pText)
{
    if (pText)
        strncpy(tabCustomPlateText, pText, 8);
    else
        tabCustomPlateText[0] = 0;
}

int32 CVehicleModelInfo::GetMaximumNumberOfPassengersFromNumberOfDoors(int32 model_index)
{
    UInt8 num_of_doors;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(model_index);

    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BOAT || pModelInfo->GetVehicleClass() == VEHICLE_TYPE_TRAILER)
        return 0;

    switch (model_index)
    {
    case -1:
        num_of_doors = 3;
        break;
    case MODEL_HUNTER:
        num_of_doors = 1;
        break;
    case MODEL_FIRETRUK:
    case MODEL_JOURNEY:
        num_of_doors = 2;
        break;
    default:
        num_of_doors = pModelInfo->GetNumberOfDoors();
        break;
    }

    if (num_of_doors == 0)
    {
        if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_QUADBIKE ||
            pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE || pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BMX ||
            (pHandling->mFlags & MF_TANDEM_SEATING))
        {
            CVector vecSeatPos = pModelInfo->GetBackSeatPosn();
            if (vecSeatPos.x != 0.0f || vecSeatPos.y != 0.0f || vecSeatPos.z != 0.0f)
                return 1;
            return 0;
        }

        if (model_index == MODEL_RCBANDIT || model_index == MODEL_RCTIGER)
            return 0;

        return 1;
    }

    if (pHandling->mFlags & MF_TANDEM_SEATING)
        return (num_of_doors - 2) / 2;

    if (model_index == MODEL_BUS || model_index == MODEL_COACH)
        return 8;

    return num_of_doors - 1;
}

// the original's name: whatever search of the list it had before the append left no code, so every material is
// appended
static void AddUniqueMaterialToList(RpMaterialList *pMatList, RpMaterial *pMat)
{
    _rpMaterialListAppendMaterial(pMatList, pMat);
}

static RpAtomic *UseReducedMaterialListCB(RpAtomic *pAtomic, void *pData)
{
    RpMaterialList *pMatList = (RpMaterialList *)pData;
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpMesh *pMesh = (RpMesh *)(pGeom->mesh + 1);

    if (!(CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UNIQUE_MATERIALS))
    {
        for (int32 i = 0; i < pGeom->mesh->numMeshes; i++)
        {
            RpMaterial *pMat = pMesh->material;
            AddUniqueMaterialToList(pMatList, pMat);
            pMesh++;
        }
    }

    return pAtomic;
}

void CVehicleModelInfo::ReduceMaterialsInVehicle()
{
    RpMaterialList matList;
    RpClump *pClump = GetClump();

    CMemoryMgr::LockScratchPad();
    CMemoryMgr::InitScratchPad();

    matList.space = 20;
    matList.materials = (RpMaterial **)CMemoryMgr::Malloc(20 * sizeof(RpMaterial *));
    matList.numMaterials = 0;

    uint32 time = CTimer::GetCurrentTimeInCycles();

    RpClumpForAllAtomics(pClump, UseReducedMaterialListCB, &matList);
    for (int32 i = 0; i < m_pStructure->m_numXtraAtomics; i++)
    {
        UseReducedMaterialListCB(m_pStructure->m_pXtraAtomic[i], &matList);
        if (m_pStructure->m_pXtraAtomicLOD[i])
            UseReducedMaterialListCB(m_pStructure->m_pXtraAtomicLOD[i], &matList);
    }

    // timing left over from development: nothing reads it
    time = CTimer::GetCurrentTimeInCycles() - time;

    float timef = (float)time / CTimer::GetCyclesPerMillisecond();

    _rpMaterialListDeinitialize(&matList);

    CMemoryMgr::ReleaseScratchPad();

    CVisibilityPlugins::ClearClumpForAllAtomicsFlag(pClump, VEHICLE_ATOMIC_UNIQUE_MATERIALS);
}

void CVehicleModelInfo::SetupLightFlags(CVehicle *pVehicle)
{
    ms_lightsOn[FRONT_RIGHT_LIGHT] = pVehicle->m_bLightOnFR;
    ms_lightsOn[FRONT_LEFT_LIGHT] = pVehicle->m_bLightOnFL;
    ms_lightsOn[REAR_RIGHT_LIGHT] = pVehicle->m_bLightOnRR;
    ms_lightsOn[REAR_LEFT_LIGHT] = pVehicle->m_bLightOnRL;
}
