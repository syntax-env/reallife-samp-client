#include "garages.h"
#include <string.h>
#include "../Audio/AERadioTrackManager.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Wanted.h"
#include "../Core/General.h"
#include "../Audio/AudioEngine.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Collision/ColModel.h"
#include "../Core/Pools.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/hud_colour.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/handlingMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "../FrontEnd/Frontend.h"
#include "gamelogic.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define GARAGE_MESSAGE_DURATION 4000  // ms a garage's message stays up
#define GARAGE_EVENT_DELAY 2000  // ms from closing to the garage's next step
#define RESPRAY_COST 100
#define BOMB_COST 500
#define GARAGE_DOOR_OPEN_SPEED 0.011f  // the door's openness per time step
#define GARAGE_DOOR_CLOSE_SPEED 0.013f
#define GARAGE_SLOW_DOOR_OPEN_SPEED 0.0011f  // GARAGE_HIDEOUT_SEVENTEEN's and EIGHTEEN's
#define GARAGE_SLOW_DOOR_CLOSE_SPEED 0.0013f
#define GARAGE_TIDY_DIST 40.0f  // garages this far from the camera get tidied up

CGarage CGarages::aGarages[MAX_NUM_GARAGES];
UInt32 CGarages::NumGarages;
UInt32 CGarages::MessageStartTime;
UInt32 CGarages::MessageEndTime;
char CGarages::MessageIDString[8];
Int32 CGarages::MessageNumberInString;
Int32 CGarages::MessageNumberInString2;
bool CGarages::PlayerInGarage;
bool CGarages::BombsAreFree;
bool CGarages::RespraysAreFree;
bool CGarages::NoResprays;
Int32 CGarages::CarsCollected;
Int32 CGarages::BankVansCollected;
Int32 CGarages::PoliceCarsCollected;
UInt32 CGarages::CarTypesCollected[4];
Int32 CGarages::CrushedCarId;
bool CGarages::bCamShouldBeOutside;
UInt32 CGarages::LastTimeHelpMessage;
Int32 CGarages::LastGaragePlayerWasIn;
bool CGarages::bDebugDisplayGarages;
extern "C" CGarage *pOldToGarageWeAreIn;
CGarage *pOldToGarageWeAreIn;

// declared in Vehicles/Vehicle.cpp (the DWARF reference has it there, not in a header)
void DestroyVehicleAndDriverAndPassengers(CVehicle *pVehicle);
CStoredCar CGarages::aCarsInSafeHouse[NUM_SAFE_HOUSES][MAX_CARS_IN_SAFE_HOUSE];

void CGarages::Init()
{
    NumGarages = 0;
    MessageStartTime = MessageEndTime = 0;
    PlayerInGarage = false;
    BombsAreFree = false;
    CarsCollected = 0;
    BankVansCollected = 0;
    PoliceCarsCollected = 0;
    CarTypesCollected[0] = CarTypesCollected[1] = CarTypesCollected[2] = CarTypesCollected[3] = 0;
    CrushedCarId = -1;
    LastTimeHelpMessage = 0;
    LastGaragePlayerWasIn = -1;
    NoResprays = false;

    for (Int32 C = 0; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        for (Int32 C2 = 0; C2 < NUM_SAFE_HOUSES; C2++)
        {
            aCarsInSafeHouse[C2][C].ModelIndex = 0;
        }
    }
}

void CGarages::Shutdown()
{
    NumGarages = 0;

    for (int i = 0; i < MAX_NUM_GARAGES; i++)
    {
        aGarages[i].m_DoorAudioEntity.Reset();
    }
}

void CGarages::Init_AfterRestart()
{
    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        aGarages[Garage].Type = aGarages[Garage].OriginalType;
        aGarages[Garage].InitDoorsAtStart();
        aGarages[Garage].m_DoorAudioEntity.Reset();
    }

    NoResprays = false;

    for (Int32 C = 0; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        for (Int32 C2 = 0; C2 < NUM_SAFE_HOUSES; C2++)
        {
            aCarsInSafeHouse[C2][C].ModelIndex = 0;
        }
    }
}

void CGarages::Update()
{
    Int32 Index;
    static UInt32 GarageToBeTidied = 0;

    if (CGameLogic::IsCoopGameGoingOn())
        return;

    bCamShouldBeOutside = false;
    pOldToGarageWeAreIn = TheCamera.pToGarageWeAreIn;
    TheCamera.pToGarageWeAreIn = NULL;
    TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
        {
            aGarages[Index].Update(Index);
        }
    }

    if ((CTimer::m_FrameCounter & 0xf) == 12)
    {
        if (++GarageToBeTidied >= MAX_NUM_GARAGES)
            GarageToBeTidied = 0;
        if (aGarages[GarageToBeTidied].Type != CGarage::GARAGE_NONE)
        {
            if (ABS(TheCamera.GetPosition().x - aGarages[GarageToBeTidied].MinX) > GARAGE_TIDY_DIST ||
                ABS(TheCamera.GetPosition().y - aGarages[GarageToBeTidied].MinY) > GARAGE_TIDY_DIST)
            {
                aGarages[GarageToBeTidied].TidyUpGarage();
            }
            else
            {
                aGarages[GarageToBeTidied].TidyUpGarageClose();
            }
        }
    }
}

