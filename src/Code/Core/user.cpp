#include "user.h"
#include "Game.h"
#include "World.h"
#include "player.h"
#include "zones.h"
#include "../Control/entryexits.h"
#include "../FrontEnd/hud.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include <string.h>

CPlaceName CUserDisplay::PlaceName;
COnscreenTimer CUserDisplay::OnscnTimer;
CCurrentVehicle CUserDisplay::CurrentVehicle;

CPlaceName::CPlaceName()
{
    Init();
}

void CPlaceName::Init()
{
    pNavZone = NULL;
    Timer = 0;
}

GxtChar *CPlaceName::GetForMap(float x, float y)
{
    CVector PlayerPos(0.0f, 0.0f, 0.0f);
    {
        CPed *pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;
        if (pPlayerPed)
        {
            if (pPlayerPed->m_nPedFlags.bInVehicle)
                PlayerPos = pPlayerPed->m_pMyVehicle->GetPosition();
            else
            {
                PlayerPos = pPlayerPed->GetPosition();
                CEntryExitManager::GetPositionRelativeToOutsideWorld(PlayerPos);
            }
        }
    }
    CVector CursorPos(x, y, PlayerPos.z);
    CZone *CurrNavZone = CTheZones::FindSmallestZoneForPosition(&CursorPos, false);
    return CurrNavZone->GetTranslatedName();
}

void CPlaceName::Process()
{
    CPed *pPlayerPed;
    CVector PlayerPos;

    CZone *CurrNavZone;
    Bool8 bNewZone = false;

    pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

    if (pPlayerPed->m_nPedFlags.bInVehicle)
        PlayerPos = pPlayerPed->m_pMyVehicle->GetPosition();
    else
    {
        PlayerPos = pPlayerPed->GetPosition();
        CEntryExitManager::GetPositionRelativeToOutsideWorld(PlayerPos);
    }

    CurrNavZone = CTheZones::FindSmallestZoneForPosition(&PlayerPos, false);

    if (!CurrNavZone)
    {
        pNavZone = NULL;
        Timer = 0;
    }

    if (((CurrNavZone == pNavZone || CGame::currArea != AREA_MAIN_MAP) && pNavZone) ||
        (pNavZone && CurrNavZone && CurrNavZone->TextLabel == pNavZone->TextLabel))
    {
        bNewZone = false;
    }
    else
    {
        pNavZone = CurrNavZone;
        Timer = 250;
        bNewZone = true;
    }

    if (!bNewZone && Timer)
        Timer--;

    Display();
}

void CPlaceName::Display()
{
    GxtChar *DisplayName;
    if (pNavZone)
        DisplayName = pNavZone->GetTranslatedName();
    else
        DisplayName = NULL;
    CHud::SetZoneName(DisplayName, false);
}

void CPlaceName::ProcessAfterFrontEndShutDown()
{
    CHud::m_ZoneState = CHud::ZONE_OFF;
    CHud::m_pLastZoneName = NULL;
    Timer = 250;
}

CCurrentVehicle::CCurrentVehicle()
{
    Init();
}

void CCurrentVehicle::Init()
{
    pCurrentVehicle = NULL;
}

void CCurrentVehicle::Process()
{
    CPlayerInfo *pLocalPlayer = &CWorld::Players[CWorld::PlayerInFocus];
    if (pLocalPlayer->pPed->m_nPedFlags.bInVehicle)
        pCurrentVehicle = pLocalPlayer->pPed->m_pMyVehicle;
    else
        pCurrentVehicle = NULL;
    Display();
}

void CCurrentVehicle::Display()
{
    const char *AsciiDisplayName;
    GxtChar *DisplayName;

    CBaseModelInfo *pModelInfo;

    if (pCurrentVehicle)
    {
        pModelInfo = CModelInfo::GetModelInfo(pCurrentVehicle->GetModelIndex());

        AsciiDisplayName = ((CVehicleModelInfo *)pModelInfo)->GetGameName();
        DisplayName = TheText.Get(AsciiDisplayName);
        CHud::SetVehicleName(DisplayName);
    }
    else
        CHud::SetVehicleName(NULL);
}

void CUserDisplay::Init()
{
    PlaceName.Init();
    OnscnTimer.Init();
    CurrentVehicle.Init();
}

void CUserDisplay::Process()
{
    PlaceName.Process();
    OnscnTimer.Process();
    CurrentVehicle.Process();
}
