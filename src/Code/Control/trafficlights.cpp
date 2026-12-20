#include "trafficlights.h"
#include "cheat.h"
#include "gamelogic.h"
#include "pathfind.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/weather.h"
#include "../Vehicles/Vehicle.h"

#define LIGHT_GREEN 0
#define LIGHT_YELLOW 1
#define LIGHT_RED 2
#define LIGHT_OFF 3

#define DIR_NORTH_SOUTH 1
#define DIR_WEST_EAST 2

UInt8 aTrafficLightColoursR[3] = {0, 255, 255};
UInt8 aTrafficLightColoursG[3] = {255, 128, 0};
UInt8 aTrafficLightColoursB[3] = {0, 0, 0};

bool DoesLineSegmentIntersect(float A1X, float A1Y, float A2X, float A2Y, float B1X, float B1Y, float B2X, float B2Y)
{
    if (((A2X - A1X) * (B1Y - A1Y) - (A2Y - A1Y) * (B1X - A1X)) *
            ((A2X - A1X) * (B2Y - A1Y) - (A2Y - A1Y) * (B2X - A1X)) >
        0.0f)
        return false;
    if (((B2X - B1X) * (A1Y - B1Y) - (B2Y - B1Y) * (A1X - B1X)) *
            ((B2X - B1X) * (A2Y - B1Y) - (B2Y - B1Y) * (A2X - B1X)) >
        0.0f)
        return false;
    return true;
}