Int16 CGarages::AddOne(float BaseX, float BaseY, float BaseZ, float Point1X, float Point1Y, float Point2X,
                       float Point2Y, float CeilingZ, UInt8 Type, UInt32 ModelIndexToBeCollected, char *pName,
                       UInt32 FlagsFromMax)
{
    aGarages[NumGarages].MinX = MIN(MIN(MIN(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MaxX = MAX(MAX(MAX(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MinY = MIN(MIN(MIN(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);
    aGarages[NumGarages].MaxY = MAX(MAX(MAX(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);

    aGarages[NumGarages].BaseX = BaseX;
    aGarages[NumGarages].BaseY = BaseY;
    aGarages[NumGarages].BaseZ = BaseZ;

    aGarages[NumGarages].Delta1X = Point1X - BaseX;
    aGarages[NumGarages].Delta1Y = Point1Y - BaseY;
    aGarages[NumGarages].Delta2X = Point2X - BaseX;
    aGarages[NumGarages].Delta2Y = Point2Y - BaseY;
    aGarages[NumGarages].CeilingZ = CeilingZ;

    aGarages[NumGarages].Delta1Length = CMaths::Sqrt(aGarages[NumGarages].Delta1X * aGarages[NumGarages].Delta1X +
                                                     aGarages[NumGarages].Delta1Y * aGarages[NumGarages].Delta1Y);
    aGarages[NumGarages].Delta1X /= aGarages[NumGarages].Delta1Length;
    aGarages[NumGarages].Delta1Y /= aGarages[NumGarages].Delta1Length;

    aGarages[NumGarages].Delta2Length = CMaths::Sqrt(aGarages[NumGarages].Delta2X * aGarages[NumGarages].Delta2X +
                                                     aGarages[NumGarages].Delta2Y * aGarages[NumGarages].Delta2Y);
    aGarages[NumGarages].Delta2X /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Delta2Y /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Type = Type;
    aGarages[NumGarages].OriginalType = Type;

    strncpy(aGarages[NumGarages].Name, pName, 7);

    if (FlagsFromMax & 1)
        aGarages[NumGarages].Flags.bRotatyDoor = true;
    else
        aGarages[NumGarages].Flags.bRotatyDoor = false;
    if (FlagsFromMax & 2)
        aGarages[NumGarages].Flags.bInvertRotation = true;
    else
        aGarages[NumGarages].Flags.bInvertRotation = false;
    if (FlagsFromMax & 4)
        aGarages[NumGarages].Flags.bLeaveCameraAlone = true;
    else
        aGarages[NumGarages].Flags.bLeaveCameraAlone = false;

    return NumGarages++;
}

void CGarage::InitDoorsAtStart()
{
    State = GSTATE_CLOSED;
    TimeOfNextEvent = 0;

    Flags.bDeActivated = false;
    Flags.bResprayHappened = false;
    Flags.bFreeResprays = false;
    Flags.bShouldDoorsHaveCollision = true;

    switch (Type)
    {
    case GARAGE_MISSION:
    case GARAGE_COLLECTORSITEMS:
    case GARAGE_COLLECTSPECIFICCARS:
    case GARAGE_COLLECTCARS_1:
    case GARAGE_COLLECTCARS_2:
    case GARAGE_COLLECTCARS_3:
    case GARAGE_FORCARTOCOMEOUTOF:
    case GARAGE_60SECONDS:
    case GARAGE_MISSION_KEEPCAR:
    case GARAGE_FOR_SCRIPT_TO_OPEN:
    case GARAGE_HIDEOUT_ONE:
    case GARAGE_HIDEOUT_TWO:
    case GARAGE_HIDEOUT_THREE:
    case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
    case GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR:
    case GARAGE_MISSION_KEEPCAR_REMAINCLOSED:
    case GARAGE_COLLECTCARS_4:
    case GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR:
    case GARAGE_HIDEOUT_FOUR:
    case GARAGE_HIDEOUT_FIVE:
    case GARAGE_HIDEOUT_SIX:
    case GARAGE_HIDEOUT_SEVEN:
    case GARAGE_HIDEOUT_EIGHT:
    case GARAGE_HIDEOUT_NINE:
    case GARAGE_HIDEOUT_TEN:
    case GARAGE_HIDEOUT_ELEVEN:
    case GARAGE_HIDEOUT_TWELVE:
    case GARAGE_POLICE_IMPOUND_LA:
    case GARAGE_POLICE_IMPOUND_SF:
    case GARAGE_POLICE_IMPOUND_LV:
    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
    case GARAGE_HIDEOUT_THIRTEEN:
    case GARAGE_HIDEOUT_FOURTEEN:
    case GARAGE_HIDEOUT_FIFTEEN:
    case GARAGE_HIDEOUT_SIXTEEN:
    case GARAGE_CLOSE_WHEN_EMPTY:
    case GARAGE_HIDEOUT_SEVENTEEN:
    case GARAGE_HIDEOUT_EIGHTEEN:
        State = GSTATE_CLOSED;
        Openness = 0.0f;
        break;
    case GARAGE_BOMBSHOP1:
    case GARAGE_BOMBSHOP2:
    case GARAGE_BOMBSHOP3:
    case GARAGE_RESPRAY:
        SetState(GSTATE_OPEN);
        Openness = 1.0f;
        break;
    case GARAGE_CRUSHER:
        break;
    }
}

bool CGarage::SlideDoorOpen()
{
    if (Type == GARAGE_HIDEOUT_SEVENTEEN)
        Openness += CTimer::GetTimeStep() * GARAGE_SLOW_DOOR_OPEN_SPEED;
    else if (Type == GARAGE_HIDEOUT_EIGHTEEN)
        Openness += GARAGE_SLOW_DOOR_OPEN_SPEED * CTimer::GetTimeStep();
    else
        Openness += GARAGE_DOOR_OPEN_SPEED * CTimer::GetTimeStep();

    if (Openness >= 1.0f)
    {
        Openness = 1.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }
    else
    {
        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pDoor1->GetPosition(), 0.0f, 1.0f);
        return false;
    }
}

bool CGarage::SlideDoorClosed()
{
    if (Type == GARAGE_HIDEOUT_SEVENTEEN)
        Openness -= CTimer::GetTimeStep() * GARAGE_SLOW_DOOR_CLOSE_SPEED;
    else if (Type == GARAGE_HIDEOUT_EIGHTEEN)
        Openness -= GARAGE_SLOW_DOOR_CLOSE_SPEED * CTimer::GetTimeStep();
    else
        Openness -= GARAGE_DOOR_CLOSE_SPEED * CTimer::GetTimeStep();

    if (Openness <= 0.0f)
    {
        Openness = 0.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }
    else
    {
        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSING, pDoor1->GetPosition(), 0.0f, 1.0f);
        return false;
    }
}

Int16 CGarages::FindGarageIndex(char *pName)
{
    Int16 C;
    for (C = 0; C < NumGarages; C++)
    {
        if (!strcasecmp(pName, aGarages[C].Name))
            return C;
    }
    return -1;
}

void CGarages::ChangeGarageType(Int16 NumGarage, UInt8 NewType, UInt32 ModelIndexToBeCollected)
{
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Type = NewType;

    switch (NewType)
    {
    case CGarage::GARAGE_BOMBSHOP1:
    case CGarage::GARAGE_BOMBSHOP2:
    case CGarage::GARAGE_BOMBSHOP3:
    case CGarage::GARAGE_RESPRAY:
        if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
        {
            pGarage->SetState(CGarage::GSTATE_OPEN);
            pGarage->Openness = 1.0f;
        }
        break;
    case CGarage::GARAGE_CLOSE_WHEN_EMPTY:
        break;
    default:
        pGarage->SetState(CGarage::GSTATE_CLOSED);
        pGarage->Openness = 0.0f;
        break;
    }
}

void CGarage::Update(Int32 MyIndex)
{
    UInt8 NewCol1, NewCol2, NewCol3, NewCol4;
    bool bChangedColour, bInHeightRange, bChargeMoney, bDone, bPlayerWasWanted;
    float DistanceSqr;

    if (Type != GARAGE_CRUSHER)
    {
        if (State < GSTATE_CRUSHING)
        {
            if (FindPlayerPed(-1))
            {
                if (!Flags.bLeaveCameraAlone)
                {
                    CVehicle *PlayerVehicle = FindPlayerVehicle(-1, false);

                    CEntity *pEntityToTest = FindPlayerPed(-1);

                    if (FindPlayerPed(-1)->m_nPedFlags.bInVehicle && FindPlayerPed(-1)->m_pMyVehicle)
                    {
                        if (FindPlayerPed(-1)->m_pMyVehicle->GetModelIndex() == MODEL_KART)
                        {
                            pEntityToTest = FindPlayerPed(-1)->m_pMyVehicle;
                        }
                    }

                    if (IsEntityEntirelyInside3D(pEntityToTest, 0.25f))
                    {
                        CGarages::bCamShouldBeOutside = true;
                        TheCamera.pToGarageWeAreIn = this;
                    }

                    if (PlayerVehicle)
                    {
                        if (!IsEntityEntirelyOutside(PlayerVehicle, 0.0f))
                        {
                            TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = this;
                        }

                        if (PlayerVehicle->GetModelIndex() == MODEL_MRWHOOP)
                        {
                            bool VehicleEnteredGarageCameraZone = false;
                            CVector PlayPos = PlayerVehicle->GetPosition();
                            if (PlayPos.x > MinX - 0.5f && PlayPos.x < MaxX + 0.5f && PlayPos.y > MinY - 0.5f &&
                                PlayPos.y < MaxY + 0.5f)
                            {
                                VehicleEnteredGarageCameraZone = true;
                            }

                            if (VehicleEnteredGarageCameraZone)
                            {
                                CGarages::bCamShouldBeOutside = true;
                                TheCamera.pToGarageWeAreIn = this;
                            }
                        }
                    }
                }
            }
        }
    }

    if (Flags.bDeActivated && GetState() == GSTATE_CLOSED)
        return;

    if (Flags.bRotatyDoor)
    {
        if ((State == GSTATE_OPENING && Openness > 0.4f) || State == GSTATE_OPEN)
        {
            Flags.bShouldDoorsHaveCollision = false;
        }
        else
        {
            Flags.bShouldDoorsHaveCollision = true;
        }
    }

    switch (Type)
    {
    case GARAGE_RESPRAY:
        if (FindPlayerCoors(-1).z < 950.0f)
        {
            switch (State)
            {
            case GSTATE_OPEN:
                if (CGarages::NoResprays)
                    break;

                if (IsStaticPlayerCarEntirelyInside())
                {
                    if (CGarages::IsCarSprayable(FindPlayerVehicle(-1, false)))
                    {
                        if (CWorld::Players[CWorld::PlayerInFocus].Score > 99 || CGarages::RespraysAreFree)
                        {
                            SetState(GSTATE_CLOSING);
                            CPad::GetPad(0)->DisableControlsGarages();
                            FindPlayerVehicle(-1, false)->SetBodyDirtLevel(0.0f);
                        }
                        else
                        {
                            CGarages::TriggerMessage("GA_3", -1, GARAGE_MESSAGE_DURATION, -1);
                            SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
                        }
                    }
                    else
                    {
                        if (FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BMX)
                        {
                            CGarages::TriggerMessage("GA_1B", -1, GARAGE_MESSAGE_DURATION, -1);
                        }
                        else
                        {
                            CGarages::TriggerMessage("GA_1", -1, GARAGE_MESSAGE_DURATION, -1);
                        }
                        SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_IS_HOT, 0.0f, 1.0f);
                    }

                    FindPlayerWanted(-1)->m_PoliceBackOffGarage = true;
                    CGarages::LastGaragePlayerWasIn = MyIndex;
                }
                else if (!IsPlayerOutsideGarage(0.0f))
                {
                    FindPlayerWanted(-1)->m_PoliceBackOffGarage = true;
                    CGarages::LastGaragePlayerWasIn = MyIndex;
                }
                else if (CGarages::LastGaragePlayerWasIn == MyIndex)
                {
                    FindPlayerWanted(-1)->m_PoliceBackOffGarage = false;
                }

                if (FindPlayerVehicle(-1, false) &&
                    CalcDistToGarageRectangleSquared(FindPlayerVehicle(-1, false)->GetPosition().x,
                                                     FindPlayerVehicle(-1, false)->GetPosition().y) < 64.0f)
                {
                    CWorld::CallOffChaseForArea(MinX - 10.0f, MinY - 10.0f, MaxX + 10.0f, MaxY + 10.0f);
                }
                break;

            case GSTATE_CLOSING:
                if (FindPlayerVehicle(-1, false))
                    ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle(-1, false));
                if (SlideDoorClosed())
                {
                    SetState(GSTATE_CLOSED);
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY, 0.0f, 1.0f);
                    TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_EVENT_DELAY;

                    CStats::IncrementStat(TOTAL_LEGITIMATE_KILLS, CStats::GetStatValue(KILLS_SINCE_LAST_CHECKPOINT));
                    CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);
                }

                if (FindPlayerVehicle(-1, false))
                {
                    // original bug: a bike is sprayable too, and this writes CAutomobile's m_BlowUpTimer into it
                    ((CAutomobile *)FindPlayerVehicle(-1, false))->m_BlowUpTimer = 0.0f;
                    FindPlayerVehicle(-1, false)->m_nVehicleFlags.bDisableParticles = true;
                }
                CWorld::CallOffChaseForArea(MinX - 10.0f, MinY - 10.0f, MaxX + 10.0f, MaxY + 10.0f);
                break;

            case GSTATE_CLOSED:
                if (!CGarages::NoResprays)
                {
                    if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent)
                    {
                        SetState(GSTATE_OPENING);

                        bPlayerWasWanted = FindPlayerWanted(-1)->m_WantedLevel != WANTED_CLEAN;

                        if (bPlayerWasWanted)
                        {
                            FindPlayerWanted(-1)->ClearWantedLevelAndGoOnParole();
                            bChargeMoney = true;
                        }
                        else
                        {
                            bChargeMoney = false;
                        }

                        if (FindPlayerVehicle(-1, false) &&
                            (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
                             FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                        {
                            if (FindPlayerVehicle(-1, false)->m_nHealth < 970.0f)
                                bChargeMoney = true;

                            FindPlayerVehicle(-1, false)->m_nHealth =
                                CMaths::Max(1000.0f, FindPlayerVehicle(-1, false)->m_nHealth);

                            if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                            {
                                ((CAutomobile *)FindPlayerVehicle(-1, false))->m_BlowUpTimer = 0.0f;
                                FindPlayerVehicle(-1, false)->Fix();
                            }
                            else
                            {
                                ((CBike *)FindPlayerVehicle(-1, false))->m_BlowUpTimer = 0.0f;
                                FindPlayerVehicle(-1, false)->Fix();
                            }

                            CStats::IncrementStat(SPRAYINGS, 1.0f);

                            // upside down: turn it the right way up (the up and right vectors negated)
                            if (FindPlayerVehicle(-1, false)->GetMatrix().zz < 0.0f)
                            {
                                FindPlayerVehicle(-1, false)->GetMatrix().xz =
                                    -FindPlayerVehicle(-1, false)->GetMatrix().xz;
                                FindPlayerVehicle(-1, false)->GetMatrix().yz =
                                    -FindPlayerVehicle(-1, false)->GetMatrix().yz;
                                FindPlayerVehicle(-1, false)->GetMatrix().zz =
                                    -FindPlayerVehicle(-1, false)->GetMatrix().zz;

                                FindPlayerVehicle(-1, false)->GetMatrix().xx =
                                    -FindPlayerVehicle(-1, false)->GetMatrix().xx;
                                FindPlayerVehicle(-1, false)->GetMatrix().yx =
                                    -FindPlayerVehicle(-1, false)->GetMatrix().yx;
                                FindPlayerVehicle(-1, false)->GetMatrix().zx =
                                    -FindPlayerVehicle(-1, false)->GetMatrix().zx;
                            }

                            bChangedColour = false;
                            CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);
                            if (!((CAutomobile *)pPlayerVehicle)->m_nAutomobileFlags.bShouldNotChangeColour &&
                                pPlayerVehicle->GetRemapIndex() < 0)
                            {
                                CVehicleModelInfo *pVehicleModelInfo =
                                    (CVehicleModelInfo *)CModelInfo::GetModelInfo(pPlayerVehicle->GetModelIndex());
                                pVehicleModelInfo->ChooseVehicleColour(NewCol1, NewCol2, NewCol3, NewCol4, 1);

                                if (pPlayerVehicle->m_colour1 != NewCol1 || pPlayerVehicle->m_colour2 != NewCol2 ||
                                    pPlayerVehicle->m_colour3 != NewCol3 || pPlayerVehicle->m_colour4 != NewCol4)
                                {
                                    bChangedColour = true;
                                }

                                pPlayerVehicle->m_colour1 = NewCol1;
                                pPlayerVehicle->m_colour2 = NewCol2;
                                pPlayerVehicle->m_colour3 = NewCol3;
                                pPlayerVehicle->m_colour4 = NewCol4;

                                pPlayerVehicle->SetRemap(-1);

                                if (bChangedColour)
                                {
                                    FxPrtMult_c fxMults(1.0f, 0.0f, 0.0f, 0.6f, 0.7f, 1.0f, 0.4f);

                                    RwRGBA col = CVehicleModelInfo::ms_vehicleColourTable[pPlayerVehicle->m_colour1];
                                    fxMults.m_red = col.red / 255.0f;
                                    fxMults.m_green = col.green / 255.0f;
                                    fxMults.m_blue = col.blue / 255.0f;

                                    CVector vel(0.0f, 0.0f, 0.0f);

                                    for (int32 i = 0; i < 10; i++)
                                    {
                                        CVector pos = pPlayerVehicle->GetPosition();
                                        pos.x += CGeneral::GetRandomNumberInRange(-3.0f, 3.0f);
                                        pos.y += CGeneral::GetRandomNumberInRange(-3.0f, 3.0f);

                                        vel.z = CGeneral::GetRandomNumberInRange(0.0f, 0.05f);
                                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f,
                                                                           0.6f, 0);
                                    }
                                }
                            }

                            pPlayerVehicle->nBodyDirtLevel = 0.0f;

                            pPlayerVehicle->m_nVehicleFlags.bDisableParticles = false;
                        }

                        if (Flags.bFreeResprays)
                        {
                            CGarages::TriggerMessage("GA_22", -1, GARAGE_MESSAGE_DURATION, -1);
                        }
                        else if (bChargeMoney && !CGarages::RespraysAreFree)
                        {
                            if (CWorld::Players[CWorld::PlayerInFocus].Score > 0)
                            {
                                CWorld::Players[CWorld::PlayerInFocus].Score =
                                    MAX(0, CWorld::Players[CWorld::PlayerInFocus].Score - RESPRAY_COST);
                            }
                            CStats::IncrementStat(SPRAYING_BUDGET, 100.0f);

                            if (bPlayerWasWanted)
                            {
                                CGarages::TriggerMessage("GA_2", -1, GARAGE_MESSAGE_DURATION, -1);
                            }
                            else
                            {
                                CGarages::TriggerMessage("GA_XX", -1, GARAGE_MESSAGE_DURATION, -1);
                            }
                        }
                        else if (bChangedColour)
                        {
                            if (CGeneral::GetRandomNumber() & 1)
                            {
                                CGarages::TriggerMessage("GA_15", -1, GARAGE_MESSAGE_DURATION, -1);
                            }
                            else
                            {
                                CGarages::TriggerMessage("GA_16", -1, GARAGE_MESSAGE_DURATION, -1);
                            }
                        }

                        Flags.bResprayHappened = true;

                        if (FindPlayerVehicle(-1, false))
                        {
                            FindPlayerVehicle(-1, false)->m_nVehicleFlags.bHasBeenResprayed = true;
                        }
                    }
                    CWorld::CallOffChaseForArea(MinX - 10.0f, MinY - 10.0f, MaxX + 10.0f, MaxY + 10.0f);
                }
                break;

            case GSTATE_OPENING:
                if (SlideDoorOpen())
                {
                    SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                }
                if (Openness > 0.5f)
                {
                    CPad::GetPad(0)->EnableControlsGarages();
                    FindPlayerWanted(-1)->m_PoliceBackOffGarage = false;
                }
                break;

            case GSTATE_OPENEDWAITINGTOBEREACTIVATED:
                if (IsPlayerOutsideGarage(0.0f))
                {
                    SetState(GSTATE_OPEN);
                }
                break;
            }
        }
        break;

    case GARAGE_BOMBSHOP1:
    case GARAGE_BOMBSHOP2:
    case GARAGE_BOMBSHOP3:
        switch (State)
        {
        case GSTATE_OPEN:
            if (IsStaticPlayerCarEntirelyInside() && FindPlayerVehicle(-1, false) &&
                FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_BIKE &&
                FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_BMX)
            {
                if (!FindPlayerVehicle(-1, false)->BombOnBoard)
                {
                    if (CGarages::BombsAreFree || CWorld::Players[CWorld::PlayerInFocus].Score >= BOMB_COST)
                    {
                        SetState(GSTATE_CLOSING);
                        CPad::GetPad(0)->DisableControlsGarages();
                        FindPlayerWanted(-1)->m_PoliceBackOffGarage = true;
                    }
                    else
                    {
                        CGarages::TriggerMessage("GA_4", -1, GARAGE_MESSAGE_DURATION, -1);
                        SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
                    }
                }
                else
                {
                    CGarages::TriggerMessage("GA_5", -1, GARAGE_MESSAGE_DURATION, -1);
                    SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_ALREADY_RIGGED, 0.0f, 1.0f);
                }
            }
            break;

        case GSTATE_CLOSING:
            if (FindPlayerVehicle(-1, false))
                ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle(-1, false));
            if (SlideDoorClosed())
            {
                SetState(GSTATE_CLOSED);
                TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_EVENT_DELAY;
            }
            if (Type == GARAGE_BOMBSHOP3)
                CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);
            break;

        case GSTATE_CLOSED:
            if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent)
            {
                if (Type != GARAGE_BOMBSHOP3 || CStreaming::HasModelLoaded(MODEL_BOMB))
                {
                    switch (Type)
                    {
                    case GARAGE_BOMBSHOP1:
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_TIMED, 0.0f, 1.0f);
                        break;
                    case GARAGE_BOMBSHOP2:
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_BOOBY_TRAPPED, 0.0f,
                                                             1.0f);
                        break;
                    case GARAGE_BOMBSHOP3:
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_REMOTE_CONTROLLED, 0.0f,
                                                             1.0f);
                        break;
                    }

                    SetState(GSTATE_OPENING);

                    if (!CGarages::BombsAreFree)
                    {
                        if (CWorld::Players[CWorld::PlayerInFocus].Score > 0)
                        {
                            CWorld::Players[CWorld::PlayerInFocus].Score =
                                MAX(0, CWorld::Players[CWorld::PlayerInFocus].Score - BOMB_COST);
                        }
                    }

                    if (FindPlayerVehicle(-1, false) &&
                        (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
                         FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                    {
                        // GARAGE_BOMBSHOP1..3 fit bombs 1..3: timed, booby-trapped (on ignition), remote-controlled
                        FindPlayerVehicle(-1, false)->BombOnBoard = Type - 1;
                        FindPlayerVehicle(-1, false)->pBombOwner = FindPlayerPed(-1);

                        if (Type == GARAGE_BOMBSHOP3)
                            CGarages::GivePlayerDetonator();

                        CStats::IncrementStat(EXPLOSIVES_USED, 10.0f);
                    }

                    switch (Type)
                    {
                    case GARAGE_BOMBSHOP1:
                        CHud::SetHelpMessage("GA_6", TheText.Get("GA_6"), false, false, true, 0);
                        break;
                    case GARAGE_BOMBSHOP2:
                        CHud::SetHelpMessage("GA_7", TheText.Get("GA_7"), false, false, true, 0);
                        break;
                    case GARAGE_BOMBSHOP3:
                        CHud::SetHelpMessage("GA_8", TheText.Get("GA_8"), false, false, true, 0);
                        break;
                    }
                }
                else
                {
                    CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);
                }
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
            }
            if (Openness > 0.5f)
            {
                CPad::GetPad(0)->EnableControlsGarages();
                FindPlayerWanted(-1)->m_PoliceBackOffGarage = false;
            }
            break;

        case GSTATE_OPENEDWAITINGTOBEREACTIVATED:
            if (IsPlayerOutsideGarage(0.0f))
            {
                SetState(GSTATE_OPEN);
            }
            break;
        }
        break;

    case GARAGE_MISSION:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > 30.0f * 30.0f)
            {
                if (EVERY_N_FRAMES(32))
                {
                    if (pCarToCollect == NULL || !IsEntityTouching3D(pCarToCollect))
                    {
                        SetState(GSTATE_CLOSING);
                        Flags.bClosingEmpty = true;
                    }
                }
            }
            else if (FindPlayerVehicle(-1, false) != pCarToCollect && pCarToCollect)
            {
                if (IsEntityEntirelyInside3D(pCarToCollect, 0.0f))
                {
                    CEntity *pPlayerEnt;
                    pPlayerEnt = FindPlayerVehicle(-1, false) ? (CEntity *)FindPlayerVehicle(-1, false)
                                                              : (CEntity *)FindPlayerPed(-1);
                    if (IsEntityEntirelyOutside(pPlayerEnt, 2.0f))
                    {
                        CPad::GetPad(0)->DisableControlsGarages();
                        FindPlayerWanted(-1)->m_PoliceBackOffGarage = true;
                        SetState(GSTATE_CLOSING);
                        Flags.bClosingEmpty = false;
                    }
                }
            }
            break;

        case GSTATE_CLOSED:
            if (FindPlayerVehicle(-1, false) == pCarToCollect && pCarToCollect &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle(-1, false)->GetPosition().x,
                                                 FindPlayerVehicle(-1, false)->GetPosition().y) < 64.0f)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPEN);
            }
            break;

        case GSTATE_CLOSING:
            if (pCarToCollect)
                ThrowCarsNearDoorOutOfGarage(pCarToCollect);
            if (SlideDoorClosed())
            {
                if (Flags.bClosingEmpty)
                {
                    SetState(GSTATE_CLOSED);
                }
                else
                {
                    if (pCarToCollect)
                    {
                        SetState(GSTATE_MISSIONCOMPLETED);
                        DestroyVehicleAndDriverAndPassengers(pCarToCollect);
                        pCarToCollect = NULL;
                    }
                    else
                    {
                        SetState(GSTATE_CLOSED);
                    }
                    CPad::GetPad(0)->EnableControlsGarages();
                    FindPlayerWanted(-1)->m_PoliceBackOffGarage = false;
                }
            }
            break;
        }
        break;

    // The original has cases for the garage types it no longer handles (the line table has a 447-line gap here and a
    // 238-line one after GARAGE_FORCARTOCOMEOUTOF). Optimisation removes them, which moves the switch's last cases
    // into their slots; that reorders instruction selection and so the literal pool (unconfirmed which labels and
    // where: any 2+ no-op labels before the hideouts match)
    case GARAGE_COLLECTORSITEMS:
    case GARAGE_COLLECTSPECIFICCARS:
    case GARAGE_COLLECTCARS_1:
    case GARAGE_COLLECTCARS_2:
    case GARAGE_COLLECTCARS_3:
    case GARAGE_COLLECTCARS_4:
        break;

    case GARAGE_FORCARTOCOMEOUTOF:
        switch (State)
        {
        case GSTATE_OPEN:
            if (IsGarageEmpty())
                SetState(GSTATE_CLOSING);
            break;
        case GSTATE_CLOSING:
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            if (!IsGarageEmpty())
                SetState(GSTATE_OPENING);
            break;
        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_60SECONDS:
        break;

    case GARAGE_CRUSHER:
        break;

    case GARAGE_MISSION_KEEPCAR:
    case GARAGE_MISSION_KEEPCAR_REMAINCLOSED:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > 30.0f * 30.0f || pCarToCollect == NULL)
            {
                SetState(GSTATE_CLOSING);
                Flags.bClosingEmpty = true;
            }
            else if (pCarToCollect == FindPlayerVehicle(-1, false))
            {
                if (IsStaticPlayerCarEntirelyInside() && !IsAnyCarBlockingDoor())
                {
                    CPad::GetPad(0)->DisableControlsGarages();
                    FindPlayerWanted(-1)->m_PoliceBackOffGarage = true;
                    SetState(GSTATE_CLOSING);
                    Flags.bClosingEmpty = false;
                }
            }
            break;

        case GSTATE_CLOSING:
            if (pCarToCollect)
                ThrowCarsNearDoorOutOfGarage(pCarToCollect);
            if (SlideDoorClosed())
            {
                if (Flags.bClosingEmpty)
                {
                    SetState(GSTATE_CLOSED);
                }
                else
                {
                    if (pCarToCollect)
                    {
                        SetState(GSTATE_MISSIONCOMPLETED);
                        TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_EVENT_DELAY;
                        pCarToCollect = NULL;
                    }
                    else
                    {
                        SetState(GSTATE_CLOSED);
                    }
                    CPad::GetPad(0)->EnableControlsGarages();
                    FindPlayerWanted(-1)->m_PoliceBackOffGarage = false;
                }
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPEN);
            }
            break;

        case GSTATE_CLOSED:
            if (FindPlayerVehicle(-1, false) == pCarToCollect && pCarToCollect &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle(-1, false)->GetPosition().x,
                                                 FindPlayerVehicle(-1, false)->GetPosition().y) < 17.0f * 17.0f)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_MISSIONCOMPLETED:
            if (Type == GARAGE_MISSION_KEEPCAR)
            {
                if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent)
                {
                    SetState(GSTATE_OPENING);
                }
            }
            break;
        }
        break;

    case GARAGE_FOR_SCRIPT_TO_OPEN:
        switch (State)
        {
        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
        switch (State)
        {
        case GSTATE_CLOSING:
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;
        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_HIDEOUT_ONE:
    case GARAGE_HIDEOUT_TWO:
    case GARAGE_HIDEOUT_THREE:
    case GARAGE_HIDEOUT_FOUR:
    case GARAGE_HIDEOUT_FIVE:
    case GARAGE_HIDEOUT_SIX:
    case GARAGE_HIDEOUT_SEVEN:
    case GARAGE_HIDEOUT_EIGHT:
    case GARAGE_HIDEOUT_NINE:
    case GARAGE_HIDEOUT_TEN:
    case GARAGE_HIDEOUT_ELEVEN:
    case GARAGE_HIDEOUT_TWELVE:
    case GARAGE_HIDEOUT_THIRTEEN:
    case GARAGE_HIDEOUT_FOURTEEN:
    case GARAGE_HIDEOUT_FIFTEEN:
    case GARAGE_HIDEOUT_SIXTEEN:
    case GARAGE_HIDEOUT_SEVENTEEN:
    case GARAGE_HIDEOUT_EIGHTEEN:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors(-1).x, FindPlayerCoors(-1).y);

            if (((DistanceSqr > 15.0f * 15.0f ||
                  (DistanceSqr > 4.0f * 4.0f &&
                   (!FindPlayerVehicle(-1, false) ||
                    FindPlayerVehicle(-1, false)->GetVehicleType() == VEHICLE_TYPE_BMX))) &&
                 !IsAnyCarBlockingDoor()) ||
                (FindPlayerVehicle(-1, false) &&
                 CountCarsWithCenterPointWithinGarage(FindPlayerVehicle(-1, false)) >=
                     FindMaxNumStoredCarsForGarage() &&
                 IsPlayerOutsideGarage(0.25f)))
            {
                SetState(GSTATE_CLOSING);
            }
            else if (DistanceSqr > 70.0f * 70.0f)
            {
                SetState(GSTATE_CLOSING);
                RemoveCarsBlockingDoorNotInside();
            }
            break;

        case GSTATE_CLOSING:
            SlideDoorClosed();

            if (!IsPlayerOutsideGarage(0.0f))
            {
                SetState(GSTATE_OPENING);
            }
            else if (Openness == 0.0f)
            {
                SetState(GSTATE_CLOSED);
                if (Type != GARAGE_HIDEOUT_SEVENTEEN)
                {
                    StoreAndRemoveCarsForThisHideOut(
                        CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)], 4);
                }
            }
            break;

        case GSTATE_CLOSED:
            if (FindPlayerCoors(-1).z < 950.0f)
            {
                DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors(-1).x, FindPlayerCoors(-1).y);

                if (DistanceSqr < 3.5f * 3.5f || (DistanceSqr < 10.0f * 10.0f && FindPlayerVehicle(-1, false) &&
                                                  FindPlayerVehicle(-1, false)->GetVehicleType() != VEHICLE_TYPE_BMX))
                {
                    if (FindPlayerVehicle(-1, false) &&
                        (Type == GARAGE_HIDEOUT_SEVENTEEN ||
                         CGarages::CountCarsInHideoutGarage(Type) >= FindMaxNumStoredCarsForGarage()))
                    {
                        if (Type == GARAGE_HIDEOUT_SEVENTEEN)
                        {
                            SetState(GSTATE_OPENING);
                        }
                        else
                        {
                            CObject *pDoor1, *pDoor2;
                            FindDoorsWithGarage(&pDoor1, &pDoor2);

                            if ((pDoor1 &&
                                 (pDoor1->GetPosition().x - FindPlayerVehicle(-1, false)->GetPosition().x) *
                                             (pDoor1->GetPosition().x - FindPlayerVehicle(-1, false)->GetPosition().x) +
                                         (pDoor1->GetPosition().y - FindPlayerVehicle(-1, false)->GetPosition().y) *
                                             (pDoor1->GetPosition().y - FindPlayerVehicle(-1, false)->GetPosition().y) <
                                     5.0f * 5.0f) ||
                                (pDoor2 &&
                                 (pDoor2->GetPosition().x - FindPlayerVehicle(-1, false)->GetPosition().x) *
                                             (pDoor2->GetPosition().x - FindPlayerVehicle(-1, false)->GetPosition().x) +
                                         (pDoor2->GetPosition().y - FindPlayerVehicle(-1, false)->GetPosition().y) *
                                             (pDoor2->GetPosition().y - FindPlayerVehicle(-1, false)->GetPosition().y) <
                                     5.0f * 5.0f))
                            {
                                if (CTimer::GetTimeInMilliseconds() - CGarages::LastTimeHelpMessage > 18000)
                                {
                                    if (FindPlayerVehicle(-1, false)->GetVehicleAppearance() != APR_HELI &&
                                        FindPlayerVehicle(-1, false)->GetVehicleAppearance() != APR_PLANE)
                                    {
                                        CHud::SetHelpMessage("GA_21", TheText.Get("GA_21"), false, false, true, 0);
                                        CGarages::LastTimeHelpMessage = CTimer::GetTimeInMilliseconds();
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        bDone = true;
                        if (Type != GARAGE_HIDEOUT_SEVENTEEN)
                        {
                            bDone = RestoreCarsForThisHideOut(
                                CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)]);
                        }

                        if (bDone)
                        {
                            SetState(GSTATE_OPENING);
                        }
                    }
                }
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
            {
                SetState(GSTATE_OPEN);
            }
            break;
        }
        break;

    case GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > 30.0f * 30.0f && pCarToCollect && IsEntityEntirelyOutside(pCarToCollect, 0.0f))
            {
                SetState(GSTATE_CLOSING);
                Flags.bClosingEmpty = true;
            }
            break;

        case GSTATE_CLOSING:
            if (pCarToCollect)
                ThrowCarsNearDoorOutOfGarage(pCarToCollect);
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;

        case GSTATE_CLOSED:
            if (FindPlayerVehicle(-1, false) == pCarToCollect && pCarToCollect &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle(-1, false)->GetPosition().x,
                                                 FindPlayerVehicle(-1, false)->GetPosition().y) < 64.0f)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR:
        switch (State)
        {
        case GSTATE_OPEN:
            if (pCarToCollect)
            {
                if (IsEntityEntirelyInside3D(pCarToCollect, 0.0f) && !IsAnyCarBlockingDoor())
                {
                    if (IsPlayerOutsideGarage(0.0f))
                    {
                        CPad::GetPad(0)->DisableControlsGarages();
                        SetState(GSTATE_CLOSING);
                        Flags.bClosingEmpty = false;
                    }
                }
            }
            break;

        case GSTATE_CLOSING:
            if (SlideDoorClosed())
            {
                SetState(GSTATE_CLOSED);
                CPad::GetPad(0)->EnableControlsGarages();
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_POLICE_IMPOUND_LA:
    case GARAGE_POLICE_IMPOUND_SF:
    case GARAGE_POLICE_IMPOUND_LV:
        if (GetState() == GSTATE_OPEN || GetState() == GSTATE_CLOSING)
        {
            DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors(-1).x, FindPlayerCoors(-1).y);
            bInHeightRange = FindPlayerCoors(-1).z < CeilingZ - 2.0f && FindPlayerCoors(-1).z > BaseZ;

            if (!bInHeightRange || DistanceSqr > 65.0f * 65.0f || State == GSTATE_CLOSING)
            {
                SetState(GSTATE_CLOSED);
                StoreAndRemoveCarsForThisImpoundingGarage(
                    CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)], 3);
            }
        }
        else if (GetState() == GSTATE_CLOSED)
        {
            DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors(-1).x, FindPlayerCoors(-1).y);
            bInHeightRange = FindPlayerCoors(-1).z < CeilingZ - 2.0f && FindPlayerCoors(-1).z > BaseZ;

            if (bInHeightRange && DistanceSqr < 60.0f * 60.0f)
            {
                NeatlyLineUpStoredCars(CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)]);
                if (RestoreCarsForThisImpoundingGarage(
                        CGarages::aCarsInSafeHouse[CGarages::FindSafeHouseIndexForGarageType(Type)]))
                {
                    SetState(GSTATE_OPEN);
                }
            }
        }
        break;

    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > 30.0f * 30.0f)
            {
                if (EVERY_N_FRAMES(32))
                {
                    if (!RightModTypeForThisGarage(FindPlayerVehicle(-1, false)) ||
                        !IsEntityTouching3D(FindPlayerVehicle(-1, false)))
                    {
                        if (!IsAnyOtherCarTouchingGarage(NULL))
                        {
                            SetState(GSTATE_CLOSING);
                            Flags.bClosingEmpty = true;
                        }
                    }
                }
            }
            break;

        case GSTATE_CLOSING:
            if (FindPlayerVehicle(-1, false))
                ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle(-1, false));
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;

        case GSTATE_CLOSED:
            if (RightModTypeForThisGarage(FindPlayerVehicle(-1, false)) &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle(-1, false)->GetPosition().x,
                                                 FindPlayerVehicle(-1, false)->GetPosition().y) < 64.0f)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    case GARAGE_CLOSE_WHEN_EMPTY:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors(-1).x - (MinX + MaxX) * 0.5f) +
                (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors(-1).y - (MinY + MaxY) * 0.5f);

            if (DistanceSqr > 30.0f * 30.0f && !IsAnyOtherCarTouchingGarage(NULL))
            {
                SetState(GSTATE_CLOSING);
            }
            break;

        case GSTATE_CLOSING:
            if (FindPlayerVehicle(-1, false))
                ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle(-1, false));
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    default:
        break;
    }
}

