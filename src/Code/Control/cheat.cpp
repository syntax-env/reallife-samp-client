#include "cheat.h"
#include "commands.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/KeyGen.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/hud.h"
#include "../Renderer/weather.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../FrontEnd/WidgetList.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/WidgetListText.h"
#include "../Task/TaskJumpFall.h"
#include "../Renderer/PostEffects.h"
#include "../Core/ModelIndices.h"
#include "pickups.h"
#include "../Peds/population.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Core/Clock.h"
#include "../Clothes/clothes.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Bmx.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Core/Game.h"
#include "script.h"
#include "../Task/TaskTypes.h"
#include "../Peds/PedType.h"
#include "../Peds/copped.h"
#include "../Peds/PedIntelligence.h"
#include "../Event/Events.h"
#include "../Core/Pools.h"
#include "../Core/player.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Automobile.h"
#include "../Renderer/Streaming.h"
#include "../Peds/PlayerPed.h"
#include "../Maths/Maths.h"
#include "../Core/World.h"
#include <stddef.h>
#include <string.h>
#include "../Core/ModelIds.h"

bool8 CCheat::m_aCheatsActive[NUM_CHEATS];
bool8 CCheat::m_bHasPlayerCheated;
int CCheat::m_nLastScriptBypasstime;
char CCheat::m_CheatString[CHEAT_STRING_LENGTH];
bool CCheat::m_bShowMappings;

bool DoMissionCleanup;
CVehicle *pTestPlaneO;

bool IsCheatMenuOpen()
{
    return false;
}

const char *CCheat::CheatLabel[NUM_CHEATS] = {
    "WEAPON1",
    "WEAPON2",
    "WEAPON3",
    "WEAPON4",
    "TIMETRAVEL",
    "SCRIPTBYPASS",
    "SHOWMAPPINGS",
    "INVINCIBILITY",
    "SHOWTAPTOTARGET",
    "SHOWTARGETING",
    "MONEYARMOURHEALTH",
    "WANTEDLEVELUP",
    "WANTEDLEVELDOWN",
    "SUNNYWEATHER",
    "EXTRASUNNYWEATHER",
    "CLOUDYWEATHER",
    "RAINYWEATHER",
    "FOGGYWEATHER",
    "FASTWEATHER",
    "FASTTIME",
    "SLOWTIME",
    "MAYHEM",
    "EVERYBODYATTACKSPLAYER",
    "WEAPONSFORALL",
    "TANK",
    "STOCKCAR",
    "STOCKCAR2",
    "STOCKCAR3",
    "STOCKCAR4",
    "HEARSE",
    "LOVEFIST",
    "TRASHMASTER",
    "GOLFCART",
    "BLOWUPCARS",
    "ONLYRENDERWHEELS",
    "STRONGGRIP",
    "SUICIDE",
    "TRAFFICLIGHTS",
    "MADDRIVERS",
    "PINKCARS",
    "BLACKCARS",
    "BACKTOTHEFUTURE",
    "FLYINGFISH",
    "FAT",
    "MUSCLE",
    "THEGAMBLER",
    "SKINNY",
    "ELVISLIVES",
    "VILLAGEPEOPLE",
    "BEACHPARTY",
    "GANGS",
    "GANGLAND",
    "NINJA",
    "LOVECONQUERSALL",
    "ALLCARSARESHIT",
    "ALLCARSAREGREAT",
    "FLYINGCARS",
    "CJPHONEHOME",
    "FLYBOY",
    "VORTEX",
    "VEHICLEOFDEATH",
    "NITRO",
    "SUPERPOWERCAR",
    "MIDNIGHT",
    "DUSK",
    "STORM",
    "SANDSTORM",
    "PREDATOR",
    "HIGHJUMP",
    "BULLETPROOF",
    "SCUBA",
    "PARACHUTE",
    "JETPACK",
    "NOTWANTED",
    "WANTED",
    "SUPERPUNCH",
    "NOFOOD",
    "RIOT",
    "FUNHOUSE",
    "ADRENALINE",
    "AMMO",
    "DRIVEBY",
    "WASTELAND",
    "COUNTRYSIDEINVASION",
    "RECRUITME",
    "RECRUITME_AK47",
    "RECRUITME_ROCKET",
    "RESPECT",
    "SEXAPPEAL",
    "STAMINA",
    "WEAPONSKILLS",
    "VEHICLESKILLS",
    "APACHE",
    "QUAD",
    "TANKER",
    "DOZER",
    "STUNTPLANE",
    "MONSTERTRUCK",
    "PIMP",
    "TAXINITRO",
    "SLOT_MELEE",
    " SLOT_HANDGUN",
    " SLOT_SMG",
    " SLOT_SHOTGUN",
    " SLOT_ASSAULT_RIFLES",
    " SLOT_LONG_RIFLES",
    " SLOT_THROWN",
    " SLOT_HEAVY_ARTILLERY",
    " SLOT_EQUIPMENT",
    " SLOT_OTHER",
    " XBOX_HELPER",
};

CheatFunction CCheat::m_aCheatFunctions[NUM_CHEATS] = {
    CCheat::WeaponCheat1,
    CCheat::WeaponCheat2,
    CCheat::WeaponCheat3,
    CCheat::WeaponCheat4,
    CCheat::TimeTravelCheat,
    CCheat::ScriptBypassCheat,
    CCheat::ShowMappingsCheat,
    CCheat::TogglePlayerInvincibility,
    CCheat::ToggleShowTapToTarget,
    CCheat::ToggleShowTargeting,
    CCheat::MoneyArmourHealthCheat,
    CCheat::WantedLevelUpCheat,
    CCheat::WantedLevelDownCheat,
    CCheat::SunnyWeatherCheat,
    CCheat::ExtraSunnyWeatherCheat,
    CCheat::CloudyWeatherCheat,
    CCheat::RainyWeatherCheat,
    CCheat::FoggyWeatherCheat,
    NULL,
    CCheat::FastTimeCheat,
    CCheat::SlowTimeCheat,
    CCheat::MayhemCheat,
    CCheat::EverybodyAttacksPlayerCheat,
    NULL,
    CCheat::TankCheat,
    CCheat::StockCarCheat,
    CCheat::StockCar2Cheat,
    CCheat::StockCar3Cheat,
    CCheat::StockCar4Cheat,
    CCheat::HearseCheat,
    CCheat::LovefistCheat,
    CCheat::TrashmasterCheat,
    CCheat::GolfcartCheat,
    CCheat::BlowUpCarsCheat,
    NULL,
    NULL,
    CCheat::SuicideCheat,
    NULL,
    NULL,
    CCheat::PinkCarsCheat,
    CCheat::BlackCarsCheat,
    NULL,
    NULL,
    CCheat::FatCheat,
    CCheat::MuscleCheat,
    CCheat::TheGamblerCheat,
    CCheat::SkinnyCheat,
    CCheat::ElvisLivesCheat,
    CCheat::VillagePeopleCheat,
    CCheat::BeachPartyCheat,
    CCheat::GangsCheat,
    CCheat::GangLandCheat,
    CCheat::NinjaCheat,
    CCheat::LoveConquersAllCheat,
    CCheat::AllCarsAreShitCheat,
    CCheat::AllCarsAreGreatCheat,
    NULL,
    NULL,
    CCheat::FlyboyCheat,
    CCheat::VortexCheat,
    NULL,
    NULL,
    NULL,
    CCheat::MidnightCheat,
    CCheat::DuskCheat,
    CCheat::StormCheat,
    CCheat::SandstormCheat,
    CCheat::PredatorCheat,
    NULL,
    NULL,
    NULL,
    CCheat::ParachuteCheat,
    CCheat::JetpackCheat,
    CCheat::NotWantedCheat,
    CCheat::WantedCheat,
    NULL,
    NULL,
    CCheat::RiotCheat,
    CCheat::FunhouseCheat,
    CCheat::AdrenalineCheat,
    NULL,
    CCheat::DrivebyCheat,
    NULL,
    CCheat::CountrysideInvasionCheat,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    CCheat::StaminaCheat,
    CCheat::WeaponSkillsCheat,
    CCheat::VehicleSkillsCheat,
    CCheat::ApacheCheat,
    CCheat::QuadCheat,
    CCheat::TankerCheat,
    CCheat::DozerCheat,
    CCheat::StuntPlaneCheat,
    CCheat::MonsterTruckCheat,
    NULL,
    NULL,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::WeaponSlotCheat,
    CCheat::xboxHelperCheat,
};

// CKeyGen::GetKey of each cheat's code reversed (AddToCheatString keeps the typed keys newest first), computed at
// compile time from the codes in m_aCheatStrings below; 0 where a cheat has no code. From the 38th entry on,
// m_aCheatStrings is one entry behind this table (it has an extra "THEGAMBLER", which no hash matches).
static constexpr uint32 CheatHash(const char *code)
{
    uint32 len = 0;
    while (code[len])
    {
        len++;
    }

    // the CRC of KeyGen.cpp's keyTable, bit by bit: no table is constexpr
    uint32 crc = 0xffffffff;
    while (len-- > 0)
    {
        crc ^= (uint8)code[len];
        for (int32 bit = 0; bit < 8; bit++)
        {
            crc = (crc & 1) ? (crc >> 1) ^ 0xedb88320 : crc >> 1;
        }
    }
    return crc;
}

