#include "DamageMgr.h"
#include "Automobile.h"
#include "../Core/General.h"

extern const float DAMAGE_THESHOLD;
const float DAMAGE_THESHOLD = 150.0f;
// in the original's DWARF (DamageMgr.cpp:19), referenced only from code that left nothing (no 220 in this unit)
static const float DAMAGE_ENGINE_THRESHOLD = 220.0f;

float G_aComponentDamage[7] = {2.5f, 1.25f, 3.2f, 1.4f, 2.5f, 2.8f, 0.5f};

bool CDamageManager::GetComponentGroup(tComponent Component, tComponentGroup *pComponentGroup, uint8 *pComponentNumber)
{
    *pComponentNumber = DAMAGE_COMPONENT_NONE;

    if (Component >= CT_PANEL_FRONT_LEFT)
    {
        if (Component >= CT_PANEL_FRONT_BUMPER)
            *pComponentGroup = CG_BUMPER;
        else
            *pComponentGroup = CG_PANEL;

        *pComponentNumber = Component - CT_PANEL_FRONT_LEFT;
        return true;
    }
    else if (Component >= CT_DOOR_BONNET)
    {
        if (Component == CT_DOOR_BONNET)
            *pComponentGroup = CG_BONNET;
        else if (Component == CT_DOOR_BOOT)
            *pComponentGroup = CG_BOOT;
        else
            *pComponentGroup = CG_DOOR;

        *pComponentNumber = Component - CT_DOOR_BONNET;
        return true;
    }
    else if (Component >= CT_WHEEL_FRONT_LEFT)
    {
        *pComponentGroup = CG_WHEEL;
        *pComponentNumber = Component - CT_WHEEL_FRONT_LEFT;
        return true;
    }
    else if (Component >= CT_ENGINE)
    {
        *pComponentGroup = CG_ENGINE;
        *pComponentNumber = 0;
        return true;
    }

    return false;
}

void CDamageManager::ResetDamageStatus()
{
    Int32 C;

    m_Engine = 0;
    for (C = 0; C < MAX_WHEELS; C++)
        m_Wheel[C] = DT_WHEEL_INTACT;
    for (C = 0; C < MAX_DOORS; C++)
        m_Door[C] = DT_DOOR_INTACT;

    m_Lights = 0;
    m_Panels = 0;
}

void CDamageManager::SetLightStatus(eLights LightID, uint32 Status)
{
    uint8 Shift = LightID * 2;
    uint32 lStatus = Status;

    m_Lights &= ~(3 << Shift);

    m_Lights |= lStatus << Shift;
}

uint32 CDamageManager::GetLightStatus(eLights LightID) const
{
    uint8 Shift = LightID * 2;

    return (m_Lights >> Shift) & 3;
}

void CDamageManager::SetPanelStatus(int32 PanelID, uint32 Status)
{
    uint8 Shift = PanelID * 4;
    uint32 lStatus = Status;

    m_Panels &= ~(15 << Shift);

    m_Panels |= lStatus << Shift;
}

uint32 CDamageManager::GetPanelStatus(int32 PanelID) const
{
    uint8 Shift = PanelID * 4;

    return (m_Panels >> Shift) & 15;
}

void CDamageManager::SetWheelStatus(int32 WheelID, uint32 Status)
{
    m_Wheel[WheelID] = Status;
}

uint32 CDamageManager::GetWheelStatus(int32 WheelID) const
{
    return m_Wheel[WheelID];
}

void CDamageManager::SetDoorStatus(eDoors DoorID, uint32 Status)
{
    switch (DoorID)
    {
    case BONNET:
    case BOOT:
    case FRONT_LEFT_DOOR:
    case FRONT_RIGHT_DOOR:
    case REAR_LEFT_DOOR:
    case REAR_RIGHT_DOOR:
        m_Door[DoorID] = Status;
        break;
    default:
        break;
    }
}

void CDamageManager::SetDoorStatus(int32 iDoorIndex, uint32 Status)
{
    switch (iDoorIndex)
    {
    case CAR_DOOR_RF:
        SetDoorStatus(FRONT_RIGHT_DOOR, Status);
        break;
    case CAR_DOOR_RR:
        SetDoorStatus(REAR_RIGHT_DOOR, Status);
        break;
    case CAR_DOOR_LF:
        SetDoorStatus(FRONT_LEFT_DOOR, Status);
        break;
    case CAR_DOOR_LR:
        SetDoorStatus(REAR_LEFT_DOOR, Status);
        break;
    }
}