bool CGarage::RightModTypeForThisGarage(CVehicle *pVeh)
{
    if (!pVeh)
        return false;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVeh->GetModelIndex());
    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    switch (Type)
    {
    case GARAGE_OPEN_FOR_LOW_RIDERS:
        if (pHandling->hFlags & HF_LOW_RIDER)
            return true;
        break;
    case GARAGE_OPEN_FOR_STREET_RACERS:
        if (pHandling->hFlags & HF_STREET_RACER)
            return true;
        break;
    case GARAGE_OPEN_FOR_NORMAL_CARS:
        if (!(pHandling->hFlags & (HF_LOW_RIDER | HF_STREET_RACER)))
            return true;
        break;
    }
    return false;
}

bool CGarage::IsStaticPlayerCarEntirelyInside()
{
    float SpeedX, SpeedY, SpeedZ, SpeedSqr;
    CAutomobile *pCar;

    if (!FindPlayerVehicle(-1, false))
        return false;
    if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() != VEHICLE_TYPE_CAR &&
        FindPlayerVehicle(-1, false)->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
        return false;

    if (FindPlayerPed(-1)->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
        return false;

    pCar = (CAutomobile *)FindPlayerVehicle(-1, false);

    if (pCar->GetPosition().x < MinX || pCar->GetPosition().x > MaxX || pCar->GetPosition().y < MinY ||
        pCar->GetPosition().y > MaxY)
        return false;

    SpeedX = ABS(pCar->m_vecMoveSpeed.x);
    if (SpeedX > 0.01f)
        return false;
    SpeedY = ABS(pCar->m_vecMoveSpeed.y);
    if (SpeedY > 0.01f)
        return false;
    SpeedZ = ABS(pCar->m_vecMoveSpeed.z);
    if (SpeedZ > 0.01f)
        return false;

    SpeedSqr = SpeedX * SpeedX + SpeedY * SpeedY + SpeedZ * SpeedZ;

    if (SpeedSqr > 0.0001f)
        return false;

    return IsEntityEntirelyInside3D(pCar, 0.0f);
}

bool CGarage::IsEntityEntirelyInside3D(CEntity *pEntity, float Margin)
{
    if (pEntity->GetPosition().x < MinX - Margin || pEntity->GetPosition().x > MaxX + Margin ||
        pEntity->GetPosition().y < MinY - Margin || pEntity->GetPosition().y > MaxY + Margin ||
        pEntity->GetPosition().z < BaseZ - Margin || pEntity->GetPosition().z > CeilingZ + Margin)
        return false;

    Int16 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (!IsPointInsideGarage(Center, Margin - pColData->GetSphere(ColSphere).m_fRadius))
                return false;
        }
    }
    return true;
}

