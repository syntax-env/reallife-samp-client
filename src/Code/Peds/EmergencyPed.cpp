#include "EmergencyPed.h"
#include "../Vehicles/Vehicle.h"

CEmergencyPed::CEmergencyPed(uint32 PedType, uint32 PedModelIndex)
    : CPed(PedType)
{
    SetModelIndex(PedModelIndex);
    m_PedSpeechAudioEntity.Initialise(this);
}

void CEmergencyPed::ProcessControl()
{
    CPed::ProcessControl();
    if (GetWasPostponed())
        return;
    if (GetPedState() == PED_DEAD)
        return;
    GetWeapon()->Update(NULL);
    if (GetPedState() == PED_DIE)
        return;
    // the original updates the weapon a second time here
    GetWeapon()->Update(NULL);
}

bool CEmergencyPed::InRange(CPed *pInjuredPed)
{
    CVector vecToAmbulance;
    if (m_pMyVehicle)
    {
        vecToAmbulance = m_pMyVehicle->GetPosition() - pInjuredPed->GetPosition();
        if (vecToAmbulance.Magnitude() > 30.0f)
            return false;
    }
    return true;
}