uint32 CDamageManager::GetDoorStatus(eDoors DoorID) const
{
    switch (DoorID)
    {
    case BONNET:
    case BOOT:
    case FRONT_LEFT_DOOR:
    case FRONT_RIGHT_DOOR:
    case REAR_LEFT_DOOR:
    case REAR_RIGHT_DOOR:
        return m_Door[DoorID];
    default:
        return DT_DOOR_MISSING;
    }
}

uint32 CDamageManager::GetDoorStatus(int32 iDoorIndex) const
{
    uint32 r = DT_DOOR_MISSING;
    switch (iDoorIndex)
    {
    case CAR_DOOR_RF:
        r = GetDoorStatus(FRONT_RIGHT_DOOR);
        break;
    case CAR_DOOR_RR:
        r = GetDoorStatus(REAR_RIGHT_DOOR);
        break;
    case CAR_DOOR_LF:
        r = GetDoorStatus(FRONT_LEFT_DOOR);
        break;
    case CAR_DOOR_LR:
        r = GetDoorStatus(REAR_LEFT_DOOR);
        break;
    default:
        r = DT_DOOR_MISSING;
        break;
    }
    return r;
}

void CDamageManager::SetEngineStatus(uint32 Status)
{
    if (Status > ENGINE_STATUS_MAX)
        m_Engine = ENGINE_STATUS_MAX;
    else
        m_Engine = Status;
}

uint32 CDamageManager::GetEngineStatus() const
{
    return m_Engine;
}

void CDamageManager::SetAeroplaneCompStatus(int32 CompID, uint32 Status)
{
    uint8 nCompIndex = CompID - 12;
    uint8 Shift = nCompIndex * 2;
    uint32 lStatus = Status;

    m_Panels &= ~(3 << Shift);

    m_Panels |= lStatus << Shift;
}

uint32 CDamageManager::GetAeroplaneCompStatus(int32 CompID) const
{
    uint8 nCompIndex = CompID - 12;
    uint8 Shift = nCompIndex * 2;

    return (m_Panels >> Shift) & 3;
}

bool CDamageManager::ProgressDoorDamage(uint8 ComponentNumber, CAutomobile *pCar)
{
    uint32 Status = GetDoorStatus((eDoors)ComponentNumber);

    switch (Status)
    {
    case DT_DOOR_INTACT:
    case DT_DOOR_SWINGING_FREE:
        pCar->Door[ComponentNumber].Open(0.0f);
        Status = DT_DOOR_BASHED;
        break;
    case DT_DOOR_BASHED:
        Status = DT_DOOR_BASHED_AND_SWINGING_FREE;
        break;
    case DT_DOOR_BASHED_AND_SWINGING_FREE:
        if (CGeneral::GetRandomNumber() & 7)
            return false;
        Status = DT_DOOR_MISSING;
        break;
    case DT_DOOR_MISSING:
        return false;
    }

    SetDoorStatus((eDoors)ComponentNumber, Status);
    return true;
}

bool CDamageManager::ProgressEngineDamage(float fDamageMultiplier)
{
    return false;
}

bool CDamageManager::ProgressPanelDamage(uint8 ComponentNumber)
{
    uint8 Status = GetPanelStatus(ComponentNumber);

    if (Status == DT_PANEL_MISSING)
        return false;

    if (Status == DT_PANEL_BASHED2)
    {
        if (ComponentNumber == WINDSCREEN_PANEL)
        {
            if (CGeneral::GetRandomNumber() & 1)
                return false;
        }
        else if (CGeneral::GetRandomNumber() & 7)
            return false;
    }

    SetPanelStatus(ComponentNumber, Status + 1);
    return true;
}

bool CDamageManager::ProgressWheelDamage(uint8 ComponentNumber)
{
    uint8 Status = GetWheelStatus(ComponentNumber);

    if (Status == DT_WHEEL_MISSING)
        return false;

    SetWheelStatus(ComponentNumber, Status + 1);
    return true;
}