bool CGarage::IsEntityEntirelyOutside(CEntity *pEntity, float Margin)
{
    if (pEntity->GetPosition().x > MinX - Margin && pEntity->GetPosition().x < MaxX + Margin &&
        pEntity->GetPosition().y > MinY - Margin && pEntity->GetPosition().y < MaxY + Margin)
        return false;

    Int16 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius + Margin))
                return false;
        }
    }
    return true;
}

bool CGarage::IsGarageEmpty()
{
    Int16 Num;
    CEntity *apEnts[16];
    Int16 C;

    CWorld::FindObjectsIntersectingCube(CVector(MinX, MinY, BaseZ), CVector(MaxX, MaxY, CeilingZ), &Num, 16, apEnts,
                                        false, true, true, false, false);

    for (C = 0; C < Num; C++)
    {
        if (IsEntityTouching3D(apEnts[C]))
            return false;
    }
    return true;
}

bool CGarage::IsPlayerOutsideGarage(float Margin)
{
    if (FindPlayerVehicle(-1, false))
    {
        return IsEntityEntirelyOutside(FindPlayerVehicle(-1, false), Margin);
    }
    else
    {
        return IsEntityEntirelyOutside(FindPlayerPed(-1), Margin);
    }
}

bool CGarage::IsPlayerEntirelyInsideGarage()
{
    if (FindPlayerVehicle(-1, false))
    {
        return IsEntityEntirelyInside3D(FindPlayerVehicle(-1, false), 0.0f);
    }
    else
    {
        return IsEntityEntirelyInside3D(FindPlayerPed(-1), 0.0f);
    }
}

