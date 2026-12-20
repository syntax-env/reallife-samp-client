#include "GenericGameStorage.h"
#include "../Clothes/clothes.h"
#include "../Collision/Collision.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/pickups.h"
#include "../Control/script.h"
#include "../Control/tag.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/ropes.h"
#include "../Core/zones.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../Text/messages.h"
#include "../Text/text.h"

bool JustLoadedDontFadeInYet;
bool StillToFadeOut;
UInt32 TimeStartedCountingForFade;
UInt32 TimeToStayFadedBeforeFadeOut = 1750;

int CGenericGameStorage::m_currentSlotVersionNumber;
UInt32 CGenericGameStorage::ms_CheckSum;
char CGenericGameStorage::ms_ValidSaveName[260];
char CGenericGameStorage::ms_SaveFileNameJustSaved[260];
int32 CGenericGameStorage::ms_Slots[9];
GxtChar CGenericGameStorage::ms_SlotFileName[9][260];
char CGenericGameStorage::ms_LoadFileName[260];
char CGenericGameStorage::ms_LoadFileNameWithPath[260];
char CGenericGameStorage::ms_BlockTagName[6] = "BLOCK";
eLevelName CGenericGameStorage::ms_LevelToLoad;
GxtChar CGenericGameStorage::ms_SlotSaveDate[9][70];
uint8 *CGenericGameStorage::_ms_WorkBuffer;
EndianBuffer CGenericGameStorage::ms_WorkBuffer;
uint32 CGenericGameStorage::ms_WorkBufferPos;
uint32 CGenericGameStorage::ms_WorkBufferSize = SAVE_WORK_BUFFER_SIZE;
u_native CGenericGameStorage::ms_FileHandle;
UInt32 CGenericGameStorage::ms_FilePos;
UInt32 CGenericGameStorage::ms_FileSize;
bool CGenericGameStorage::ms_bFailed;
bool CGenericGameStorage::ms_bLoading;

GxtChar SlotSaveDate[9][70];
char anytimeMissionScript[8];
bool SkipBriefsClear;

GxtChar *GetSavedGameDateAndTime(int SlotNumber)
{
    return CGenericGameStorage::GetSlotSaveDatePC(SlotNumber);
}

CDate::CDate()
{
    Sec = 0;
    Min = 0;
    Hour = 0;
    Day = 0;
    Month = 0;
    Year = 0;
}

bool CDate::operator>(const CDate &RhsDate) const
{
    if (Year > RhsDate.Year)
    {
        return true;
    }
    else if (Year == RhsDate.Year)
    {
        if (Month > RhsDate.Month)
        {
            return true;
        }
        else if (Month == RhsDate.Month)
        {
            if (Day > RhsDate.Day)
            {
                return true;
            }
            else if (Day == RhsDate.Day)
            {
                if (Hour > RhsDate.Hour)
                {
                    return true;
                }
                else if (Hour == RhsDate.Hour)
                {
                    if (Min > RhsDate.Min)
                    {
                        return true;
                    }
                    else if (Min == RhsDate.Min)
                    {
                        if (Sec > RhsDate.Sec)
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CDate::operator<(const CDate &RhsDate) const
{
    if (Year < RhsDate.Year)
    {
        return true;
    }
    else if (Year == RhsDate.Year)
    {
        if (Month < RhsDate.Month)
        {
            return true;
        }
        else if (Month == RhsDate.Month)
        {
            if (Day < RhsDate.Day)
            {
                return true;
            }
            else if (Day == RhsDate.Day)
            {
                if (Hour < RhsDate.Hour)
                {
                    return true;
                }
                else if (Hour == RhsDate.Hour)
                {
                    if (Min < RhsDate.Min)
                    {
                        return true;
                    }
                    else if (Min == RhsDate.Min)
                    {
                        if (Sec < RhsDate.Sec)
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

bool CDate::operator==(const CDate &RhsDate) const
{
    if (Year == RhsDate.Year && Month == RhsDate.Month && Day == RhsDate.Day && Hour == RhsDate.Hour &&
        Min == RhsDate.Min && Sec == RhsDate.Sec)
        return true;
    return false;
}

void CDate::PopulateDateFields(const char &SecPara, const char &MinPara, const char &HourPara, const char &DayPara,
                               const char &MonthPara, const short YearPara)
{
    Sec = SecPara;
    Min = MinPara;
    Hour = HourPara;
    Day = DayPara;
    Month = MonthPara;
    Year = YearPara;
}

void CGenericGameStorage::InitRadioStationPositionList()
{
}

UInt32 CGenericGameStorage::GetSavedRadioStationPosition(Int32 i)
{
    return 0;
}

void CGenericGameStorage::DoAnytimeSavingStuffAfterSucessLoad()
{
    if (anytimeMissionScript[0] != '\0')
    {
        SkipBriefsClear = true;
        TheText.LoadMissionText(anytimeMissionScript);
        SkipBriefsClear = false;
    }
    CMessages::ReloadPreviousBriefArray();
    anytimeMissionScript[0] = '\0';
}

void CGenericGameStorage::DoGameSpecificStuffAfterSucessLoad()
{
    SkipBriefsClear = true;
    TheText.Load(false);
    SkipBriefsClear = false;
    CCollision::SortOutCollisionAfterLoad();
    CStreaming::LoadSceneCollision(TheCamera.GetPosition());
    CStreaming::LoadScene(TheCamera.GetPosition());
    CStreaming::LoadAllRequestedModels(false);
    CGame::TidyUpMemory(true, false);
    JustLoadedDontFadeInYet = true;
    StillToFadeOut = true;
    TheCamera.Fade(0.0f, 0);
    if (IsMissionSave)
        CWorld::Process();
    CTheScripts::Process();
    CTagManager::UpdateNumTagged();
    CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
    CPopCycle::Update();
    CStreaming::RemoveInappropriatePedModels();
    CGangWars::ClearSpecificZonesToTriggerGangWar();
    CGangWars::bTrainingMission = false;

    bool bSwitchOff = CGangWars::bGangWarsActive != true;
    CTheZones::FillZonesWithGangColours(bSwitchOff);
}

void CGenericGameStorage::DoGameSpecificStuffBeforeSave()
{
    CRopes::Shutdown();
    CPickups::RemovePickupObjects();
    CWorld::Players[0].pPed->m_nHealth = CWorld::Players[0].MaxHealth;
    CGangWars::EndGangWar(false);
    CStats::IncrementStat(TIMES_SAVED, 1.0f);
    CGameLogic::PassTime(360);
    CWorld::Players[CWorld::PlayerInFocus].TimeLastEaten = 0;
    FindPlayerPed(-1)->ResetSprintEnergy();
    FindPlayerPed(-1)->SetWantedLevel(0);
    CGame::TidyUpMemory(true, false);
}

void CGenericGameStorage::InitNewSettingsAfterLoad()
{
}

bool CGenericGameStorage::RestoreForStartLoad()
{
    return false;
}