uint32 CCheat::m_aCheatHashKeys[NUM_CHEATS] = {
    CheatHash("THUGSARMOURY"),
    CheatHash("PROFESSIONALSKIT"),
    CheatHash("NUTTERSTOYS"),
    CheatHash("INEEDSOMEHELP"),
    CheatHash("TURNUPTHEHEAT"),
    CheatHash("TURNDOWNTHEHEAT"),
    CheatHash("PLEASANTLYWARM"),
    CheatHash("TOODAMNHOT"),
    CheatHash("DULLDULLDAY"),
    CheatHash("STAYINANDWATCHTV"),
    CheatHash("CANTSEEWHEREIMGOING"),
    CheatHash("TIMEJUSTFLIESBY"),
    CheatHash("SPEEDITUP"),
    CheatHash("SLOWITDOWN"),
    CheatHash("ROUGHNEIGHBOURHOOD"),
    CheatHash("STOPPICKINGONME"),
    CheatHash("SURROUNDEDBYNUTTERS"),
    CheatHash("TIMETOKICKASS"),
    CheatHash("OLDSPEEDDEMON"),
    0,
    CheatHash("NOTFORPUBLICROADS"),
    CheatHash("JUSTTRYANDSTOPME"),
    CheatHash("WHERESTHEFUNERAL"),
    CheatHash("CELEBRITYSTATUS"),
    CheatHash("TRUEGRIME"),
    CheatHash("18HOLES"),
    CheatHash("ALLCARSGOBOOM"),
    CheatHash("WHEELSONLYPLEASE"),
    CheatHash("STICKLIKEGLUE"),
    CheatHash("GOODBYECRUELWORLD"),
    CheatHash("DONTTRYANDSTOPME"),
    CheatHash("ALLDRIVERSARECRIMINALS"),
    CheatHash("PINKISTHENEWCOOL"),
    CheatHash("SOLONGASITSBLACK"),
    0,
    CheatHash("FLYINGFISH"),
    CheatHash("WHOATEALLTHEPIES"),
    CheatHash("BUFFMEUP"),
    CheatHash("LEANANDMEAN"),
    CheatHash("BLUESUEDESHOES"),
    CheatHash("ATTACKOFTHEVILLAGEPEOPLE"),
    CheatHash("LIFESABEACH"),
    CheatHash("ONLYHOMIESALLOWED"),
    CheatHash("BETTERSTAYINDOORS"),
    CheatHash("NINJATOWN"),
    CheatHash("LOVECONQUERSALL"),
    CheatHash("EVERYONEISPOOR"),
    CheatHash("EVERYONEISRICH"),
    CheatHash("CHITTYCHITTYBANGBANG"),
    CheatHash("CJPHONEHOME"),
    CheatHash("JUMPJET"),
    CheatHash("IWANTTOHOVER"),
    CheatHash("TOUCHMYCARYOUDIE"),
    CheatHash("SPEEDFREAK"),
    CheatHash("BUBBLECARS"),
    CheatHash("NIGHTPROWLER"),
    CheatHash("DONTBRINGONTHENIGHT"),
    CheatHash("SCOTTISHSUMMER"),
    CheatHash("SANDINMYEARS"),
    0,
    CheatHash("KANGAROO"),
    CheatHash("NOONECANHURTME"),
    CheatHash("MANFROMATLANTIS"),
    CheatHash("LETSGOBASEJUMPING"),
    CheatHash("ROCKETMAN"),
    CheatHash("IDOASIPLEASE"),
    CheatHash("BRINGITON"),
    CheatHash("STINGLIKEABEE"),
    CheatHash("IAMNEVERHUNGRY"),
    CheatHash("STATEOFEMERGENCY"),
    CheatHash("CRAZYTOWN"),
    CheatHash("TAKEACHILLPILL"),
    CheatHash("FULLCLIP"),
    CheatHash("IWANNADRIVEBY"),
    CheatHash("GHOSTTOWN"),
    CheatHash("HICKSVILLE"),
    CheatHash("WANNABEINMYGANG"),
    CheatHash("NOONECANSTOPUS"),
    CheatHash("ROCKETMAYHEM"),
    CheatHash("WORSHIPME"),
    CheatHash("HELLOLADIES"),
    CheatHash("ICANGOALLNIGHT"),
    CheatHash("PROFESSIONALKILLER"),
    CheatHash("NATURALTALENT"),
    CheatHash("OHDUDE"),
    CheatHash("FOURWHEELFUN"),
    CheatHash("HITTHEROADJACK"),
    CheatHash("ITSALLBULL"),
    CheatHash("FLYINGTOSTUNT"),
    CheatHash("MONSTERMASH"),
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
};

const char *CCheat::m_aCheatStrings[NUM_CHEATS] = {
    "THUGSARMOURY",
    "PROFESSIONALSKIT",
    "NUTTERSTOYS",
    "INEEDSOMEHELP",
    "TURNUPTHEHEAT",
    "TURNDOWNTHEHEAT",
    "PLEASANTLYWARM",
    "TOODAMNHOT",
    "DULLDULLDAY",
    "STAYINANDWATCHTV",
    "CANTSEEWHEREIMGOING",
    "TIMEJUSTFLIESBY",
    "SPEEDITUP",
    "SLOWITDOWN",
    "ROUGHNEIGHBOURHOOD",
    "STOPPICKINGONME",
    "SURROUNDEDBYNUTTERS",
    "TIMETOKICKASS",
    "OLDSPEEDDEMON",
    "",
    "NOTFORPUBLICROADS",
    "JUSTTRYANDSTOPME",
    "WHERESTHEFUNERAL",
    "CELEBRITYSTATUS",
    "TRUEGRIME",
    "18HOLES",
    "ALLCARSGOBOOM",
    "WHEELSONLYPLEASE",
    "STICKLIKEGLUE",
    "GOODBYECRUELWORLD",
    "DONTTRYANDSTOPME",
    "ALLDRIVERSARECRIMINALS",
    "PINKISTHENEWCOOL",
    "SOLONGASITSBLACK",
    "",
    "FLYINGFISH",
    "WHOATEALLTHEPIES",
    "BUFFMEUP",
    "THEGAMBLER",
    "LEANANDMEAN",
    "BLUESUEDESHOES",
    "ATTACKOFTHEVILLAGEPEOPLE",
    "LIFESABEACH",
    "ONLYHOMIESALLOWED",
    "BETTERSTAYINDOORS",
    "NINJATOWN",
    "LOVECONQUERSALL",
    "EVERYONEISPOOR",
    "EVERYONEISRICH",
    "CHITTYCHITTYBANGBANG",
    "CJPHONEHOME",
    "JUMPJET",
    "IWANTTOHOVER",
    "TOUCHMYCARYOUDIE",
    "SPEEDFREAK",
    "BUBBLECARS",
    "NIGHTPROWLER",
    "DONTBRINGONTHENIGHT",
    "SCOTTISHSUMMER",
    "SANDINMYEARS",
    "",
    "KANGAROO",
    "NOONECANHURTME",
    "MANFROMATLANTIS",
    "LETSGOBASEJUMPING",
    "ROCKETMAN",
    "IDOASIPLEASE",
    "BRINGITON",
    "STINGLIKEABEE",
    "IAMNEVERHUNGRY",
    "STATEOFEMERGENCY",
    "CRAZYTOWN",
    "TAKEACHILLPILL",
    "FULLCLIP",
    "IWANNADRIVEBY",
    "GHOSTTOWN",
    "HICKSVILLE",
    "WANNABEINMYGANG",
    "NOONECANSTOPUS",
    "ROCKETMAYHEM",
    "WORSHIPME",
    "HELLOLADIES",
    "ICANGOALLNIGHT",
    "PROFESSIONALKILLER",
    "NATURALTALENT",
    "OHDUDE",
    "FOURWHEELFUN",
    "HITTHEROADJACK",
    "ITSALLBULL",
    "FLYINGTOSTUNT",
    "MONSTERMASH",
    "",
    "",
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
};

static int nWeaponSlot = -1;

int CCheat::FindCheatIndex(const char *label)
{
    for (int i = 0; i < NUM_CHEATS; i++)
    {
        if (strcmp(label, CheatLabel[i]) == 0)
        {
            return i;
        }
    }

    return -1;
}

void CCheat::DoCheats()
{
    int32 i;

    for (i = 0; i < 256; i++)
    {
        if (CPad::GetPad(0)->GetKeyJustDown(i))
        {
            AddToCheatString(i);
        }
    }
}