bool CGarage::IsEntityTouching3D(CEntity *pEntity)
{
    float Radius = pEntity->GetBoundRadius();

    if (pEntity->GetPosition().x < MinX - Radius || pEntity->GetPosition().x > MaxX + Radius ||
        pEntity->GetPosition().y < MinY - Radius || pEntity->GetPosition().y > MaxY + Radius ||
        pEntity->GetPosition().z < BaseZ - Radius || pEntity->GetPosition().z > CeilingZ + Radius)
        return false;

    Int32 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
    {
        Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

        if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
            return true;
    }
    return false;
}

bool CGarage::EntityHasASphereWayOutsideGarage(CEntity *pEntity, float Margin)
{
    Int32 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
    {
        Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

        if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius + Margin))
            return true;
    }
    return false;
}

bool CGarage::IsAnyOtherCarTouchingGarage(CVehicle *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException && pVehicle->GetStatus() != STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

void CGarage::ThrowCarsNearDoorOutOfGarage(CVehicle *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (!IsPointInsideGarage(Center, 0.0f))
                    {
                        CVector Diff;

                        Diff.x = pVehicle->GetPosition().x - (MinX + MaxX) * 0.5f;
                        Diff.y = pVehicle->GetPosition().y - (MinY + MaxY) * 0.5f;
                        Diff.z = 0.0f;
                        Diff.Normalise();
                        pVehicle->SetMoveSpeed(pVehicle->GetMoveSpeed() + Diff * 0.02f * CTimer::GetTimeStep());
                        ColSphere = pColData->GetNoOfSpheres();  // pushed once: done with this vehicle's spheres
                    }
                }
            }
        }
    }
}

bool CGarage::IsAnyOtherPedTouchingGarage(CPed *pException)
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed && pPed != pException)
        {
            if (IsEntityTouching3D(pPed))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pPed->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pPed->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

bool CGarage::IsAnyCarBlockingDoor()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

Int32 CGarage::CountCarsWithCenterPointWithinGarage(CEntity *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    Int32 Result = 0;
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException)
        {
            if (IsPointInsideGarage(pVehicle->GetPosition()))
                Result++;
        }
    }
    return Result;
}

void CGarage::RemoveCarsBlockingDoorNotInside()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                if (!IsPointInsideGarage(pVehicle->GetPosition()))
                {
                    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                    {
                        CWorld::Remove(pVehicle);
                        delete pVehicle;
                        return;
                    }
                }
            }
        }
    }
}

void CGarages::PrintMessages()
{
    if (CTimer::GetTimeInMilliseconds() >= MessageStartTime && CTimer::GetTimeInMilliseconds() < MessageEndTime)
    {
        GxtChar *pString;

        // the screen-scaling expressions are written out: no macro names for them reach the DWARF
        CFont::SetScale(SCALE_HUD_Y(1.4f));
        CFont::SetProportional(true);
        CFont::SetBackground(false, false);
        CFont::SetCentreSize(HUD_RIGHT_X(230.0f));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        if (MessageNumberInString2 >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, MessageNumberInString2, -1, -1, -1, -1,
                                            gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2, SCALE_HUD_Y(155.0f), gGxtString);
        }
        else if (MessageNumberInString >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, -1, -1, -1, -1, -1, gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2, SCALE_HUD_Y(155.0f), gGxtString);
        }
        else
        {
            CFont::PrintString(RsGlobal.screenWidth / 2, SCALE_HUD_Y(155.0f), TheText.Get(MessageIDString));
        }
    }
    else
    {
        MessageIDString[0] = '\0';
    }
}

bool CGarages::IsCarSprayable(CVehicle *pCar)
{
    if (pCar->m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        return false;

    if (pCar->IsLawEnforcementVehicle())
        return false;

    if (pCar->GetVehicleType() == VEHICLE_TYPE_BMX)
        return false;

    switch (pCar->GetModelIndex())
    {
    // model ids (the DWARF has no names for them): fire truck, ambulance, bus, coach
    case MODEL_FIRETRUK:
    case MODEL_AMBULAN:
    case MODEL_BUS:
    case MODEL_COACH:
        return false;
    }
    return true;
}

void CGarage::BuildRotatedDoorMatrix(CEntity *pDoor, float RotationAmount)
{
    float Rotation = RotationAmount * -HALFPI;
    float SinRot = CMaths::Sin(Rotation);
    float CosRot = CMaths::Cos(Rotation);

    CVector UpVector(-SinRot * pDoor->GetMatrix().yy, SinRot * pDoor->GetMatrix().xy, CosRot);
    CVector SideVector = CrossProduct(pDoor->GetMatrix().GetForward(), UpVector);

    pDoor->GetMatrix().xx = SideVector.x;
    pDoor->GetMatrix().yx = SideVector.y;
    pDoor->GetMatrix().zx = SideVector.z;
    pDoor->GetMatrix().xz = UpVector.x;
    pDoor->GetMatrix().yz = UpVector.y;
    pDoor->GetMatrix().zz = UpVector.z;
}

void CGarages::TriggerMessage(char *pMessageID, Int16 NumberInString, UInt16 Duration, Int16 NumberInString2)
{
    if (strcmp(pMessageID, MessageIDString) == 0 && CTimer::GetTimeInMilliseconds() >= MessageStartTime &&
        CTimer::GetTimeInMilliseconds() <= MessageEndTime)
    {
        if (CTimer::GetTimeInMilliseconds() - MessageStartTime > 500)
        {
            MessageStartTime = CTimer::GetTimeInMilliseconds() - 500;
            MessageEndTime = MessageStartTime + Duration;
            MessageNumberInString = NumberInString;
            MessageNumberInString2 = NumberInString2;
        }
    }
    else
    {
        strcpy(MessageIDString, pMessageID);
        MessageStartTime = CTimer::GetTimeInMilliseconds();
        MessageEndTime = CTimer::GetTimeInMilliseconds() + Duration;
        MessageNumberInString = NumberInString;
        MessageNumberInString2 = NumberInString2;
    }
}

void CGarages::SetTargetCarForMissionGarage(Int16 NumGarage, CAutomobile *pCar)
{
    if (pCar == NULL)
    {
        aGarages[NumGarage].pCarToCollect = NULL;
    }
    else
    {
        aGarages[NumGarage].pCarToCollect = pCar;
        REGREF((CEntity *)pCar, (CEntity **)&aGarages[NumGarage].pCarToCollect);
        if (aGarages[NumGarage].GetState() == CGarage::GSTATE_MISSIONCOMPLETED)
            aGarages[NumGarage].SetState(CGarage::GSTATE_CLOSED);
    }
}

bool CGarages::HasCarBeenDroppedOffYet(Int16 NumGarage)
{
    return aGarages[NumGarage].GetState() == CGarage::GSTATE_MISSIONCOMPLETED;
}

void CGarages::DeActivateGarage(Int16 NumGarage)
{
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Flags.bDeActivated = true;
}

void CGarages::ActivateGarage(Int16 NumGarage)
{
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Flags.bDeActivated = false;

    if (pGarage->Type == CGarage::GARAGE_FORCARTOCOMEOUTOF)
    {
        if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
            pGarage->SetState(CGarage::GSTATE_OPENING);
    }
}

bool CGarages::IsGarageOpen(Int16 NumGarage)
{
    CGarage *pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_OPEN ||
        pGarage->GetState() == CGarage::GSTATE_OPENEDWAITINGTOBEREACTIVATED)
    {
        return true;
    }
    return false;
}

bool CGarages::IsGarageClosed(Int16 NumGarage)
{
    CGarage *pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
    {
        return true;
    }
    return false;
}

void CGarage::OpenThisGarage()
{
    if (State == GSTATE_CLOSED || State == GSTATE_CLOSING || State == GSTATE_MISSIONCOMPLETED)
    {
        SetState(GSTATE_OPENING);
    }
}