// The car stops when one of its links (old, new, and very old while it's driven by physics) has traffic lights on
// the car's side (the Node1 test), they aren't green for the link's direction (or bDontCheckLights), and the car is
// less than 12 m short of them along the link (6 m on the very old link)
UInt8 CTrafficLights::ShouldCarStopForLight(CVehicle *pCar, bool bDontCheckLights)
{
    float Offset;

    if (pCar->GetVehicleAppearance() == APR_HELI || pCar->GetVehicleAppearance() == APR_PLANE)
        return false;

    if (!pCar->AutoPilot.OldLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.OldLink))
    {
        CCarPathLink *pLink = ThePaths.FindLinkPointer(pCar->AutoPilot.OldLink);
        if (pLink->TrafficLightsCycle)
        {
            if ((pLink->TrafficLightsNode1HasMoreNeighbours && pLink->Node1 == pCar->AutoPilot.OldNode) ||
                (!pLink->TrafficLightsNode1HasMoreNeighbours && pLink->Node1 != pCar->AutoPilot.OldNode))
            {
                if (!bDontCheckLights &&
                    (pLink->TrafficLightsCycle != DIR_NORTH_SOUTH || LightForCars1() == LIGHT_GREEN) &&
                    (pLink->TrafficLightsCycle != DIR_WEST_EAST || LightForCars2() == LIGHT_GREEN))
                    return false;

                Offset = (pCar->GetPosition().x - pLink->GetCoorsX()) * DIRB_TO_FLT(pLink->DirXb) +
                         (pCar->GetPosition().y - pLink->GetCoorsY()) * DIRB_TO_FLT(pLink->DirYb);
                if (pCar->AutoPilot.InvertDirOldLink == -1)
                {
                    if (Offset > 0.0f && Offset < 12.0f)
                        return true;
                }
                else
                {
                    if (Offset < 0.0f && Offset > -12.0f)
                        return true;
                }
            }
        }
    }

    if (!pCar->AutoPilot.NewLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.NewLink))
    {
        CCarPathLink *pLink = ThePaths.FindLinkPointer(pCar->AutoPilot.NewLink);
        if (pLink->TrafficLightsCycle)
        {
            if ((pLink->TrafficLightsNode1HasMoreNeighbours && pLink->Node1 == pCar->AutoPilot.NewNode) ||
                (!pLink->TrafficLightsNode1HasMoreNeighbours && pLink->Node1 != pCar->AutoPilot.NewNode))
            {
                if (!bDontCheckLights &&
                    (pLink->TrafficLightsCycle != DIR_NORTH_SOUTH || LightForCars1() == LIGHT_GREEN) &&
                    (pLink->TrafficLightsCycle != DIR_WEST_EAST || LightForCars2() == LIGHT_GREEN))
                    return false;

                Offset = (pCar->GetPosition().x - pLink->GetCoorsX()) * DIRB_TO_FLT(pLink->DirXb) +
                         (pCar->GetPosition().y - pLink->GetCoorsY()) * DIRB_TO_FLT(pLink->DirYb);
                if (pCar->AutoPilot.InvertDirNewLink == -1)
                {
                    if (Offset > 0.0f && Offset < 12.0f)
                        return true;
                }
                else
                {
                    if (Offset < 0.0f && Offset > -12.0f)
                        return true;
                }
            }
        }
    }

    if (!pCar->AutoPilot.VeryOldLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.VeryOldLink))
    {
        // pLink before the status test (the DWARF declares it there, line 438 against the test's 440): arm64 keeps
        // the region's address from IsRegionLoaded for its load.
        CCarPathLink *pLink = ThePaths.FindLinkPointer(pCar->AutoPilot.VeryOldLink);
        if (pCar->GetStatus() == STATUS_PHYSICS)
        {
            if (pLink->TrafficLightsCycle)
            {
                if ((pLink->TrafficLightsNode1HasMoreNeighbours && pLink->Node1 == pCar->AutoPilot.VeryOldNode) ||
                    (!pLink->TrafficLightsNode1HasMoreNeighbours && pLink->Node1 != pCar->AutoPilot.VeryOldNode))
                {
                    if (!bDontCheckLights &&
                        (pLink->TrafficLightsCycle != DIR_NORTH_SOUTH || LightForCars1() == LIGHT_GREEN) &&
                        (pLink->TrafficLightsCycle != DIR_WEST_EAST || LightForCars2() == LIGHT_GREEN))
                        return false;

                    Offset = (pCar->GetPosition().x - pLink->GetCoorsX()) * DIRB_TO_FLT(pLink->DirXb) +
                             (pCar->GetPosition().y - pLink->GetCoorsY()) * DIRB_TO_FLT(pLink->DirYb);
                    if (pCar->AutoPilot.InvertDirVeryOldLink == -1)
                    {
                        if (Offset > 0.0f && Offset < 6.0f)
                            return true;
                    }
                    else
                    {
                        if (Offset < 0.0f && Offset > -6.0f)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

// All the lights share one cycle of 16384 ticks of 2 ms (about 33 s):
//   north-south cars: green 0-5000, yellow to 6000, red to the end
//   west-east cars:   red to 6000, green to 11000, yellow to 12000, red to the end
//   pedestrians:      red to 12000 (while either car direction can move), walk to 15384, flashing to the end
UInt8 CTrafficLights::LightForCars1()
{
    UInt32 Time;

    if (CGameLogic::LaRiotsActiveHere() || CCheat::IsCheatActive(CCheat::TRAFFICLIGHTS_CHEAT))
        return LIGHT_GREEN;

    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);
    if (Time < CARS1_GREEN_END)
        return LIGHT_GREEN;
    if (Time < CARS1_YELLOW_END)
        return LIGHT_YELLOW;
    return LIGHT_RED;
}

UInt8 CTrafficLights::LightForCars2()
{
    UInt32 Time;

    if (CGameLogic::LaRiotsActiveHere() || CCheat::IsCheatActive(CCheat::TRAFFICLIGHTS_CHEAT))
        return LIGHT_GREEN;

    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);
    if (Time < CARS1_YELLOW_END)
        return LIGHT_RED;
    if (Time < CARS2_GREEN_END)
        return LIGHT_GREEN;
    if (Time < CARS2_YELLOW_END)
        return LIGHT_YELLOW;
    return LIGHT_RED;
}

// What the lights show: during the LA riots they blink yellow, about once a second
UInt8 CTrafficLights::LightForCars1_Visual()
{
    if (CGameLogic::LaRiotsActiveHere())
    {
        if ((CTimer::GetTimeInMilliseconds() / RIOT_BLINK_INTERVAL_MS) & 1)
            return LIGHT_OFF;
        return LIGHT_YELLOW;
    }
    return LightForCars1();
}

UInt8 CTrafficLights::LightForCars2_Visual()
{
    if (CGameLogic::LaRiotsActiveHere())
    {
        if ((CTimer::GetTimeInMilliseconds() / RIOT_BLINK_INTERVAL_MS) & 1)
            return LIGHT_OFF;
        return LIGHT_YELLOW;
    }
    return LightForCars2();
}

UInt8 CTrafficLights::LightForPeds()
{
    UInt32 Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);

    if (Time < CARS2_YELLOW_END)
        return LIGHT_RED;
    if (Time < CYCLE_LENGTH - PED_YELLOW_DURATION)
        return LIGHT_GREEN;
    return LIGHT_YELLOW;
}

void CTrafficLights::DisplayActualLight(CEntity *pEntity)
{
    UInt32 LightState;
    Int32 BrightLightBase;

    if (pEntity->GetMatrix().GetUp().z < 0.96f)
        return;
    if (pEntity->m_nFlags.bRenderDamaged)
        return;

    BrightLightBase = CBrightLight::TRAFFICLIGHT_GREEN;
    if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_3 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_4 ||
        pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_5 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_GAY ||
        pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_MIAMI)
        BrightLightBase = CBrightLight::TRAFFICLIGHT_GREEN_SMALL;

    if (FindTrafficLightType(pEntity) == DIR_NORTH_SOUTH)
        LightState = LightForCars1_Visual();
    else
        LightState = LightForCars2_Visual();

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    UInt32 ThisLight;
    bool bObjectOrientationToCam =
        DotProduct(TheCamera.GetMatrix().GetForward(), pEntity->GetMatrix().GetForward()) > 0.0f;
    Int32 NumEffects = pBaseModel->GetNum2dEffects();
    CVector CentralCoors(0.0f, 0.0f, 0.0f);

    for (Int32 C = 0; C < NumEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);

        if (pEffect->m_type == ET_LIGHT && MobileSettings::Get(MS_Visuals) >= 2)
        {
            CVector LightCoors = pEntity->GetMatrix() * pEffect->m_posn;
            CentralCoors += LightCoors;

            if (pEffect->attr.l.m_colour.red > 200)
            {
                if (pEffect->attr.l.m_colour.green > 100)
                    ThisLight = LIGHT_YELLOW;
                else
                    ThisLight = LIGHT_RED;
            }
            else
                ThisLight = LIGHT_GREEN;

            bool bFacingCam = pEffect->m_posn.y > 0.0f;
            if (bFacingCam != bObjectOrientationToCam)
            {
                if (ThisLight == LightState)
                {
                    // the entity's address plus the effect index gives each light its own corona id. The colours
                    // are indexed by ThisLight (equal to LightState here; the line table's columns fit its length):
                    // GVN only makes the index loop-invariant after the first LICM has hoisted RegisterOne's sum,
                    // which is the original's order on arm64
                    CCoronas::RegisterCorona(
                        (u_native)pEntity + C, NULL,
                        aTrafficLightColoursR[ThisLight] * (CTimeCycle::GetSpriteBrightness() * 0.7f),
                        aTrafficLightColoursG[ThisLight] * (CTimeCycle::GetSpriteBrightness() * 0.7f),
                        aTrafficLightColoursB[ThisLight] * (CTimeCycle::GetSpriteBrightness() * 0.7f), 255, LightCoors,
                        CTimeCycle::GetSpriteSize() * 1.75f, 50.0f, CCoronas::CORONATYPE_SHINYSTAR,
                        CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, false, 0.0f, false,
                        1.5f, false, 15.0f, false, false);
                    CBrightLights::RegisterOne(LightCoors, pEntity->GetMatrix().GetUp(),
                                               pEntity->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 0.0f),
                                               LightState + BrightLightBase, 0, 0, 0);
                }
            }
        }
    }

    if (NumEffects)
    {
        CentralCoors /= NumEffects;

        if (LightState <= LIGHT_RED)
        {
            if (CWeather::TrafficLightsBrightness > 0.5f)
            {
                static float lightMult = 0.4f / 255.0f;
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, CentralCoors, CVector(0.0f, 0.0f, 0.0f), 14.0f,
                                       lightMult * MAX(aTrafficLightColoursR[LightState], 50),
                                       lightMult * MAX(aTrafficLightColoursG[LightState], 50),
                                       lightMult * MAX(50, aTrafficLightColoursB[LightState]), CPointLights::FOGEFF_ON,
                                       true, NULL);
            }

            if (CWeather::TrafficLightsBrightness > 0.05f)
            {
                CShadows::StoreStaticShadow((u_native)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &CentralCoors,
                                            8.0f, 0.0f, 0.0f, -8.0f, 128,
                                            aTrafficLightColoursR[LightState] * CWeather::TrafficLightsBrightness *
                                                CTimeCycle::GetLightsOnGroundBrightness() / 8.0f,
                                            aTrafficLightColoursG[LightState] * CWeather::TrafficLightsBrightness *
                                                CTimeCycle::GetLightsOnGroundBrightness() / 8.0f,
                                            aTrafficLightColoursB[LightState] * CWeather::TrafficLightsBrightness *
                                                CTimeCycle::GetLightsOnGroundBrightness() / 8.0f,
                                            12.0f, 1.0f, 40.0f, false, 0.0f);
            }
        }
    }

    CVector V1, V2;
    bool bPedLights = true;

    if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_4 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_GAY)
    {
        V1 = CVector(-0.141f, -0.157f, 1.607f);
        V2 = CVector(0.189f, -0.157f, 1.848f);
    }
    else if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_5)
    {
        static CVector tV1(-0.044f, -0.261f, 1.561f);
        static CVector tV2(0.222f, -0.261f, 1.867f);
        V1 = tV1;
        V2 = tV2;
    }
    else if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS)
    {
        static CVector ttV1(2.673f, 1.262f, -0.539f);
        static CVector ttV2(2.673f, 0.713f, -0.127f);
        V1 = ttV1;
        V2 = ttV2;
    }
    else
        bPedLights = false;

    if (bPedLights)
    {
        switch (LightForPeds())
        {
        case LIGHT_RED:
            CShinyTexts::RegisterOne(pEntity->GetMatrix() * CVector(V1.x, V1.y, V2.z),
                                     pEntity->GetMatrix() * CVector((V2.x + V1.x) * 0.5f, (V2.y + V1.y) * 0.5f, V2.z),
                                     pEntity->GetMatrix() * CVector(V1.x, V1.y, V1.z),
                                     pEntity->GetMatrix() * CVector((V2.x + V1.x) * 0.5f, (V2.y + V1.y) * 0.5f, V1.z),
                                     0.5f, 0.0f, 0.0f, 0.0f, 0.5f, 1.0f, 0.0f, 1.0f, CShinyText::HANDMAN, 255, 0, 0,
                                     60.0f);
            break;
        default:
            // yellow: the walk sign flashes, falling through to green's draw every other 256 ms
            if (!(CTimer::GetTimeInMilliseconds() & 0x100))
                break;
        case LIGHT_GREEN:
            CShinyTexts::RegisterOne(pEntity->GetMatrix() * CVector((V2.x + V1.x) * 0.5f, (V2.y + V1.y) * 0.5f, V2.z),
                                     pEntity->GetMatrix() * CVector(V2.x, V2.y, V2.z),
                                     pEntity->GetMatrix() * CVector((V2.x + V1.x) * 0.5f, (V2.y + V1.y) * 0.5f, V1.z),
                                     pEntity->GetMatrix() * CVector(V2.x, V2.y, V1.z), 1.0f, 0.0f, 0.5f, 0.0f, 1.0f,
                                     1.0f, 0.5f, 1.0f, CShinyText::HANDMAN, 255, 255, 255, 60.0f);
            break;
        }
    }
}