void CCheat::ResetCheats()
{
    for (int32 i = 0; i < NUM_CHEATS; i++)
    {
        m_aCheatsActive[i] = false;
    }

    CWeather::ReleaseWeather();

    CTimer::SetTimeScale(1.0f);
    m_CheatString[0] = 0;
    m_bHasPlayerCheated = false;
}

void DebugHelpSystem(const char *pszcmd, const char *pszString, int nFlags)
{
    int nCurrCommand = 0;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_TOUCH"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_HID"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_CLASSIC"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_CLASSIC;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ADAPTED"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ADAPTED;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_HID_JOYPAD"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_JOYPAD;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_HID_KEYBOARD"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_KEYBOARD;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ANALOG"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ANALOG;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_DIGITAL"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_DIGITAL;
    if (!strcasecmp(pszcmd, "PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_FLICK"))
        nCurrCommand = COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_FLICK;

    switch (nCurrCommand)
    {
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH:
        if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID:
        if (CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD && CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_CLASSIC:
        if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
            MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_CLASSIC)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ADAPTED:
        if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
            MobileSettings::Get(MS_TouchLayout) != MobileSettings::TL_ADAPTED)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_JOYPAD:
        if (CHID::GetInputType() != HID_INPUT_TYPE_JOYPAD)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_HID_KEYBOARD:
        if (CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_ANALOG:
        if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
            MobileSettings::Get(MS_SteerType) != MobileSettings::SM_ANALOG)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_DIGITAL:
        if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
            MobileSettings::Get(MS_SteerType) != MobileSettings::SM_DIGITAL)
            return;
        break;
    case COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_TOUCH_FLICK:
        if (CHID::GetInputType() != HID_INPUT_TYPE_TOUCH ||
            MobileSettings::Get(MS_SteerType) != MobileSettings::SM_FLICK)
            return;
        break;
    }

    CHud::SetHelpMessage(pszString, TheText.Get(pszString), false, true, false, nFlags);
    CMessages::AddToPreviousBriefArray(pszString, TheText.Get(pszString), -1, -1, -1, -1, -1, -1, NULL);
}

void CCheat::AddToCheatString(char NewChar)
{
    int32 i, j;
    uint32 len, hashKey;
    char testStr[CHEAT_STRING_LENGTH];

    if (CCutsceneMgr::IsCutsceneRunning())
    {
        return;
    }

    for (i = CHEAT_STRING_LENGTH - 2; i >= 0; i--)
    {
        m_CheatString[i + 1] = m_CheatString[i];
    }

    m_CheatString[0] = NewChar;
    m_CheatString[CHEAT_STRING_LENGTH - 1] = 0;

    len = strlen(m_CheatString);

    if (len > CHEAT_MIN_TESTED_LENGTH)
    {
        for (j = len; j > CHEAT_MIN_TESTED_LENGTH; j--)
        {
            strncpy(testStr, m_CheatString, j);
            testStr[j] = 0;

            hashKey = CKeyGen::GetKey(testStr);

            for (i = 0; i < NUM_CHEATS; i++)
            {
                if (m_aCheatHashKeys[i] == hashKey)
                {
                    if (m_aCheatsActive[i])
                    {
                        CHud::SetHelpMessage("CHEAT8", TheText.Get("CHEAT8"), true, false, false, 0);
                    }
                    else
                    {
                        static bool bDisplayedCheatWarning = false;

                        CHud::SetHelpMessage("CHEAT1", TheText.Get("CHEAT1"), true, false, false, 0);

                        if (!bDisplayedCheatWarning)
                        {
                            CHud::SetHelpMessage("YOUCHTD", TheText.Get("YOUCHTD"), true, false, false, 0);
                            bDisplayedCheatWarning = true;
                        }
                    }

                    // the times cheated stat
                    CStats::IncrementStat(TIMES_CHEATED, 1.0f);

                    m_bHasPlayerCheated = true;
                    ActivateCheat(i);

                    m_CheatString[0] = 0;
                    return;
                }
            }

            testStr[j - 1] = 0;
        }
    }
}

void CCheat::WeaponCheat1()
{
    CStreaming::RequestModel(MODEL_BRASSKNUCKLE, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_BAT, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_MOLOTOV, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_COLT45, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_CHROMEGUN, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_MICRO_UZI, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_AK47, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_CUNTGUN, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_ROCKETLA, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SPRAYCAN, STRFLAG_DONTDELETE);

    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_BRASSKNUCKLE, 1, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_BASEBALLBAT, 1, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MOLOTOV, 10, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_PISTOL, 100, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SHOTGUN, 50, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MICRO_UZI, 150, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_AK47, 120, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_COUNTRYRIFLE, 25, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER, 200, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SPRAYCAN, 200, true);

    if (FindPlayerPed(1))
    {
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_BRASSKNUCKLE, 1, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_BASEBALLBAT, 1, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_MOLOTOV, 10, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_PISTOL, 100, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SHOTGUN, 50, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_MICRO_UZI, 150, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_AK47, 120, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_COUNTRYRIFLE, 25, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER, 200, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SPRAYCAN, 200, true);
    }

    // original bug: MODEL_COLT45 is requested above but never made deletable again
    CStreaming::SetModelIsDeletable(MODEL_BRASSKNUCKLE);
    CStreaming::SetModelIsDeletable(MODEL_MICRO_UZI);
    CStreaming::SetModelIsDeletable(MODEL_BAT);
    CStreaming::SetModelIsDeletable(MODEL_MOLOTOV);
    CStreaming::SetModelIsDeletable(MODEL_CHROMEGUN);
    CStreaming::SetModelIsDeletable(MODEL_AK47);
    CStreaming::SetModelIsDeletable(MODEL_CUNTGUN);
    CStreaming::SetModelIsDeletable(MODEL_ROCKETLA);
    CStreaming::SetModelIsDeletable(MODEL_SPRAYCAN);
}

void CCheat::WeaponCheat2()
{
    CStreaming::RequestModel(MODEL_KNIFECUR, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_GRENADE, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_DESERT_EAGLE, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SAWNOFF, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_TEC9, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_M4, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SNIPER, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_FLAME, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_FIRE_EX, STRFLAG_DONTDELETE);

    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_KNIFE, 0, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_GRENADE, 10, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_DESERT_EAGLE, 40, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SAWNOFF_SHOTGUN, 40, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_TEC9, 150, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_M4, 150, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SNIPERRIFLE, 21, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_FLAMETHROWER, 500, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_EXTINGUISHER, 200, true);

    if (FindPlayerPed(1))
    {
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_KNIFE, 0, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_GRENADE, 10, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_DESERT_EAGLE, 40, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SAWNOFF_SHOTGUN, 40, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_TEC9, 150, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_M4, 150, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SNIPERRIFLE, 21, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_FLAMETHROWER, 500, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_EXTINGUISHER, 200, true);
    }

    CStreaming::SetModelIsDeletable(MODEL_KNIFECUR);
    CStreaming::SetModelIsDeletable(MODEL_GRENADE);
    CStreaming::SetModelIsDeletable(MODEL_DESERT_EAGLE);
    CStreaming::SetModelIsDeletable(MODEL_SAWNOFF);
    CStreaming::SetModelIsDeletable(MODEL_TEC9);
    CStreaming::SetModelIsDeletable(MODEL_M4);
    CStreaming::SetModelIsDeletable(MODEL_SNIPER);
    CStreaming::SetModelIsDeletable(MODEL_FLAME);
    CStreaming::SetModelIsDeletable(MODEL_FIRE_EX);
}

void CCheat::WeaponCheat3()
{
    CStreaming::RequestModel(MODEL_CHNSAW, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SILENCED, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SHOTGSPA, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_MP5LNG, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_M4, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_HEATSEEK, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_SATCHEL, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);

    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_CHAINSAW, 0, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_REMOTE_SATCHEL_CHARGE, 5, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_PISTOL_SILENCED, 40, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SPAS12_SHOTGUN, 30, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MP5, 100, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_M4, 150, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER_HS, 200, true);

    if (FindPlayerPed(1))
    {
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_CHAINSAW, 0, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_REMOTE_SATCHEL_CHARGE, 5, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_PISTOL_SILENCED, 40, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_SPAS12_SHOTGUN, 30, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_MP5, 100, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_M4, 150, true);
        FindPlayerPed(1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER_HS, 200, true);
    }

    CStreaming::SetModelIsDeletable(MODEL_CHNSAW);
    CStreaming::SetModelIsDeletable(MODEL_SILENCED);
    CStreaming::SetModelIsDeletable(MODEL_SHOTGSPA);
    CStreaming::SetModelIsDeletable(MODEL_MP5LNG);
    CStreaming::SetModelIsDeletable(MODEL_M4);
    CStreaming::SetModelIsDeletable(MODEL_HEATSEEK);
    CStreaming::SetModelIsDeletable(MODEL_SATCHEL);
    CStreaming::SetModelIsDeletable(MODEL_BOMB);
}