void CGarage::CloseThisGarage()
{
    if (State == GSTATE_OPEN || State == GSTATE_OPENING)
    {
        SetState(GSTATE_CLOSING);
    }
}

float CGarage::CalcDistToGarageRectangleSquared(float X, float Y)
{
    float DistX, DistY;

    if (X < MinX)
        DistX = X - MinX;
    else if (X > MaxX)
        DistX = X - MaxX;
    else
        DistX = 0.0f;

    if (Y < MinY)
        DistY = Y - MinY;
    else if (Y > MaxY)
        DistY = Y - MaxY;
    else
        DistY = 0.0f;

    return DistX * DistX + DistY * DistY;
}

bool CGarages::HasResprayHappened(Int16 NumGarage)
{
    bool ReturnVal = aGarages[NumGarage].Flags.bResprayHappened;

    aGarages[NumGarage].Flags.bResprayHappened = false;

    return ReturnVal;
}

bool CGarages::IsThisCarWithinGarageArea(Int16 NumGarage, CEntity *pEntity)
{
    return aGarages[NumGarage].IsEntityEntirelyInside3D(pEntity, 0.0f);
}

void CStoredCar::StoreCar(CVehicle *pCar)
{
    ModelIndex = pCar->GetModelIndex();
    CoorX = pCar->GetPosition().x;
    CoorY = pCar->GetPosition().y;
    CoorZ = pCar->GetPosition().z;
    iFrontX = pCar->GetMatrix().GetForward().x * 100.0f;
    iFrontY = pCar->GetMatrix().GetForward().y * 100.0f;
    iFrontZ = pCar->GetMatrix().GetForward().z * 100.0f;
    Colour1 = pCar->m_colour1;
    Colour2 = pCar->m_colour2;
    Colour3 = pCar->m_colour3;
    Colour4 = pCar->m_colour4;
    RadioStation = pCar->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation;
    FlagsLocal = pCar->hFlagsLocal;
    Comp1 = pCar->m_comp1;
    Comp2 = pCar->m_comp2;
    Bits = 0;
    if (pCar->m_nPhysicalFlags.bNotDamagedByBullets)
        Bits |= STOREDCAR_BULLETPROOF;
    if (pCar->m_nPhysicalFlags.bNotDamagedByFlames)
        Bits |= STOREDCAR_FIREPROOF;
    if (pCar->m_nPhysicalFlags.bIgnoresExplosions)
        Bits |= STOREDCAR_EXPLOSIONPROOF;
    if (pCar->m_nPhysicalFlags.bNotDamagedByCollisions)
        Bits |= STOREDCAR_COLLISIONPROOF;
    if (pCar->m_nPhysicalFlags.bNotDamagedByMelee)
        Bits |= STOREDCAR_MELEEPROOF;
    if (pCar->m_nVehicleFlags.bUpgradedStereo)
        Bits |= STOREDCAR_UPGRADED_STEREO;
    if (pCar->hFlagsLocal & HF_HYDRAULICS_INSTALLED)
        Bits |= STOREDCAR_HYDRAULICS;
    if (pCar->hFlagsLocal & HF_NOS_INSTALLED)
        Bits |= STOREDCAR_NOS;

    if (pCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pCar->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        BombOnBoard = pCar->BombOnBoard;
    }

    for (int32 i = 0; i < NUM_STORED_CAR_MODS; i++)
        CarMods[i] = pCar->m_upgrades[i];
    PaintJob = pCar->GetRemapIndex();

    m_nNitroBoosts = pCar->m_nNitroBoosts;
}

CVehicle *CStoredCar::RestoreCar()
{
    CVehicle *pNewVehicle;

    CStreaming::RequestModel(ModelIndex, STRFLAG_FORCE_LOAD);

    for (int32 i = 0; i < NUM_STORED_CAR_MODS; i++)
    {
        if (CarMods[i] != -1)
        {
            CStreaming::RequestVehicleUpgrade(CarMods[i], 0);
        }
    }

    if (!CStreaming::HasModelLoaded(ModelIndex))
        return NULL;

    for (int32 i = 0; i < NUM_STORED_CAR_MODS; i++)
    {
        if (CarMods[i] != -1)
        {
            if (!CStreaming::HasVehicleUpgradeLoaded(CarMods[i]))
                return NULL;
        }
    }

    CVehicleModelInfo::SetComponentsToUse(Comp1, Comp2);

    switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(ModelIndex))->GetVehicleClass())
    {
    case VEHICLE_TYPE_MONSTERTRUCK:
        pNewVehicle = new CMonsterTruck(ModelIndex, RANDOM_VEHICLE);
        break;
    case VEHICLE_TYPE_QUADBIKE:
        pNewVehicle = new CQuadBike(ModelIndex, RANDOM_VEHICLE);
        break;
    case VEHICLE_TYPE_HELI:
        pNewVehicle = new CHeli(ModelIndex, RANDOM_VEHICLE);
        break;
    case VEHICLE_TYPE_PLANE:
        pNewVehicle = new CPlane(ModelIndex, RANDOM_VEHICLE);
        break;
    case VEHICLE_TYPE_BIKE:
        pNewVehicle = new CBike(ModelIndex, RANDOM_VEHICLE);
        ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
        break;
    case VEHICLE_TYPE_BMX:
        pNewVehicle = new CBmx(ModelIndex, RANDOM_VEHICLE);
        ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
        break;
    case VEHICLE_TYPE_TRAILER:
        pNewVehicle = new CTrailer(ModelIndex, RANDOM_VEHICLE);
        break;
    case VEHICLE_TYPE_BOAT:
        pNewVehicle = new CBoat(ModelIndex, RANDOM_VEHICLE);
        break;
    default:
        pNewVehicle = new CAutomobile(ModelIndex, RANDOM_VEHICLE, true);
        break;
    }

    pNewVehicle->SetPosition(CoorX, CoorY, CoorZ);
    float FrontX = iFrontX / 100.0f;
    float FrontY = iFrontY / 100.0f;
    float FrontZ = iFrontZ / 100.0f;
    pNewVehicle->GetMatrix().xy = FrontX;
    pNewVehicle->GetMatrix().yy = FrontY;
    pNewVehicle->GetMatrix().zy = FrontZ;
    pNewVehicle->GetMatrix().xx = FrontY;
    pNewVehicle->GetMatrix().yx = -FrontX;
    pNewVehicle->GetMatrix().zx = 0.0f;

    pNewVehicle->SetStatus(STATUS_ABANDONED);

    pNewVehicle->GetMatrix().xz = 0.0f;
    pNewVehicle->GetMatrix().yz = 0.0f;
    pNewVehicle->GetMatrix().zz = 1.0f;
    pNewVehicle->pDriver = NULL;
    pNewVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioStation = RadioStation;
    pNewVehicle->hFlagsLocal = FlagsLocal;

    pNewVehicle->m_nVehicleFlags.bFreebies = false;
    pNewVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
    pNewVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;

    if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        pNewVehicle->BombOnBoard = BombOnBoard;

    if (Bits & STOREDCAR_BULLETPROOF)
        pNewVehicle->m_nPhysicalFlags.bNotDamagedByBullets = true;
    if (Bits & STOREDCAR_FIREPROOF)
        pNewVehicle->m_nPhysicalFlags.bNotDamagedByFlames = true;
    if (Bits & STOREDCAR_EXPLOSIONPROOF)
        pNewVehicle->m_nPhysicalFlags.bIgnoresExplosions = true;
    if (Bits & STOREDCAR_COLLISIONPROOF)
        pNewVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = true;
    if (Bits & STOREDCAR_MELEEPROOF)
        pNewVehicle->m_nPhysicalFlags.bNotDamagedByMelee = true;
    if (Bits & STOREDCAR_UPGRADED_STEREO)
    {
        pNewVehicle->m_nVehicleFlags.bUpgradedStereo = true;
        pNewVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = BASS_BOOST;
    }
    if (Bits & STOREDCAR_HYDRAULICS)
        pNewVehicle->hFlagsLocal |= HF_HYDRAULICS_INSTALLED;
    if (Bits & STOREDCAR_NOS)
        pNewVehicle->hFlagsLocal |= HF_NOS_INSTALLED;

    for (int32 i = 0; i < NUM_STORED_CAR_MODS; i++)
        pNewVehicle->m_upgrades[i] = CarMods[i];
    pNewVehicle->SetupUpgradesAfterLoad();
    pNewVehicle->SetRemap(PaintJob);
    pNewVehicle->m_nVehicleFlags.bEngineOn = false;
    pNewVehicle->m_nNitroBoosts = m_nNitroBoosts;

    pNewVehicle->m_colour1 = Colour1;
    pNewVehicle->m_colour2 = Colour2;
    pNewVehicle->m_colour3 = Colour3;
    pNewVehicle->m_colour4 = Colour4;
    pNewVehicle->m_nVehicleFlags.bDontSetColourWhenRemapping = true;

    return pNewVehicle;
}

void CGarage::StoreAndRemoveCarsForThisHideOut(CStoredCar *aStoredCars, Int32 MaxNumStored)
{
    Int32 C;

    for (C = 0; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }

    C = 0;

    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && IsPointInsideGarage(pVehicle->GetPosition()))
        {
            if (pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
            {
                if (C < MIN(MaxNumStored, 4) && !EntityHasASphereWayOutsideGarage(pVehicle, 1.0f))
                {
                    aStoredCars[C].StoreCar(pVehicle);
                    C++;
                }

                CWorld::Players[CWorld::PlayerInFocus].CancelPlayerEnteringCars(pVehicle);

                CWorld::Remove(pVehicle);
                delete pVehicle;
            }
        }
    }

    for (; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }
}

void CGarage::StoreAndRemoveCarsForThisImpoundingGarage(CStoredCar *aStoredCars, Int32 MaxNumStored)
{
    Int32 C;

    for (C = 0; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }

    C = 0;

    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && IsPointInsideGarage(pVehicle->GetPosition()))
        {
            if (pVehicle->GetVehicleCreatedBy() != MISSION_VEHICLE)
            {
                if (C < MIN(MaxNumStored, 4) && !EntityHasASphereWayOutsideGarage(pVehicle, 1.0f))
                {
                    aStoredCars[C].StoreCar(pVehicle);
                    C++;
                }

                CWorld::Players[CWorld::PlayerInFocus].CancelPlayerEnteringCars(pVehicle);

                CWorld::Remove(pVehicle);
                delete pVehicle;
            }
        }
    }

    for (; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        aStoredCars[C].ModelIndex = 0;
    }
}

void CGarage::NeatlyLineUpStoredCars(CStoredCar *aStoredCars)
{
    Int32 Cars;

    CVector Offset, StartCoors, Front;

    StartCoors = CVector(BaseX, BaseY, BaseZ + 0.5f);
    StartCoors += CVector(Delta1X, Delta1Y, 0.0f) * Delta1Length * 0.5f;
    StartCoors += CVector(Delta2X, Delta2Y, 0.0f) * Delta2Length * 0.5f;

    Offset = CVector(Delta1X, Delta1Y, 0.0f);
    Offset.Normalise();
    Front.x = Offset.y;
    Front.y = -Offset.x;
    Front.z = 0.0f;
    Offset *= 4.0f;
    StartCoors -= Offset;

    Cars = 0;
    while (aStoredCars[Cars].ModelIndex && Cars < 3)
    {
        aStoredCars[Cars].CoorX = StartCoors.x + Offset.x * Cars;
        aStoredCars[Cars].CoorY = StartCoors.y + Offset.y * Cars;
        aStoredCars[Cars].CoorZ = StartCoors.z + Offset.z * Cars;
        aStoredCars[Cars].iFrontX = Front.x * 100.0f;
        aStoredCars[Cars].iFrontY = Front.y * 100.0f;
        aStoredCars[Cars].iFrontZ = Front.z * 100.0f;

        Cars++;
    }
}