bool CDamageManager::ProgressAeroplaneDamage(uint8 ComponentNumber)
{
    uint8 Status = GetAeroplaneCompStatus(ComponentNumber);

    if (Status == DT_PLANE_MISSING)
        return false;

    SetAeroplaneCompStatus(ComponentNumber, Status + 1);
    return true;
}

bool CDamageManager::ApplyDamage(CAutomobile *pAutomobile, tComponent Component, float fImpact, float fDamageMultiplier)
{
    tComponentGroup ComponentGroup;
    uint8 ComponentNumber;

    if (!pAutomobile->m_nAutomobileFlags.bCanBeVisiblyDamaged)
        return false;

    GetComponentGroup(Component, &ComponentGroup, &ComponentNumber);

    float fDamageValue = G_aComponentDamage[ComponentGroup] * fImpact;

    if (Component == CT_PANEL_WINDSCREEN)
        fDamageValue = fDamageValue * 0.6f;

    if (fDamageValue > DAMAGE_THESHOLD)
    {
        switch (ComponentGroup)
        {
        case CG_WHEEL:
            ProgressWheelDamage(ComponentNumber);
            break;
        case CG_DOOR:
        case CG_BONNET:
        case CG_BOOT:
            if (ProgressDoorDamage(ComponentNumber, pAutomobile))
                pAutomobile->SetDoorDamage((eDoors)ComponentNumber, false);
            break;
        case CG_PANEL:
            // a side panel's light (the panels and lights share their order) is smashed, then the panel takes damage
            // as a bumper does
            SetLightStatus((eLights)ComponentNumber, DT_LIGHT_SMASHED);
        case CG_BUMPER:
            if (ProgressPanelDamage(ComponentNumber))
            {
                if (ComponentGroup == CG_BUMPER)
                    pAutomobile->SetBumperDamage((ePanels)ComponentNumber, false);
                else
                    pAutomobile->SetPanelDamage((ePanels)ComponentNumber, false);
            }
            break;
        default:
            break;
        }

        return true;
    }

    return false;
}

void CDamageManager::FuckCarCompletely(bool bKeepWheels)
{
    Int16 C;

    if (!bKeepWheels)
        m_Wheel[CGeneral::GetRandomNumberInRange(0, 3)] = DT_WHEEL_MISSING;

    for (C = 0; C < MAX_DOORS; C++)
        m_Door[C] = DT_DOOR_MISSING;

    for (C = 0; C < 3; C++)
    {
        ProgressPanelDamage(FRONT_BUMPER);
        ProgressPanelDamage(REAR_BUMPER);
    }

    m_Lights = 0;
    m_Panels = 0;
    m_Engine = ENGINE_STATUS_MAX;
}

int32 CDamageManager::GetCarNodeIndexFromPanel(ePanels PanelIndex)
{
    int32 CarNodeIndex = -1;

    switch (PanelIndex)
    {
    case FRONT_LEFT_PANEL:
        CarNodeIndex = CAR_WING_LF;
        break;
    case FRONT_RIGHT_PANEL:
        CarNodeIndex = CAR_WING_RF;
        break;
    case WINDSCREEN_PANEL:
        CarNodeIndex = CAR_WINDSCREEN;
        break;
    case FRONT_BUMPER:
        CarNodeIndex = CAR_BUMPFRONT;
        break;
    case REAR_BUMPER:
        CarNodeIndex = CAR_BUMPREAR;
        break;
    default:
        break;
    }

    return CarNodeIndex;
}

int32 CDamageManager::GetCarNodeIndexFromDoor(eDoors DoorIndex)
{
    int32 CarNodeIndex = -1;

    switch (DoorIndex)
    {
    case BONNET:
        CarNodeIndex = CAR_BONNET;
        break;
    case BOOT:
        CarNodeIndex = CAR_BOOT;
        break;
    case FRONT_LEFT_DOOR:
        CarNodeIndex = CAR_DOOR_LF;
        break;
    case FRONT_RIGHT_DOOR:
        CarNodeIndex = CAR_DOOR_RF;
        break;
    case REAR_LEFT_DOOR:
        CarNodeIndex = CAR_DOOR_LR;
        break;
    case REAR_RIGHT_DOOR:
        CarNodeIndex = CAR_DOOR_RR;
        break;
    default:
        break;
    }

    return CarNodeIndex;
}