void CCheat::WeaponCheat4()
{
    static bool bNVGoggles = false;

    CStreaming::RequestModel(bNVGoggles ? MODEL_NVGOGGLES : MODEL_IRGOGGLES, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_MINIGUN, STRFLAG_DONTDELETE);
    CStreaming::RequestModel(MODEL_GUN_DILDO2, STRFLAG_DONTDELETE);

    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed(-1)->GiveWeapon(bNVGoggles ? WEAPONTYPE_NIGHTVISION : WEAPONTYPE_INFRARED, 1, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MINIGUN, 500, true);
    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_DILDO2, 0, true);

    bNVGoggles = !bNVGoggles;
}

void CCheat::TogglePlayerInvincibility()
{
    FindPlayerPed(-1)->bDebugPlayerInvincible = !FindPlayerPed(-1)->bDebugPlayerInvincible;
}

void CCheat::ToggleShowTapToTarget()
{
    FindPlayerPed(-1)->bDebugTapToTarget = !FindPlayerPed(-1)->bDebugTapToTarget;
}

void CCheat::ToggleShowTargeting()
{
    FindPlayerPed(-1)->bDebugTargetting = !FindPlayerPed(-1)->bDebugTargetting;
}

void CCheat::HealthCheat()
{
    FindPlayerPed(-1)->m_nHealth = CWorld::Players[0].MaxHealth;

    if (FindPlayerVehicle(-1, false))
    {
        FindPlayerVehicle(-1, false)->m_nHealth = 1000.0f;

        if (FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
            FindPlayerVehicle(-1, false)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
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
        }
    }
}

void CCheat::MoneyArmourHealthCheat()
{
    CWorld::Players[CWorld::PlayerInFocus].Score += 250000;
    FindPlayerPed(-1)->m_nArmour = CWorld::Players[0].MaxArmour;
    HealthCheat();
}

void CCheat::WantedLevelUpCheat()
{
    FindPlayerPed(-1)->CheatWantedLevel(MIN(FindPlayerPed(-1)->GetWantedLevel() + 2, WANTED_LEVEL6));
}

void CCheat::WantedLevelDownCheat()
{
    FindPlayerPed(-1)->CheatWantedLevel(WANTED_CLEAN);
}

void CCheat::SunnyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_SUNNY_LA);
}

void CCheat::ExtraSunnyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_EXTRASUNNY_LA);
}

void CCheat::CloudyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_CLOUDY_LA);
}

void CCheat::RainyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_RAINY_COUNTRYSIDE);
}

void CCheat::FoggyWeatherCheat()
{
    CWeather::ForceWeatherNow(WEATHER_FOGGY_SF);
}

void CCheat::FastTimeCheat()
{
    if (CTimer::GetTimeScale() < 4.0f)
    {
        CTimer::SetTimeScale(CTimer::GetTimeScale() * 2.0f);
    }
}

void CCheat::SlowTimeCheat()
{
    if (CTimer::GetTimeScale() > 0.25f)
    {
        CTimer::SetTimeScale(CTimer::GetTimeScale() * 0.5f);
    }
}

void CCheat::MayhemCheat()
{
    m_aCheatsActive[MAYHEM_CHEAT] = !m_aCheatsActive[MAYHEM_CHEAT];

    if (m_aCheatsActive[MAYHEM_CHEAT])
    {
        // 0xfffff: the flags (1 << type) of PEDTYPE_PLAYER1..PEDTYPE_FIRE, so the criminals, bums and prostitutes
        // this loop covers don't hate each other as a type, only through the per-ped loop below
        int i;
        for (i = PEDTYPE_CIVMALE; i <= PEDTYPE_PROSTITUTE; i++)
        {
            CPedType::SetPedTypeAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE, i, 0xfffff);
        }

        CPedPool &pool = CPools::GetPedPool();
        CPed *pPed;

        i = pool.GetSize();
        while (i--)
        {
            pPed = pool.GetSlot(i);
            if (pPed && !pPed->IsPlayer())
            {
                int k;
                for (k = PEDTYPE_CIVMALE; k <= PEDTYPE_PROSTITUTE; k++)
                {
                    pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE, CPedType::GetPedFlag(k));
                }

                CPed *pClosest = pPed->GetPedIntelligence()->GetClosestPedInRange();
                if (pClosest)
                {
                    CEventAcquaintancePedHate eventHate(pClosest);
                    eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                    pPed->GetPedIntelligence()->AddEvent(eventHate, false);
                }
            }
        }
    }
}