bool CGarage::RestoreCarsForThisHideOut(CStoredCar *aStoredCars)
{
    Int32 C;
    CVehicle *pVehicle;

    for (C = 0; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        if (aStoredCars[C].ModelIndex)
        {
            pVehicle = aStoredCars[C].RestoreCar();

            if (pVehicle)
            {
                pVehicle->m_nVehicleFlags.bImpounded = false;
                CWorld::Add(pVehicle);
                aStoredCars[C].ModelIndex = 0;
            }
        }
    }

    for (C = 0; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        if (aStoredCars[C].ModelIndex)
            return false;
    }
    return true;
}

bool CGarage::RestoreCarsForThisImpoundingGarage(CStoredCar *aStoredCars)
{
    Int32 C;
    CVehicle *pVehicle;

    for (C = 0; C < 3; C++)
    {
        if (aStoredCars[C].ModelIndex)
        {
            // Unused, but the original computed it from the garage: callers pass `this` (unconfirmed what it held)
            CVector Offset(BaseX, BaseY, BaseZ);

            pVehicle = aStoredCars[C].RestoreCar();

            if (pVehicle)
            {
                pVehicle->m_nVehicleFlags.bImpounded = true;
                CWorld::Add(pVehicle);
                switch (pVehicle->GetVehicleType())
                {
                case VEHICLE_TYPE_CAR:
                    ((CAutomobile *)pVehicle)->PlaceOnRoadProperly();
                    break;
                case VEHICLE_TYPE_BIKE:
                    ((CBike *)pVehicle)->PlaceOnRoadProperly();
                    break;
                }
                aStoredCars[C].ModelIndex = 0;
            }
        }
    }

    for (C = 0; C < 3; C++)
    {
        if (aStoredCars[C].ModelIndex)
            return false;
    }
    return true;
}

bool CGarages::IsPointInAGarageCameraZone(CVector Coors)
{
    Int32 Index;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        switch (aGarages[Index].Type)
        {
        case CGarage::GARAGE_NONE:
            break;
        case CGarage::GARAGE_COLLECTCARS_1:
        case CGarage::GARAGE_COLLECTCARS_2:
        case CGarage::GARAGE_COLLECTCARS_3:
        case CGarage::GARAGE_COLLECTCARS_4:
            if (aGarages[Index].IsPointInsideGarage(Coors, 0.5f))
                return true;
            break;
        default:
            if (aGarages[Index].IsPointInsideGarage(Coors, 0.5f))
                return true;
            break;
        }
    }
    return false;
}

bool CGarages::CameraShouldBeOutside()
{
    return bCamShouldBeOutside;
}

void CGarages::GivePlayerDetonator()
{
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    int32 slot = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_DETONATOR, 1)->m_nWeaponSlot;

    pPlayerPed->GiveWeapon(WEAPONTYPE_DETONATOR, 1, true);
    pPlayerPed->m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    pPlayerPed->GetPlayerData()->m_nChosenWeapon = slot;

    if (pPlayerPed->m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        pPlayerPed->m_eStoredWeapon = WEAPONTYPE_DETONATOR;
}

float CGarages::FindDoorHeightForMI(UInt32 MI)
{
    return CModelInfo::GetColModel(MI).GetBoundBox().m_vecMax.z -
           CModelInfo::GetModelInfo(MI)->GetColModel().GetBoundBox().m_vecMin.z - 0.1f;
}

void CGarage::TidyUpGarage()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    int32 i = pool.GetSize();

    // original bug: --i never looks at slot 0 (here and in TidyUpGarageClose)
    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh && (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
        {
            if (IsPointInsideGarage(pVeh->GetPosition()))
            {
                if (pVeh->GetStatus() == STATUS_WRECKED || pVeh->GetMatrix().GetUp().z < 0.5f)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                }
            }
        }
    }
}

void CGarage::TidyUpGarageClose()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    int32 i = pool.GetSize();
    Int32 ColSphere;
    CVector Center;
    bool bRemove;

    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh &&
            (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE) &&
            pVeh->GetStatus() == STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVeh))
            {
                bRemove = false;

                if (State != GSTATE_CLOSED)
                {
                    CColModel *pColModel = &pVeh->GetColModel();
                    CCollisionData *pColData = pColModel->GetCollisionData();

                    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                    {
                        Center = pVeh->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                        if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                            bRemove = true;
                    }
                }
                else
                {
                    bRemove = true;
                }

                if (bRemove)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                    // The original has a line here its closing braces don't need, and tests the call above with
                    // `cmp r0, #1; bne`: SelectionDAG inverts a branch whose true successor comes next in the IR. This
                    // continue's edge is the loop's oldest backedge, so LoopSimplify puts the backedge block after the
                    // remove block rather than after the call's block.
                    continue;
                }
            }
        }
    }
}

void CGarages::PlayerArrestedOrDied()
{
    Int32 Index;
    UInt32 GarageToBeTidied;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
            aGarages[Index].PlayerArrestedOrDied();
    }

    MessageStartTime = MessageEndTime = 0;
}

void CGarage::PlayerArrestedOrDied()
{
    switch (Type)
    {
    case GARAGE_BOMBSHOP1:
    case GARAGE_BOMBSHOP2:
    case GARAGE_BOMBSHOP3:
    case GARAGE_RESPRAY:
    case GARAGE_CRUSHER:
        switch (State)
        {
        case GSTATE_CLOSED:
        case GSTATE_CLOSING:
        case GSTATE_OPENING:
            SetState(GSTATE_OPENING);
            break;
        }
        break;
    case GARAGE_MISSION:
    case GARAGE_COLLECTORSITEMS:
    case GARAGE_COLLECTSPECIFICCARS:
    case GARAGE_COLLECTCARS_1:
    case GARAGE_COLLECTCARS_2:
    case GARAGE_COLLECTCARS_3:
    case GARAGE_FORCARTOCOMEOUTOF:
    case GARAGE_60SECONDS:
    case GARAGE_MISSION_KEEPCAR:
    case GARAGE_FOR_SCRIPT_TO_OPEN:
    case GARAGE_HIDEOUT_ONE:
    case GARAGE_HIDEOUT_TWO:
    case GARAGE_HIDEOUT_THREE:
    case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
    case GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR:
    case GARAGE_MISSION_KEEPCAR_REMAINCLOSED:
    case GARAGE_COLLECTCARS_4:
    case GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR:
    case GARAGE_HIDEOUT_FOUR:
    case GARAGE_HIDEOUT_FIVE:
    case GARAGE_HIDEOUT_SIX:
    case GARAGE_HIDEOUT_SEVEN:
    case GARAGE_HIDEOUT_EIGHT:
    case GARAGE_HIDEOUT_NINE:
    case GARAGE_HIDEOUT_TEN:
    case GARAGE_HIDEOUT_ELEVEN:
    case GARAGE_HIDEOUT_TWELVE:
    case GARAGE_POLICE_IMPOUND_LA:
    case GARAGE_POLICE_IMPOUND_SF:
    case GARAGE_POLICE_IMPOUND_LV:
    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
    case GARAGE_HIDEOUT_THIRTEEN:
    case GARAGE_HIDEOUT_FOURTEEN:
    case GARAGE_HIDEOUT_FIFTEEN:
    case GARAGE_HIDEOUT_SIXTEEN:
    case GARAGE_CLOSE_WHEN_EMPTY:
    case GARAGE_HIDEOUT_SEVENTEEN:
    case GARAGE_HIDEOUT_EIGHTEEN:
        switch (GetState())
        {
        case GSTATE_OPEN:
        case GSTATE_CLOSING:
        case GSTATE_OPENING:
            SetState(GSTATE_CLOSING);
            break;
        }
        break;
    }
}

void CGarage::CenterCarInGarage(CVehicle *pVehicle)
{
    CVector CenterPoint, Diff;
    CVector OldCoors;
    float Dist;

    if (IsAnyOtherCarTouchingGarage(FindPlayerVehicle(-1, false)))
        return;
    if (IsAnyOtherPedTouchingGarage(FindPlayerPed(-1)))
        return;

    OldCoors = pVehicle->GetPosition();

    CenterPoint = CVector((MinX + MaxX) * 0.5f, (MinY + MaxY) * 0.5f, OldCoors.z);

    Diff = CenterPoint - OldCoors;
    Dist = Diff.Magnitude();

    if (Dist < 0.4f)
    {
        pVehicle->GetMatrix().tx = CenterPoint.x;
        pVehicle->GetMatrix().ty = CenterPoint.y;
    }
    else
    {
        pVehicle->GetMatrix().tx += Diff.x * (0.4f / Dist);
        pVehicle->GetMatrix().ty += Diff.y * (0.4f / Dist);
    }

    if (!IsEntityEntirelyInside3D(pVehicle, 0.3f))
    {
        pVehicle->SetPosition(OldCoors);
    }
}

void CGarage::FindDoorsWithGarage(CObject **ppDoor1, CObject **ppDoor2)
{
    *ppDoor1 = *ppDoor2 = NULL;

    Int8 OurIndex = this - CGarages::aGarages;

    float Dist1 = 99999.9f;
    float Dist2 = 99999.9f;
    CVector TestCoors = CVector(BaseX, BaseY, BaseZ);
    TestCoors += CVector(Delta1X, Delta1Y, 0.0f) * (Delta1Length * 0.5f);
    TestCoors += CVector(Delta2X, Delta2Y, 0.0f) * (Delta2Length * 0.5f);

    CObjectPool &ObjectPool = CPools::GetObjectPool();
    CObject *pObj;
    Int32 i = ObjectPool.GetSize();

    while (i--)
    {
        pObj = ObjectPool.GetSlot(i);

        if (pObj && pObj->m_Garage == OurIndex)
        {
            float Dist = (TestCoors - pObj->GetPosition()).Magnitude2D();

            if (*ppDoor1)
            {
                if (Dist < Dist1)
                {
                    *ppDoor2 = *ppDoor1;
                    Dist2 = Dist1;
                    *ppDoor1 = pObj;
                    Dist1 = Dist;
                }
                // The null test comes first: line 5229's load is at the condition's start, its || 16 columns on (17 here:
                // the exact spelling is unconfirmed).
                else if (*ppDoor2 == NULL || Dist < Dist2)
                {
                    *ppDoor2 = pObj;
                    Dist2 = Dist;
                }
            }
            else
            {
                *ppDoor1 = pObj;
                Dist1 = Dist;
            }
        }
    }
}

bool CGarage::IsPointInsideGarage(CVector Point)
{
    float DotProd;

    if (Point.z < BaseZ)
        return false;
    if (Point.z > CeilingZ)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta1Length)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta2Length)
        return false;

    return true;
}

bool CGarage::IsPointInsideGarage(CVector Point, float Margin)
{
    float DotProd;

    if (Point.z < BaseZ - Margin)
        return false;
    if (Point.z > CeilingZ + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta1Length + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta2Length + Margin)
        return false;

    return true;
}