bool CTrafficLights::ShouldCarStopForBridge(CVehicle *pCar)
{
    if (pCar->GetVehicleAppearance() == APR_HELI || pCar->GetVehicleAppearance() == APR_PLANE)
        return false;

    if (!pCar->AutoPilot.NewLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.NewLink) &&
        !pCar->AutoPilot.OldLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.OldLink))
    {
        if (ThePaths.FindLinkPointer(pCar->AutoPilot.NewLink)->BridgeLights &&
            !ThePaths.FindLinkPointer(pCar->AutoPilot.OldLink)->BridgeLights)
            return true;
    }
    return false;
}

Int32 CTrafficLights::FindTrafficLightTypeFromOrientation(float Orientation)
{
    if ((Orientation > 60.0f && Orientation < 150.0f) || (Orientation > 240.0f && Orientation < 330.0f))
        return DIR_NORTH_SOUTH;
    return DIR_WEST_EAST;
}

float CTrafficLights::FindOrientationForTrafficLightType(CEntity *pEntity)
{
    float Orientation = (180.0f / PI) * (CGeneral::GetATanOfXY(pEntity->GetMatrix().GetForward().x,
                                                               pEntity->GetMatrix().GetForward().y));
    return Orientation;
}

Int32 CTrafficLights::FindTrafficLightType(CEntity *pEntity)
{
    float Orientation = FindOrientationForTrafficLightType(pEntity);
    return FindTrafficLightTypeFromOrientation(Orientation);
}

bool CTrafficLights::IsMITrafficLight(Int32 MI)
{
    if (MI == MI_TRAFFICLIGHTS || MI == MI_TRAFFICLIGHTS_VERTICAL || MI == MI_TRAFFICLIGHTS_MIAMI ||
        MI == MI_TRAFFICLIGHTS_VEGAS || MI == MI_TRAFFICLIGHTS_TWOVERTICAL || MI == MI_TRAFFICLIGHTS_3 ||
        MI == MI_TRAFFICLIGHTS_4 || MI == MI_TRAFFICLIGHTS_GAY || MI == MI_TRAFFICLIGHTS_5)
        return true;
    return false;
}