void CCheat::EverybodyAttacksPlayerCheat()
{
    m_aCheatsActive[EVERYBODYATTACKSPLAYER_CHEAT] = !m_aCheatsActive[EVERYBODYATTACKSPLAYER_CHEAT];

    if (m_aCheatsActive[EVERYBODYATTACKSPLAYER_CHEAT])
    {
        CPedPool &pool = CPools::GetPedPool();
        CPed *pPed;

        int i = pool.GetSize();
        while (i--)
        {
            pPed = pool.GetSlot(i);
            if (pPed && !pPed->IsPlayer())
            {
                pPed->m_acquaintances.SetAsAcquaintance(ACQUAINTANCE_TYPE_PED_HATE,
                                                        CPedType::GetPedFlag(PEDTYPE_PLAYER1));

                CEventAcquaintancePedHate event(FindPlayerPed(-1));
                event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
        }
    }
}

CVehicle *CCheat::VehicleCheat(int32 modelId)
{
    CVehicle *pNewVehicle = NULL;

    if (FindPlayerPed(-1)->GetAreaCode() != AREA_MAIN_MAP)
    {
        return NULL;
    }

    if (CPools::GetVehiclePool().GetNoOfUsedSpaces() > 50)
    {
        return NULL;
    }

    uint32 flags = CStreaming::GetModelFlags(modelId);
    CStreaming::RequestModel(modelId, STRFLAG_DONTDELETE);
    CStreaming::LoadAllRequestedModels(false);

    if (CStreaming::HasModelLoaded(modelId))
    {
        if (!(flags & STRFLAG_DONTDELETE))
        {
            CStreaming::SetModelIsDeletable(modelId);
            CStreaming::SetModelTxdIsDeletable(modelId);
        }

        switch (((CVehicleModelInfo *)CModelInfo::GetModelInfo(modelId))->GetVehicleClass())
        {
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new CMonsterTruck(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new CQuadBike(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new CBike(modelId, RANDOM_VEHICLE);
            ((CBike *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new CBmx(modelId, RANDOM_VEHICLE);
            ((CBmx *)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new CTrailer(modelId, RANDOM_VEHICLE);
            break;
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new CBoat(modelId, RANDOM_VEHICLE);
            break;
        default:
            pNewVehicle = new CAutomobile(modelId, RANDOM_VEHICLE, true);
            break;
        }

        if (pNewVehicle)
        {
            float vehicleRadius = CModelInfo::GetColModel(pNewVehicle->GetModelIndex()).GetBoundRadius();

            CVector vecSpawnPos = FindPlayerPed(-1)->GetPosition();
            vecSpawnPos += FindPlayerPed(-1)->GetMatrix().GetForward() * (vehicleRadius + 2.0f);

            pNewVehicle->SetPosition(vecSpawnPos);
            pNewVehicle->SetOrientation(0.0f, 0.0f, FindPlayerPed(-1)->m_fCurrentHeading + HALFPI);
            pNewVehicle->SetStatus(STATUS_ABANDONED);
            pNewVehicle->SetCarDoorLocks(CARLOCK_UNLOCKED);

            CWorld::Add(pNewVehicle);

            CTheScripts::ClearSpaceForMissionEntity(vecSpawnPos, pNewVehicle);

            if (pNewVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
            {
                if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    ((CBike *)pNewVehicle)->PlaceOnRoadProperly();
                }
                else
                {
                    ((CAutomobile *)pNewVehicle)->PlaceOnRoadProperly();
                }
            }
        }
    }

    return pNewVehicle;
}

void CCheat::TimeTravelCheat()
{
    CClock::SetGameClock(CClock::ms_nGameClockHours + 4, CClock::ms_nGameClockMinutes, CClock::ms_nGameClockDays);
}

void CCheat::ScriptBypassCheat()
{
    m_nLastScriptBypasstime = CTimer::GetTimeInMilliseconds();
}

void CCheat::ShowMappingsCheat()
{
    m_bShowMappings = !m_bShowMappings;
}

void CCheat::TankCheat()
{
    VehicleCheat(MODEL_RHINO);
}

void CCheat::StockCarCheat()
{
    VehicleCheat(MODEL_BLOODRA);
}

void CCheat::StockCar2Cheat()
{
    VehicleCheat(MODEL_RNCHLURE);
}

void CCheat::StockCar3Cheat()
{
    VehicleCheat(MODEL_HOTRINA);
}

void CCheat::StockCar4Cheat()
{
    VehicleCheat(MODEL_HOTRINB);
}

void CCheat::HearseCheat()
{
    VehicleCheat(MODEL_ROMERO);
}

void CCheat::LovefistCheat()
{
    VehicleCheat(MODEL_STRETCH);
}

void CCheat::TrashmasterCheat()
{
    VehicleCheat(MODEL_TRASH);
}

void CCheat::GolfcartCheat()
{
    VehicleCheat(MODEL_CADDY);
}

void CCheat::BlowUpCarsCheat()
{
    Int32 i;

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;

    i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);
        if (pVehicle)
        {
            pVehicle->BlowUpCar(NULL, false);
        }
    }
}

void CCheat::SuicideCheat()
{
    CPedDamageResponseCalculator damageResponseCalculator(NULL, 1000.0f, WEAPONTYPE_UNARMED, PED_SPHERE_CHEST, false);
    CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_UNARMED, PED_SPHERE_CHEST, 0, false, false);

    if (event.AffectsPed(FindPlayerPed(-1)))
    {
        damageResponseCalculator.ComputeDamageResponse(FindPlayerPed(-1), event.GetDamageResponseData(), true);
    }
    else
    {
        event.GetDamageResponseData().SetDamageCalculated();
    }

    FindPlayerPed(-1)->GetPedIntelligence()->AddEvent(event, false);
}

void CCheat::PinkCarsCheat()
{
    m_aCheatsActive[PINKCARS_CHEAT] = !m_aCheatsActive[PINKCARS_CHEAT];
    if (m_aCheatsActive[PINKCARS_CHEAT])
    {
        m_aCheatsActive[BLACKCARS_CHEAT] = false;
    }
}

void CCheat::BlackCarsCheat()
{
    m_aCheatsActive[BLACKCARS_CHEAT] = !m_aCheatsActive[BLACKCARS_CHEAT];
    if (m_aCheatsActive[BLACKCARS_CHEAT])
    {
        m_aCheatsActive[PINKCARS_CHEAT] = false;
    }
}

void CCheat::FatCheat()
{
    CStats::SetStatValue(FAT, 1000.0f);
    if (FindPlayerPed(-1)->GetPedState() != PED_DRIVING)
    {
        CClothes::RebuildPlayer(FindPlayerPed(-1), false);
    }
}

void CCheat::MuscleCheat()
{
    CStats::SetStatValue(BODY_MUSCLE, 1000.0f);
    if (FindPlayerPed(-1)->GetPedState() != PED_DRIVING)
    {
        CClothes::RebuildPlayer(FindPlayerPed(-1), false);
    }
}

void CCheat::TheGamblerCheat()
{
    CStats::SetStatValue(GAMBLING, 1000.0f);
}

void CCheat::SkinnyCheat()
{
    CStats::SetStatValue(FAT, 0.0f);
    CStats::SetStatValue(BODY_MUSCLE, 0.0f);

    if (FindPlayerPed(-1)->GetPedState() != PED_DRIVING)
    {
        CClothes::RebuildPlayer(FindPlayerPed(-1), false);
    }
}

void CCheat::ElvisLivesCheat()
{
    m_aCheatsActive[ELVISLIVES_CHEAT] = !m_aCheatsActive[ELVISLIVES_CHEAT];

    if (m_aCheatsActive[ELVISLIVES_CHEAT])
    {
        Int32 Array[8] = {MODEL_VHMYELV, MODEL_VBMYELV, MODEL_VIMYELV, -2, -2, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }
}

void CCheat::VillagePeopleCheat()
{
    m_aCheatsActive[VILLAGEPEOPLE_CHEAT] = !m_aCheatsActive[VILLAGEPEOPLE_CHEAT];

    if (m_aCheatsActive[VILLAGEPEOPLE_CHEAT])
    {
        Int32 Array[8] = {MODEL_WMYCON, MODEL_CWMYFR, MODEL_ARMY, MODEL_LAPDM1, MODEL_BIKERB, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        EverybodyAttacksPlayerCheat();

        m_aCheatsActive[WEAPONSFORALL_CHEAT] = true;
    }
    else
    {
        m_aCheatsActive[WEAPONSFORALL_CHEAT] = false;
        EverybodyAttacksPlayerCheat();
    }
}

void CCheat::BeachPartyCheat()
{
    m_aCheatsActive[BEACHPARTY_CHEAT] = !m_aCheatsActive[BEACHPARTY_CHEAT];

    if (m_aCheatsActive[BEACHPARTY_CHEAT])
    {
        Int32 Array[8] = {MODEL_BMYBE, MODEL_HMYBE, MODEL_WFYBE, MODEL_BFYBE, MODEL_HFYBE, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("torso", NULL, CLOTHES_TEX_SHIRT);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("shortskhaki", "shorts",
                                                                           CLOTHES_TEX_TROUSERS);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("flipflop", "flipflop", CLOTHES_TEX_SHOES);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("glasses04dark", "glasses04",
                                                                           CLOTHES_TEX_GLASSES);

        if (FindPlayerPed(-1)->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(-1), false);
        }

        ExtraSunnyWeatherCheat();

        ClearVehiclePopulationCheats(BEACHPARTY_CHEAT);

        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::GangsCheat()
{
    m_aCheatsActive[GANGS_CHEAT] = !m_aCheatsActive[GANGS_CHEAT];

    if (m_aCheatsActive[GANGS_CHEAT])
    {
        Int32 Array[8] = {MODEL_BALLAS1, MODEL_BALLAS2, MODEL_BALLAS3, MODEL_FAM1,
                          MODEL_FAM2,    MODEL_LSV1,    MODEL_LSV2,    MODEL_LSV3};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }
}

void CCheat::GangLandCheat()
{
    m_aCheatsActive[GANGLAND_CHEAT] = !m_aCheatsActive[GANGLAND_CHEAT];
    CPopulation::m_bOnlyCreateRandomGangMembers = m_aCheatsActive[GANGLAND_CHEAT];
}

void CCheat::NinjaCheat()
{
    m_aCheatsActive[NINJA_CHEAT] = !m_aCheatsActive[NINJA_CHEAT];

    if (m_aCheatsActive[NINJA_CHEAT])
    {
        Int32 Array[8] = {MODEL_TRIADA, MODEL_TRIADB, MODEL_TRIBOSS, -2, -2, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        ClearVehiclePopulationCheats(NINJA_CHEAT);

        CStreaming::ReclassifyLoadedCars();

        if (!m_aCheatsActive[BLACKCARS_CHEAT])
        {
            BlackCarsCheat();
        }

        CStreaming::RequestModel(MODEL_KATANA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);

        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_KATANA, 0, true);
        FindPlayerPed(-1)->SetCurrentWeapon(WEAPONTYPE_KATANA);
    }
    else
    {
        if (m_aCheatsActive[BLACKCARS_CHEAT])
        {
            BlackCarsCheat();
        }
    }
}

void CCheat::LoveConquersAllCheat()
{
    m_aCheatsActive[LOVECONQUERSALL_CHEAT] = !m_aCheatsActive[LOVECONQUERSALL_CHEAT];

    if (m_aCheatsActive[LOVECONQUERSALL_CHEAT])
    {
        Int32 Array[8] = {MODEL_BMYPIMP, MODEL_BFYPRO,  MODEL_HFYPRO,  MODEL_SWFOPRO,
                          MODEL_SBFYPRO, MODEL_VWFYPRO, MODEL_VHFYPRO, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("gimpleg", "gimpleg", CLOTHES_TEX_EXTRA1);

        if (FindPlayerPed(-1)->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(-1), false);
        }
    }
}

void CCheat::AllCarsAreShitCheat()
{
    m_aCheatsActive[ALLCARSARESHIT_CHEAT] = !m_aCheatsActive[ALLCARSARESHIT_CHEAT];

    if (m_aCheatsActive[ALLCARSARESHIT_CHEAT])
    {
        ClearVehiclePopulationCheats(ALLCARSARESHIT_CHEAT);
        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::AllCarsAreGreatCheat()
{
    m_aCheatsActive[ALLCARSAREGREAT_CHEAT] = !m_aCheatsActive[ALLCARSAREGREAT_CHEAT];

    if (m_aCheatsActive[ALLCARSAREGREAT_CHEAT])
    {
        ClearVehiclePopulationCheats(ALLCARSAREGREAT_CHEAT);
        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::FlyboyCheat()
{
    VehicleCheat(MODEL_HYDRA);
}

void CCheat::VortexCheat()
{
    VehicleCheat(MODEL_VORTEX);
}

void CCheat::MidnightCheat()
{
    m_aCheatsActive[MIDNIGHT_CHEAT] = !m_aCheatsActive[MIDNIGHT_CHEAT];

    if (m_aCheatsActive[MIDNIGHT_CHEAT])
    {
        CClock::ms_nGameClockHours = 0;
        CClock::ms_nGameClockMinutes = 0;
        CClock::ms_nGameClockSeconds = 0;
    }
}

void CCheat::DuskCheat()
{
    m_aCheatsActive[DUSK_CHEAT] = !m_aCheatsActive[DUSK_CHEAT];

    if (m_aCheatsActive[DUSK_CHEAT])
    {
        CClock::ms_nGameClockHours = 21;
        CClock::ms_nGameClockMinutes = 0;
        CClock::ms_nGameClockSeconds = 0;
    }
}

void CCheat::StormCheat()
{
    CWeather::ForceWeatherNow(WEATHER_RAINY_COUNTRYSIDE);
    CWeather::Rain = 1.0f;
    CWeather::Wind = 1.0f;
}

void CCheat::SandstormCheat()
{
    CWeather::ForceWeatherNow(WEATHER_SANDSTORM_DESERT);
}

void CCheat::PredatorCheat()
{
}

void CCheat::ParachuteCheat()
{
    CStreaming::RequestModel(MODEL_GUN_PARA, STRFLAG_DONTDELETE);
    CStreaming::LoadAllRequestedModels(false);

    FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_PARACHUTE, 0, true);
    FindPlayerPed(-1)->SetCurrentWeapon(WEAPONTYPE_PARACHUTE);
}

void CCheat::JetpackCheat()
{
    if (!FindPlayerPed(-1)->GetPedIntelligence()->GetTaskJetPack())
    {
        CTask *pTask = new CTaskSimpleJetPack(NULL, 10.0f, 0, NULL);
        CEventScriptCommand cEvent(CTaskManager::TASK_PRIORITY_PRIMARY, pTask, false);
        FindPlayerPed(-1)->GetPedIntelligence()->AddEvent(cEvent, false);
    }
}

void CCheat::NotWantedCheat()
{
    FindPlayerPed(-1)->CheatWantedLevel(WANTED_CLEAN);
    m_aCheatsActive[NOTWANTED_CHEAT] = !m_aCheatsActive[NOTWANTED_CHEAT];
}

void CCheat::WantedCheat()
{
    FindPlayerPed(-1)->CheatWantedLevel(WANTED_LEVEL6);
}

void CCheat::RiotCheat()
{
    m_aCheatsActive[RIOT_CHEAT] = !m_aCheatsActive[RIOT_CHEAT];
}

void CCheat::FunhouseCheat()
{
    m_aCheatsActive[FUNHOUSE_CHEAT] = !m_aCheatsActive[FUNHOUSE_CHEAT];

    if (m_aCheatsActive[FUNHOUSE_CHEAT])
    {
        Int32 Array[8] = {MODEL_WMYBELL, MODEL_WFYBURG, MODEL_WMOICE, -2, -2, -2, -2, -2};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("torso", "torso", CLOTHES_TEX_SHIRT);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("legsheart", "legs", CLOTHES_TEX_TROUSERS);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("timberhike", "bask1", CLOTHES_TEX_SHOES);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("groucho", "grouchos", CLOTHES_TEX_GLASSES);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("hairpink", "head", CLOTHES_TEX_HEAD);

        if (FindPlayerPed(-1)->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(-1), false);
        }

        ClearVehiclePopulationCheats(FUNHOUSE_CHEAT);

        CStreaming::ReclassifyLoadedCars();

        ExtraSunnyWeatherCheat();
        CPostEffects::m_bHeatHazeFX = true;
    }
    else
    {
        CPostEffects::m_bHeatHazeFX = false;
    }
}

void CCheat::AdrenalineCheat()
{
    m_aCheatsActive[ADRENALINE_CHEAT] = !m_aCheatsActive[ADRENALINE_CHEAT];

    if (m_aCheatsActive[ADRENALINE_CHEAT])
    {
        CPickups::GivePlayerGoodiesWithPickUpMI(MI_PICKUP_ADRENALINE, 0);
    }
    else
    {
        FindPlayerPed(-1)->GetPlayerData()->m_bAdrenaline = false;
    }
}

void CCheat::DrivebyCheat()
{
    m_aCheatsActive[DRIVEBY_CHEAT] = !m_aCheatsActive[DRIVEBY_CHEAT];

    if (m_aCheatsActive[DRIVEBY_CHEAT])
    {
        if (FindPlayerPed(-1)->m_WeaponSlots[WEAPONSLOT_TYPE_SMG].m_eWeaponType == WEAPONTYPE_UNARMED)
        {
            FindPlayerPed(-1)->GiveDelayedWeapon(WEAPONTYPE_MICRO_UZI, 150);
            FindPlayerPed(-1)->SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);
        }
    }
}

void CCheat::CountrysideInvasionCheat()
{
    m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT] = !m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT];

    if (m_aCheatsActive[COUNTRYSIDEINVASION_CHEAT])
    {
        Int32 Array[8] = {MODEL_CWFOFR, MODEL_CWFOHB,  MODEL_CWFYFR1, MODEL_CWFYHB,
                          MODEL_CWMOFR, MODEL_CWMOHB1, MODEL_CWMOHB2, MODEL_CWMYFR};
        CStreaming::StreamPedsIntoRandomSlots(Array);

        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("timberfawn", "bask1", CLOTHES_TEX_SHOES);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("captruck", "captruck", CLOTHES_TEX_HAT);
        FindPlayerPed(-1)->GetPlayerData()->m_pClothes->SetTextureAndModel("countrytr", "countrytr",
                                                                           CLOTHES_TEX_EXTRA1);

        if (FindPlayerPed(-1)->GetPedState() != PED_DRIVING)
        {
            CClothes::RebuildPlayer(FindPlayerPed(-1), false);
        }

        ClearVehiclePopulationCheats(COUNTRYSIDEINVASION_CHEAT);

        CStreaming::ReclassifyLoadedCars();
    }
}

void CCheat::StaminaCheat()
{
    CStats::SetStatValue(STAMINA, 1000.0f);
    CStats::SetStatValue(UNDERWATER_BREATH_STAMINA, 1000.0f);
}

void CCheat::WeaponSkillsCheat()
{
    CStats::SetStatValue(WEAPONTYPE_PISTOL_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_PISTOL_SILENCED_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_DESERT_EAGLE_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_SHOTGUN_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_SAWNOFF_SHOTGUN_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_SPAS12_SHOTGUN_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_MICRO_UZI_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_MP5_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_AK47_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_M4_SKILL, 1000.0f);
    CStats::SetStatValue(WEAPONTYPE_SNIPERRIFLE_SKILL, 1000.0f);
}

void CCheat::VehicleSkillsCheat()
{
    CStats::SetStatValue(DRIVING_SKILL, 1000.0f);
    CStats::SetStatValue(FLYING_SKILL, 1000.0f);
    CStats::SetStatValue(BIKE_SKILL, 1000.0f);
    CStats::SetStatValue(CYCLE_SKILL, 1000.0f);
}

void CCheat::ApacheCheat()
{
    VehicleCheat(MODEL_HUNTER);
}

void CCheat::QuadCheat()
{
    VehicleCheat(MODEL_QUAD);
}

void CCheat::TankerCheat()
{
    CVehicle *pTanker = VehicleCheat(MODEL_PETRO);

    if (pTanker)
    {
        CStreaming::RequestModel(MODEL_PETROTR, 0);
        CStreaming::LoadAllRequestedModels(false);

        if (CStreaming::HasModelLoaded(MODEL_PETROTR))
        {
            CVehicle *pNewVehicle = new CTrailer(MODEL_PETROTR, RANDOM_VEHICLE);

            if (pNewVehicle)
            {
                pNewVehicle->SetPosition(pTanker->GetPosition());
                pNewVehicle->SetOrientation(0.0f, 0.0f, 200.0f * PI / 180.0f);
                pNewVehicle->SetStatus(STATUS_ABANDONED);

                CWorld::Add(pNewVehicle);

                pNewVehicle->SetTowLink(pTanker, true);
            }
        }
    }
}

void CCheat::DozerCheat()
{
    VehicleCheat(MODEL_DOZER);
}

void CCheat::StuntPlaneCheat()
{
    VehicleCheat(MODEL_STUNT);
}

void CCheat::MonsterTruckCheat()
{
    VehicleCheat(MODEL_MONSTERA);
}

void CCheat::WeaponSlotCheat()
{
    // the SLOT_* cheats share this function: the entry picked in the cheat list says which weapon slot's list to
    // show (0 melee ... 9 other, in SLOT_MELEE..SLOT_OTHER's order); ProcessWeaponSlotCheats hands the pick to that
    // slot's HandleSlot* function
    char szEntry[260];
    nWeaponSlot =
        ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_CHEATS))->GetSelectedEntry(szEntry) -
        SLOT_MELEE;

    CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_CHEATS);

    int nEntries = 0;
    const char *pszEntries[256];

    switch (nWeaponSlot)
    {
    case 0:
        pszEntries[nEntries++] = "BRASS KNUCKLES";
        pszEntries[nEntries++] = "BASEBALL BAT";
        pszEntries[nEntries++] = "NIGHTSTICK";
        pszEntries[nEntries++] = "POOL CUE";
        pszEntries[nEntries++] = "GOLF CLUB";
        pszEntries[nEntries++] = "SHOVEL";
        pszEntries[nEntries++] = "KNIFE";
        pszEntries[nEntries++] = "KATANA";
        pszEntries[nEntries++] = "CHAINSAW";
        break;
    case 1:
        pszEntries[nEntries++] = "9MM";
        pszEntries[nEntries++] = "SLIENCED 9MM";
        pszEntries[nEntries++] = "DESERT EAGLE";
        break;
    case 2:
        pszEntries[nEntries++] = "TEC-9";
        pszEntries[nEntries++] = "MICRO SMG";
        pszEntries[nEntries++] = "SMG";
        break;
    case 3:
        pszEntries[nEntries++] = "SHOTGUN";
        pszEntries[nEntries++] = "SAWNOFF SHOTGUN";
        pszEntries[nEntries++] = "SPAS";
        break;
    case 4:
        pszEntries[nEntries++] = "M4";
        pszEntries[nEntries++] = "AK47";
        break;
    case 5:
        pszEntries[nEntries++] = "RIFLE";
        pszEntries[nEntries++] = "SNIPER RIFLE";
        break;
    case 6:
        pszEntries[nEntries++] = "MOLOTOV COCKTAIL";
        pszEntries[nEntries++] = "GRENADE";
        pszEntries[nEntries++] = "TEAR GAS";
        pszEntries[nEntries++] = "C4";
        break;
    case 7:
        pszEntries[nEntries++] = "FLAME THROWER";
        pszEntries[nEntries++] = "MINI GUN";
        pszEntries[nEntries++] = "ROCKET LAUNCHER";
        pszEntries[nEntries++] = "HS ROCKET LAUNCHER";
        break;
    case 8:
        pszEntries[nEntries++] = "SPRAY CAN";
        pszEntries[nEntries++] = "CAMERA";
        pszEntries[nEntries++] = "FIRE EXTINGUISHER";
        pszEntries[nEntries++] = "PARACHUTE";
        pszEntries[nEntries++] = "THERMAL GOGGLES";
        pszEntries[nEntries++] = "NIGHT-VISION GOGGLES";
        break;
    case 9:
        pszEntries[nEntries++] = "CANE";
        pszEntries[nEntries++] = "FLOWERS";
        pszEntries[nEntries++] = "DILDO1";
        pszEntries[nEntries++] = "DILDO2";
        pszEntries[nEntries++] = "VIBRA1";
        pszEntries[nEntries++] = "VIBRA2";
        break;
    }

    CTouchInterface::CreateListTextWidget(pszEntries, nEntries, CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS, false,
                                          false, true);

    StartPause();
}

void CCheat::xboxHelperCheat()
{
    CStats::SetStatValue(TIMES_ARRESTED, 49.0f);
    CStats::SetStatValue(TATTOO_BUDGET, 6968.0f);
    CStats::SetStatValue(PEOPLE_KILLED_BY_PLAYER, 3999.0f);
}

extern int missionReplaySetting;
void ToggleDebugFPS();

int currentMissionPage;
int currentSkipToMissionNumber;
int numMissions[6];
char missionLabel[6][256][16];
char missionList[256][64];
bool TriggerMissionJumpWidget;

float CPad::m_fLastCarCheatScroll;
float CPad::m_fLastMissionSkipScroll;
float CPad::m_fLastCheatScroll;

void CCheat::ClearMissionSkip()
{
    CPad::m_fLastMissionSkipScroll = CWidgetListText::GetScroll();
    CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_MISSION_SKIP);
    EndPause();
}

void CCheat::ClearGameCheatsList()
{
    CPad::m_fLastCheatScroll = CWidgetListText::GetScroll();
    CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_CHEATS);
    EndPause();
}

void CCheat::HandleGameCheats()
{
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_CHEATS))
    {
        ClearGameCheatsList();
    }
    else
    {
        int nEntries = 0;
        const char *pszEntries[256];
        for (uint16 loop = 0; loop < NUM_CHEATS; loop++)
        {
            if (CheatLabel[loop])
            {
                pszEntries[nEntries] = CheatLabel[loop];
                nEntries++;
            }
        }

        CWidgetListText::SetScroll(CPad::m_fLastCheatScroll);
        CTouchInterface::CreateListTextWidget(pszEntries, nEntries, CTouchInterface::WIDGET_CHEATS, false, false, true);
        StartPause();
    }
}

