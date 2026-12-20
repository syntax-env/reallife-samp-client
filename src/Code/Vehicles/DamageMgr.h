#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "component.h"

class CAutomobile;

// Name ours, not the original's (unconfirmed): GetComponentGroup leaves this number on lookup failure.
#define DAMAGE_COMPONENT_NONE 254

// Engine status values (GetEngineStatus, SetEngineStatus). Names ours, not the original's (unconfirmed)
#define ENGINE_STATUS_MAX 250  // SetEngineStatus' clamp, the fully damaged engine a repair starts from
#define ENGINE_STATUS_ON_FIRE 225  // the status a car's engine is set to when its health drops into the fire range
#define ENGINE_STATUS_FIRE_OUT 215  // ExtinguishCarFire's status for a burning engine

// wheel status (anonymous in the DWARF)
enum
{
    DT_WHEEL_INTACT,
    DT_WHEEL_BURST,
    DT_WHEEL_MISSING,
};

// door status (anonymous in the DWARF, DamageMgr.h:49)
enum
{
    DT_DOOR_INTACT,
    DT_DOOR_SWINGING_FREE,
    DT_DOOR_BASHED,
    DT_DOOR_BASHED_AND_SWINGING_FREE,
    DT_DOOR_MISSING,
};

// light status (anonymous in the DWARF, DamageMgr.h:67)
enum
{
    DT_LIGHT_OK,
    DT_LIGHT_SMASHED,
};

// panel status (anonymous in the DWARF, DamageMgr.h:73)
enum
{
    DT_PANEL_INTACT,
    DT_PANEL_BASHED,
    DT_PANEL_BASHED2,
    DT_PANEL_MISSING,
};

// aeroplane component status (anonymous in the DWARF, DamageMgr.h:82)
enum
{
    DT_PLANE_INTACT,
    DT_PLANE_BASHED,
    DT_PLANE_MISSING,
};

typedef enum
{
    FRONT_LEFT_WHEEL,
    REAR_LEFT_WHEEL,
    FRONT_RIGHT_WHEEL,
    REAR_RIGHT_WHEEL,
    MAX_WHEELS,
} eWheels;

typedef enum
{
    BONNET,
    BOOT,
    FRONT_LEFT_DOOR,
    FRONT_RIGHT_DOOR,
    REAR_LEFT_DOOR,
    REAR_RIGHT_DOOR,
    MAX_DOORS,
} eDoors;

typedef enum
{
    FRONT_LEFT_PANEL,
    FRONT_RIGHT_PANEL,
    REAR_LEFT_PANEL,
    REAR_RIGHT_PANEL,
    WINDSCREEN_PANEL,
    FRONT_BUMPER,
    REAR_BUMPER,
    MAX_PANELS,
} ePanels;

typedef enum
{
    LEFT_HEADLIGHT,
    RIGHT_HEADLIGHT,
    LEFT_TAIL_LIGHT,
    RIGHT_TAIL_LIGHT,
    MAX_LIGHTS,
} eLights;

class CDamageManager
{
public:
    float fWheelDamageEffect;
    uint8 m_Engine;
    uint8 m_Wheel[4];
    uint8 m_Door[6];
    uint32 m_Lights;
    uint32 m_Panels;
    bool GetComponentGroup(tComponent Component, tComponentGroup *pComponentGroup, uint8 *pComponentNumber);
    bool ProgressEngineDamage(float fDamageMultiplier);
    bool ProgressDoorDamage(uint8 ComponentNumber, CAutomobile *pCar);
    bool ProgressPanelDamage(uint8 ComponentNumber);
    bool ProgressWheelDamage(uint8 ComponentNumber);
    bool ProgressAeroplaneDamage(uint8 ComponentNumber);
    CDamageManager()
    {
        ResetDamageStatus();
        fWheelDamageEffect = 0.5f;
    }
    void ResetDamageStatus();
    void SetLightStatus(eLights LightID, uint32 Status);
    uint32 GetLightStatus(eLights LightID) const;
    void SetPanelStatus(int32 PanelID, uint32 Status);
    uint32 GetPanelStatus(int32 PanelID) const;
    void SetWheelStatus(int32 WheelID, uint32 Status);
    uint32 GetWheelStatus(int32 WheelID) const;
    void SetDoorStatus(eDoors DoorID, uint32 Status);
    void SetDoorStatus(int32 iDoorIndex, uint32 Status);
    uint32 GetDoorStatus(int32 iDoorIndex) const;
    uint32 GetDoorStatus(eDoors DoorID) const;
    void SetEngineStatus(uint32 Status);
    uint32 GetEngineStatus() const;
    void SetAeroplaneCompStatus(int32 CompID, uint32 Status);
    uint32 GetAeroplaneCompStatus(int32 CompID) const;
    bool ApplyDamage(CAutomobile *pAutomobile, tComponent Component, float fImpact, float fDamageMultiplier);
    void DisplayDamageData();
    void FuckCarCompletely(bool bKeepWheels);
    static int32 GetCarNodeIndexFromPanel(ePanels PanelIndex);
    static int32 GetCarNodeIndexFromDoor(eDoors DoorIndex);
};