void CGarages::CloseHideOutGaragesBeforeSave()
{
    Int32 Index;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        switch (aGarages[Index].Type)
        {
        case CGarage::GARAGE_HIDEOUT_ONE:
        case CGarage::GARAGE_HIDEOUT_TWO:
        case CGarage::GARAGE_HIDEOUT_THREE:
        case CGarage::GARAGE_HIDEOUT_FOUR:
        case CGarage::GARAGE_HIDEOUT_FIVE:
        case CGarage::GARAGE_HIDEOUT_SIX:
        case CGarage::GARAGE_HIDEOUT_SEVEN:
        case CGarage::GARAGE_HIDEOUT_EIGHT:
        case CGarage::GARAGE_HIDEOUT_NINE:
        case CGarage::GARAGE_HIDEOUT_TEN:
        case CGarage::GARAGE_HIDEOUT_ELEVEN:
        case CGarage::GARAGE_HIDEOUT_TWELVE:
        case CGarage::GARAGE_HIDEOUT_THIRTEEN:
        case CGarage::GARAGE_HIDEOUT_FOURTEEN:
        case CGarage::GARAGE_HIDEOUT_FIFTEEN:
        case CGarage::GARAGE_HIDEOUT_SIXTEEN:
        case CGarage::GARAGE_HIDEOUT_EIGHTEEN:
            if (aGarages[Index].GetState() != CGarage::GSTATE_CLOSED)
            {
                aGarages[Index].SetState(CGarage::GSTATE_CLOSED);
                aGarages[Index].StoreAndRemoveCarsForThisHideOut(
                    aCarsInSafeHouse[FindSafeHouseIndexForGarageType(aGarages[Index].Type)], 4);
                aGarages[Index].RemoveCarsBlockingDoorNotInside();
                aGarages[Index].Openness = 0.0f;
            }
            break;
        }
    }
}

Int32 CGarages::CountCarsInHideoutGarage(UInt8 Type)
{
    Int32 Result = 0, C;
    for (C = 0; C < MAX_CARS_IN_SAFE_HOUSE; C++)
    {
        if (aCarsInSafeHouse[FindSafeHouseIndexForGarageType(Type)][C].ModelIndex)
            Result++;
    }
    return Result;
}

Int32 CGarage::FindMaxNumStoredCarsForGarage()
{
    if (Type == GARAGE_HIDEOUT_ONE)
        return 2;
    return 4;
}

void CGarages::StopCarFromBlowingUp(CAutomobile *pCar)
{
    pCar->m_BlowUpTimer = 0.0f;
    pCar->m_nHealth = MAX(pCar->m_nHealth, 300.0f);
    pCar->Damage.SetEngineStatus(MAX(275, pCar->Damage.GetEngineStatus()));
}

bool CGarages::IsPointWithinHideOutGarage(CVector &Point)
{
    Int32 Garage;

    for (Garage = 0; Garage < MAX_NUM_GARAGES; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
        case CGarage::GARAGE_HIDEOUT_ONE:
        case CGarage::GARAGE_HIDEOUT_TWO:
        case CGarage::GARAGE_HIDEOUT_THREE:
        case CGarage::GARAGE_HIDEOUT_FOUR:
        case CGarage::GARAGE_HIDEOUT_FIVE:
        case CGarage::GARAGE_HIDEOUT_SIX:
        case CGarage::GARAGE_HIDEOUT_SEVEN:
        case CGarage::GARAGE_HIDEOUT_EIGHT:
        case CGarage::GARAGE_HIDEOUT_NINE:
        case CGarage::GARAGE_HIDEOUT_TEN:
        case CGarage::GARAGE_HIDEOUT_ELEVEN:
        case CGarage::GARAGE_HIDEOUT_TWELVE:
        case CGarage::GARAGE_HIDEOUT_THIRTEEN:
        case CGarage::GARAGE_HIDEOUT_FOURTEEN:
        case CGarage::GARAGE_HIDEOUT_FIFTEEN:
        case CGarage::GARAGE_HIDEOUT_SIXTEEN:
        case CGarage::GARAGE_HIDEOUT_EIGHTEEN:
            if (aGarages[Garage].IsPointInsideGarage(Point))
                return true;
            break;
        }
    }
    return false;
}

bool CGarages::IsPointWithinAnyGarage(CVector &Point)
{
    Int32 Garage;

    for (Garage = 0; Garage < MAX_NUM_GARAGES; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
        case CGarage::GARAGE_NONE:
            break;
        default:
            if (aGarages[Garage].IsPointInsideGarage(Point))
                return true;
            break;
        }
    }
    return false;
}

// aCarsInSafeHouse's row for a garage type: the hideouts in order, the three impounds after the twelfth (rows 12-14);
// GARAGE_HIDEOUT_SEVENTEEN stores no cars
Int32 CGarages::FindSafeHouseIndexForGarageType(Int32 GarageType)
{
    switch (GarageType)
    {
    case CGarage::GARAGE_HIDEOUT_ONE:
        return 0;
    case CGarage::GARAGE_HIDEOUT_TWO:
        return 1;
    case CGarage::GARAGE_HIDEOUT_THREE:
        return 2;
    case CGarage::GARAGE_HIDEOUT_FOUR:
        return 3;
    case CGarage::GARAGE_HIDEOUT_FIVE:
        return 4;
    case CGarage::GARAGE_HIDEOUT_SIX:
        return 5;
    case CGarage::GARAGE_HIDEOUT_SEVEN:
        return 6;
    case CGarage::GARAGE_HIDEOUT_EIGHT:
        return 7;
    case CGarage::GARAGE_HIDEOUT_NINE:
        return 8;
    case CGarage::GARAGE_HIDEOUT_TEN:
        return 9;
    case CGarage::GARAGE_HIDEOUT_ELEVEN:
        return 10;
    case CGarage::GARAGE_HIDEOUT_TWELVE:
        return 11;
    case CGarage::GARAGE_POLICE_IMPOUND_LA:
        return 12;
    case CGarage::GARAGE_POLICE_IMPOUND_SF:
        return 13;
    case CGarage::GARAGE_POLICE_IMPOUND_LV:
        return 14;
    case CGarage::GARAGE_HIDEOUT_THIRTEEN:
        return 15;
    case CGarage::GARAGE_HIDEOUT_FOURTEEN:
        return 16;
    case CGarage::GARAGE_HIDEOUT_FIFTEEN:
        return 17;
    case CGarage::GARAGE_HIDEOUT_SIXTEEN:
        return 18;
    case CGarage::GARAGE_HIDEOUT_EIGHTEEN:
        return 19;
    }
    return 0;
}

Int32 CGarages::FindGarageForObject(CObject *pObject)
{
    float ClosestDist = 99999.9f;
    Int32 ClosestGarage = -1;

    for (Int32 G = 0; G < NumGarages; G++)
    {
        if (aGarages[G].IsPointInsideGarage(pObject->GetPosition(), 7.0f))
        {
            CVector GarageCenter = CVector(aGarages[G].BaseX, aGarages[G].BaseY, aGarages[G].BaseZ);
            GarageCenter += CVector(aGarages[G].Delta1X, aGarages[G].Delta1Y, 0.0f) * (aGarages[G].Delta1Length * 0.5f);
            GarageCenter += CVector(aGarages[G].Delta2X, aGarages[G].Delta2Y, 0.0f) * (aGarages[G].Delta2Length * 0.5f);

            float Dist = (pObject->GetPosition() - GarageCenter).Magnitude();

            if (Dist < ClosestDist)
            {
                ClosestDist = Dist;
                ClosestGarage = G;
            }
        }
    }
    return ClosestGarage;
}

void CGarages::StoreCarInNearestImpoundingGarage(CVehicle *pVeh)
{
    Int32 ClosestGarage = -1;
    float ClosestDist = 99999.9f;

    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
        case CGarage::GARAGE_POLICE_IMPOUND_LA:
        case CGarage::GARAGE_POLICE_IMPOUND_SF:
        case CGarage::GARAGE_POLICE_IMPOUND_LV:
        {
            float Dist =
                (pVeh->GetPosition() - CVector(aGarages[Garage].BaseX, aGarages[Garage].BaseY, aGarages[Garage].BaseZ))
                    .Magnitude2D();

            if (Dist < ClosestDist)
            {
                ClosestDist = Dist;
                ClosestGarage = Garage;
            }
            break;
        }
        }
    }

    if (ClosestGarage >= 0)
    {
        Int32 NumCarsInGarage = 0;
        CStoredCar *aStoredCars = aCarsInSafeHouse[FindSafeHouseIndexForGarageType(aGarages[ClosestGarage].Type)];
        for (Int32 C = 0; C < 3; C++)
        {
            if (aStoredCars[C].ModelIndex)
                NumCarsInGarage++;
        }

        // a full impound drops its oldest car
        if (NumCarsInGarage == 3)
        {
            for (Int32 C = 0; C < 2; C++)
            {
                aStoredCars[C] = aStoredCars[C + 1];
            }
            NumCarsInGarage = 2;
        }

        aStoredCars[NumCarsInGarage].StoreCar(pVeh);
    }
}

void CObject::ProcessGarageDoorBehaviour()
{
    if (m_Garage < 0)
    {
        m_Garage = CGarages::FindGarageForObject(this);
    }

    if (m_Garage >= 0)
    {
        CVector BaseCoors = m_pRelatedDummy->GetPosition();
        float DoorHeight = CGarages::FindDoorHeightForMI(GetModelIndex());

        if (CGarages::aGarages[m_Garage].Flags.bRotatyDoor)
        {
            GetMatrix().tz = BaseCoors.z + DoorHeight * CGarages::aGarages[m_Garage].Openness * 0.48f;

            float Angle = CGarages::aGarages[m_Garage].Openness;
            if (CGarages::aGarages[m_Garage].Flags.bInvertRotation)
                Angle = -Angle;
            CGarage::BuildRotatedDoorMatrix(this, Angle);
        }
        else
        {
            switch (CGarages::aGarages[m_Garage].Type)
            {
            case CGarage::GARAGE_HIDEOUT_SEVENTEEN:
                GetMatrix().tz = BaseCoors.z - DoorHeight * CGarages::aGarages[m_Garage].Openness;
                break;
            case CGarage::GARAGE_HIDEOUT_EIGHTEEN:
                GetMatrix().tx = BaseCoors.x + CGarages::aGarages[m_Garage].Openness * GetMatrix().xx * -14.0f;
                break;
            default:
                GetMatrix().tz = BaseCoors.z + DoorHeight * CGarages::aGarages[m_Garage].Openness / 1.1f;
                break;
            }
        }

        m_nFlags.bUsesCollision = CGarages::aGarages[m_Garage].Flags.bShouldDoorsHaveCollision;

        UpdateRwMatrix();
        UpdateRwFrame();
    }
}

bool CGarages::IsModelIndexADoor(Int32 MI)
{
    if (MI >= 0)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(MI);

        if (pModelInfo)
        {
            if (pModelInfo->AsAtomicModelInfoPtr() && pModelInfo->AsAtomicModelInfoPtr()->GetIsGarageDoor())
            {
                return true;
            }
        }
    }
    return false;
}

void CGarages::AllRespraysCloseOrOpen(bool bOpen)
{
    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        if (aGarages[Garage].Type == CGarage::GARAGE_RESPRAY)
        {
            if (bOpen)
                aGarages[Garage].State = CGarage::GSTATE_OPEN;
            else
                aGarages[Garage].State = CGarage::GSTATE_CLOSED;
        }
    }
}