void CCheat::HandleCarCheat()
{
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_CAR_CHEATS))
    {
        CPad::m_fLastCarCheatScroll = CWidgetListText::GetScroll();
        CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_CAR_CHEATS);
        EndPause();
    }
    else
    {
        int nEntries = 0;
        const char *pszEntries[256];
        for (int ndx = MODEL_VEHICLE_FIRST; ndx <= MODEL_VEHICLE_LAST; ndx++)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(ndx);
            if (pModelInfo)
            {
                pszEntries[nEntries] = ((CVehicleModelInfo *)pModelInfo)->GetGameName();
                nEntries++;
            }
        }

        CWidgetListText::SetScroll(CPad::m_fLastCarCheatScroll);
        CTouchInterface::CreateListTextWidget(pszEntries, nEntries, CTouchInterface::WIDGET_CAR_CHEATS, true, true,
                                              false);
        StartPause();
    }
}

void CCheat::HandleMissionJump(bool TriggerMissionJumpWidget, int MissionPage)
{
    if (TriggerMissionJumpWidget)
    {
        if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_SKIP))
        {
            CPad::m_fLastMissionSkipScroll = CWidgetListText::GetScroll();
            CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_MISSION_SKIP);
            EndPause();
        }
        else
        {
            SkipToMissionPage = MissionPage;
            currentMissionPage = MissionPage - 1;

            int nEntries = 0;
            const char *pszEntries[256];
            for (uint16 loop = 0; loop < numMissions[currentMissionPage]; loop++)
            {
                if (missionLabel[currentMissionPage][loop])
                {
                    strcpy(missionList[loop], missionLabel[currentMissionPage][loop]);
                    pszEntries[nEntries] = missionList[loop];
                    nEntries++;
                }
            }

            CWidgetListText::SetScroll(CPad::m_fLastMissionSkipScroll);
            CTouchInterface::CreateListTextWidget(pszEntries, nEntries, CTouchInterface::WIDGET_MISSION_SKIP, false,
                                                  true, true);
            StartPause();
        }
    }
}

void CCheat::HandleCheatMenu(bool force)
{
    bool EnterCheat = false;
    if ((CPad::GetPad(0)->GetRightShoulder2() && CPad::GetPad(0)->DPadDownJustDown()) || force ||
        CTouchInterface::IsDoubleTapped(CTouchInterface::WIDGET_CHEATS_RECT, false, 1))
    {
        if (!force && CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_SKIP))
        {
            HandleMissionJump(true, 0);
        }
        else if (!force && CTouchInterface::GetWidget(CTouchInterface::WIDGET_CHEATS))
        {
            HandleGameCheats();
        }
        else if (!force && CTouchInterface::GetWidget(CTouchInterface::WIDGET_CAR_CHEATS))
        {
            HandleCarCheat();
        }
        else if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_CHEAT_MENU))
        {
            CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_CHEAT_MENU);
            EndPause();
        }
        else if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
        {
            CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS);
            EndPause();
        }
        else
        {
            int nEntries = 0;
            const char *pszEntries[256];
            pszEntries[nEntries++] = "CHT_GAM";
            pszEntries[nEntries++] = "CHT_CAR";
            pszEntries[nEntries++] = "CHT_MJ0";
            pszEntries[nEntries++] = "CHT_MJ1";
            pszEntries[nEntries++] = "CHT_MJ2";
            pszEntries[nEntries++] = "CHT_MJ3";
            pszEntries[nEntries++] = "CHT_MJ4";
            pszEntries[nEntries++] = "CHT_FPS";

            WidgetPosition WidgetPos(320.0f, 220.0f, 80.0f, 90.0f);
            CWidgetListText::SetScroll(0.0f);
            CTouchInterface::CreateListTextWidget(pszEntries, nEntries, CTouchInterface::WIDGET_CHEAT_MENU, WidgetPos,
                                                  false, true, false);
            StartPause();
        }

        CTouchInterface::ClearTapHistory(CTouchInterface::WIDGET_CHEATS_RECT);
    }
}

void CCheat::ProcessAllCheats()
{
}

void CCheat::HandleAllCheats()
{
}

void CCheat::ProcessDebugCarCheats()
{
    if (CWidget *pCarCheats = CTouchInterface::GetWidget(CTouchInterface::WIDGET_CAR_CHEATS))
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_CAR_CHEATS, NULL, 1) ||
            CHID::IsReleased(HID_MAPPING_ACCEPT))
        {
            char szEntry[260];
            int nSelectedEntry = ((CWidgetList *)pCarCheats)->GetSelectedEntry(szEntry);

            if (nSelectedEntry != -1)
            {
                int ndx;
                for (ndx = MODEL_VEHICLE_FIRST; ndx < 630; ndx++)
                {
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(ndx);
                    if (pModelInfo && !strcasecmp(((CVehicleModelInfo *)pModelInfo)->GetGameName(), szEntry))
                    {
                        break;
                    }
                }

                CPad::m_fLastCarCheatScroll = CWidgetListText::GetScroll();
                VehicleCheat(ndx);
                CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_CAR_CHEATS);
                EndPause();
            }
        }
    }
}

void CCheat::ProcessDebugMissionSkip()
{
    if (CWidget *pListText = CTouchInterface::GetWidget(CTouchInterface::WIDGET_MISSION_SKIP))
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_MISSION_SKIP, NULL, 1) ||
            CHID::IsReleased(HID_MAPPING_ACCEPT))
        {
            char szEntry[260];
            int nSelectedEntry = ((CWidgetList *)pListText)->GetSelectedEntry(szEntry);

            if (nSelectedEntry != -1)
            {
                CPad::m_fLastMissionSkipScroll = CWidgetListText::GetScroll();

                SkipToMissionNumber = nSelectedEntry;
                currentSkipToMissionNumber = nSelectedEntry;
                missionReplaySetting = 0;

                if (CTheScripts::IsPlayerOnAMission())
                    DoMissionCleanup = true;

                ClearMissionSkip();
            }
        }
    }
}

void CCheat::ProcessCheatMenu()
{
    if (CWidgetListText *pListText = (CWidgetListText *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_CHEAT_MENU))
    {
        CPad::GetPad(0)->bHasCheated = true;

        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_CHEAT_MENU, NULL, 1) ||
            CHID::IsReleased(HID_MAPPING_ACCEPT))
        {
            char szEntry[260];
            int nSelectedEntry = pListText->GetSelectedEntry(szEntry);
            if (nSelectedEntry != -1)
            {
                HandleCheatMenu(true);
                // HandleCheatMenu's entries: CHT_GAM, CHT_CAR, the mission pages CHT_MJ0..CHT_MJ4, CHT_FPS
                switch (nSelectedEntry)
                {
                case 0:
                    HandleGameCheats();
                    break;
                case 1:
                    HandleCarCheat();
                    break;
                case 2:
                case 3:
                case 4:
                case 5:
                case 6:
                    HandleMissionJump(true, nSelectedEntry - 1);
                    break;
                case 7:
                    ToggleDebugFPS();
                    break;
                }
            }
        }
    }
}

bool CCheat::ProcessCheats()
{
    if (CWidget *pListText = CTouchInterface::GetWidget(CTouchInterface::WIDGET_CHEATS))
    {
        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_CHEATS, NULL, 1) ||
            CHID::IsReleased(HID_MAPPING_ACCEPT))
        {
            char szEntry[260];
            int nSelectedEntry = ((CWidgetList *)pListText)->GetSelectedEntry(szEntry);
            if (nSelectedEntry != -1)
            {
                nSelectedEntry = FindCheatIndex(szEntry);
                if (nSelectedEntry != -1)
                {
                    ActivateCheat(nSelectedEntry);
                    ClearGameCheatsList();
                }
            }
            return true;
        }
    }
    return false;
}

void HandleSlotMelee()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_BRASSKNUCKLE, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_BRASSKNUCKLE, 1, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_BAT, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_BASEBALLBAT, 1, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_NITESTICK, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1, true);
        break;
    case 3:
        CStreaming::RequestModel(MODEL_POOLCUE, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_POOL_CUE, 1, true);
        break;
    case 4:
        CStreaming::RequestModel(MODEL_GOLFCLUB, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_GOLFCLUB, 1, true);
        break;
    case 5:
        CStreaming::RequestModel(MODEL_SHOVEL, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SHOVEL, 1, true);
        break;
    case 6:
        CStreaming::RequestModel(MODEL_KNIFECUR, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_KNIFE, 1, true);
        break;
    case 7:
        CStreaming::RequestModel(MODEL_KATANA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_KATANA, 1, true);
        break;
    case 8:
        CStreaming::RequestModel(MODEL_CHNSAW, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_CHAINSAW, 1, true);
        break;
    }
}

void HandleSlotHandguns()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_COLT45, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_PISTOL, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_SILENCED, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_PISTOL_SILENCED, 500, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_DESERT_EAGLE, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_DESERT_EAGLE, 500, true);
        break;
    }
}

void HandleSlotSubmachineGuns()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_TEC9, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_TEC9, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_MICRO_UZI, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MICRO_UZI, 500, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_MP5LNG, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MP5, 500, true);
        break;
    }
}

void HandleSlotShotguns()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_CHROMEGUN, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SHOTGUN, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_SAWNOFF, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SAWNOFF_SHOTGUN, 500, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_SHOTGSPA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SPAS12_SHOTGUN, 500, true);
        break;
    }
}

void HandleSlotAssaultRifles()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_M4, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_M4, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_AK47, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_AK47, 500, true);
        break;
    }
}

void HandleSlotLongRifles()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_CUNTGUN, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_COUNTRYRIFLE, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_SNIPER, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SNIPERRIFLE, 500, true);
        break;
    }
}

void HandleSlotThrow()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_MOLOTOV, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MOLOTOV, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_GRENADE, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_GRENADE, 500, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_TEARGAS, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_TEARGAS, 500, true);
        break;
    case 3:
        CStreaming::RequestModel(MODEL_SATCHEL, STRFLAG_DONTDELETE);
        CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_REMOTE_SATCHEL_CHARGE, 500, true);
        break;
    }
}

void HandleSlotArtillery()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_FLAME, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_FLAMETHROWER, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_MINIGUN, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_MINIGUN, 500, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_ROCKETLA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER, 500, true);
        break;
    case 3:
        CStreaming::RequestModel(MODEL_HEATSEEK, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_ROCKETLAUNCHER_HS, 500, true);
        break;
    }
}

void HandleSlotEquipment()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_SPRAYCAN, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_SPRAYCAN, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_CAMERA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_CAMERA, 500, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_FIRE_EX, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_EXTINGUISHER, 500, true);
        break;
    case 3:
        CStreaming::RequestModel(MODEL_GUN_PARA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_PARACHUTE, 500, true);
        break;
    case 4:
        CStreaming::RequestModel(MODEL_IRGOGGLES, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_INFRARED, 500, true);
        break;
    case 5:
        CStreaming::RequestModel(MODEL_NVGOGGLES, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_NIGHTVISION, 500, true);
        break;
    }
}

void HandleSlotOther()
{
    char szEntry[260];
    int nSelectedEntry = ((CWidgetList *)CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
                             ->GetSelectedEntry(szEntry);

    switch (nSelectedEntry)
    {
    case 0:
        CStreaming::RequestModel(MODEL_GUN_CANE, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_CANE, 500, true);
        break;
    case 1:
        CStreaming::RequestModel(MODEL_FLOWERA, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_FLOWERS, 500, true);
        break;
    case 2:
        CStreaming::RequestModel(MODEL_GUN_DILDO1, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_DILDO1, 500, true);
        break;
    case 3:
        CStreaming::RequestModel(MODEL_GUN_DILDO2, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_DILDO2, 500, true);
        break;
    case 4:
        CStreaming::RequestModel(MODEL_GUN_VIBE1, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_VIBE1, 500, true);
        break;
    case 5:
        CStreaming::RequestModel(MODEL_GUN_VIBE2, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        FindPlayerPed(-1)->GiveWeapon(WEAPONTYPE_VIBE2, 500, true);
        break;
    }
}

void CCheat::ProcessWeaponSlotCheats()
{
    if (CTouchInterface::GetWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS))
    {
        if (!CTimer::m_UserPause)
            StartPause();

        if (CTouchInterface::IsReleased(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS, NULL, 1) ||
            CHID::IsReleased(HID_MAPPING_ACCEPT))
        {
            switch (nWeaponSlot)
            {
            case 0:
                HandleSlotMelee();
                break;
            case 1:
                HandleSlotHandguns();
                break;
            case 2:
                HandleSlotSubmachineGuns();
                break;
            case 3:
                HandleSlotShotguns();
                break;
            case 4:
                HandleSlotAssaultRifles();
                break;
            case 5:
                HandleSlotLongRifles();
                break;
            case 6:
                HandleSlotThrow();
                break;
            case 7:
                HandleSlotArtillery();
                break;
            case 8:
                HandleSlotEquipment();
                break;
            case 9:
                HandleSlotOther();
                break;
            }

            nWeaponSlot = -1;
            CTouchInterface::DeleteWidget(CTouchInterface::WIDGET_WEAPON_SLOT_CHEATS);
            EndPause();
        }
    }
}

void CCheat::StartPause()
{
    CTimer::StartUserPause();
}

void CCheat::EndPause()
{
    CTimer::EndUserPause();

    if (CHID::GetInputType() == HID_INPUT_TYPE_JOYPAD)
    {
        FindPlayerPed(-1)->ClearWeaponTarget();
    }
}
