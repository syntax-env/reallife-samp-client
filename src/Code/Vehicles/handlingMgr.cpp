#include "handlingMgr.h"
#include "../Maths/Maths.h"
#include <string.h>

bool G_bRenderDebug;
cHandlingDataMgr mod_HandlingManager;
const char *HandlingFilename = "HANDLING.CFG";
char VehicleNames[VT_MAX][MAX_KEYWORD_LENGTH] = {
    "LANDSTAL", "BRAVURA",  "BUFFALO",  "LINERUN",   "PEREN",     "SENTINEL",  "DUMPER",    "FIRETRUK", "TRASH",
    "STRETCH",  "MANANA",   "INFERNUS", "VOODOO",    "PONY",      "MULE",      "CHEETAH",   "AMBULAN",  "MOONBEAM",
    "ESPERANT", "TAXI",     "WASHING",  "BOBCAT",    "MRWHOOP",   "BFINJECT",  "PREMIER",   "ENFORCER", "SECURICA",
    "BANSHEE",  "BUS",      "RHINO",    "BARRACKS",  "HOTKNIFE",  "ARTICT1",   "PREVION",   "COACH",    "CABBIE",
    "STALLION", "RUMPO",    "RCBANDIT", "ROMERO",    "PACKER",    "MONSTER",   "ADMIRAL",   "TRAM",     "AIRTRAIN",
    "ARTICT2",  "TURISMO",  "FLATBED",  "YANKEE",    "GOLFCART",  "SOLAIR",    "TOPFUN",    "GLENDALE", "OCEANIC",
    "PATRIOT",  "HERMES",   "SABRE",    "ZR350",     "WALTON",    "REGINA",    "COMET",     "BURRITO",  "CAMPER",
    "BAGGAGE",  "DOZER",    "RANCHER",  "FBIRANCH",  "VIRGO",     "GREENWOO",  "HOTRING",   "SANDKING", "BLISTAC",
    "BOXVILLE", "BENSON",   "MESA",     "BLOODRA",   "BLOODRB",   "SUPERGT",   "ELEGANT",   "JOURNEY",  "PETROL",
    "RDTRAIN",  "NEBULA",   "MAJESTIC", "BUCCANEE",  "CEMENT",    "TOWTRUCK",  "FORTUNE",   "CADRONA",  "FBITRUCK",
    "WILLARD",  "FORKLIFT", "TRACTOR",  "COMBINE",   "FELTZER",   "REMINGTN",  "SLAMVAN",   "BLADE",    "FREIGHT",
    "STREAK",   "VINCENT",  "BULLET",   "CLOVER",    "SADLER",    "RANGER",    "HUSTLER",   "INTRUDER", "PRIMO",
    "TAMPA",    "SUNRISE",  "MERIT",    "UTILITY",   "YOSEMITE",  "WINDSOR",   "MTRUCK_A",  "MTRUCK_B", "URANUS",
    "JESTER",   "SULTAN",   "STRATUM",  "ELEGY",     "RCTIGER",   "FLASH",     "TAHOMA",    "SAVANNA",  "BANDITO",
    "FREIFLAT", "CSTREAK",  "KART",     "MOWER",     "DUNE",      "SWEEPER",   "BROADWAY",  "TORNADO",  "DFT30",
    "HUNTLEY",  "STAFFORD", "NEWSVAN",  "TUG",       "PETROTR",   "EMPEROR",   "FLOAT",     "EUROS",    "HOTDOG",
    "CLUB",     "ARTICT3",  "RCCAM",    "POLICE_LA", "POLICE_SF", "POLICE_VG", "POLRANGER", "PICADOR",  "SWATVAN",
    "ALPHA",    "PHOENIX",  "BAGBOXA",  "BAGBOXB",   "STAIRS",    "BOXBURG",   "FARM_TR1",  "UTIL_TR1", "ROLLER",
    "BIKE",     "MOPED",    "DIRTBIKE", "FCR900",    "NRG500",    "HPV1000",   "BF400",     "WAYFARER", "QUADBIKE",
    "BMX",      "CHOPPERB", "MTB",      "FREEWAY",   "PREDATOR",  "SPEEDER",   "REEFER",    "RIO",      "SQUALO",
    "TROPIC",   "COASTGRD", "DINGHY",   "MARQUIS",   "CUPBOAT",   "LAUNCH",    "SEAPLANE",  "VORTEX",   "RUSTLER",
    "BEAGLE",   "CROPDUST", "STUNT",    "SHAMAL",    "HYDRA",     "NEVADA",    "AT400",     "ANDROM",   "DODO",
    "SPARROW",  "SEASPAR",  "MAVERICK", "COASTMAV",  "POLMAV",    "HUNTER",    "LEVIATHN",  "CARGOBOB", "RAINDANC",
    "RCBARON",  "RCGOBLIN", "RCRAIDER"};

int cHandlingDataMgr::FindExactWord(char *szLine, char *szArray, int nWidth, int nMaxCount)
{
    bool bfound = false;
    int index = 0;
    char *ptrArray = szArray;
    char szKeyword[20];

    while (true)
    {
        // len is at function scope in the DWARF (declared with index), but declared there the loop compiles
        // differently: unconfirmed
        int len = strlen(ptrArray);
        strncpy(szKeyword, ptrArray, len);

        if (!strncmp(szLine, szKeyword, len))
            bfound = true;
        else
            index++;

        if (!bfound)
            ptrArray += nWidth;
        if (index >= nMaxCount)
            break;
        if (bfound)
            break;
    }

    if (bfound)
        return index;

    return nMaxCount;
}

cHandlingDataMgr::cHandlingDataMgr()
{
    memset(this, 0, sizeof(cHandlingDataMgr));
}

int32 cHandlingDataMgr::GetHandlingId(const char *pName)
{
    int32 i;

    for (i = 0; i < VT_MAX; i++)
    {
        if (!strncmp(pName, VehicleNames[i], MAX_KEYWORD_LENGTH))
            break;
    }

    return i;
}

void cHandlingDataMgr::ConvertDataToWorldUnits(tHandlingData *pHand)
{
    pHand->Transmission.m_fEngineAcceleration /= GAME_ACCELERATION_CONST;
    pHand->Transmission.m_fMaxVelocity /= GAME_VELOCITY_CONST;
    pHand->fBrakeDeceleration /= GAME_ACCELERATION_CONST;

    if (pHand->Transmission.m_nDriveType == '4')
        pHand->Transmission.m_fEngineAcceleration /= 0.25f;
    else
        pHand->Transmission.m_fEngineAcceleration /= 0.5f;

    pHand->fCollisionDamageMultiplier = pHand->fCollisionDamageMultiplier * pHand->fMass / 2000.0f;
}

void cHandlingDataMgr::ConvertDataToGameUnits(tHandlingData *pHand)
{
    pHand->Transmission.m_fEngineAcceleration *= GAME_ACCELERATION_CONST;
    pHand->Transmission.m_fMaxVelocity *= GAME_VELOCITY_CONST;
    pHand->fBrakeDeceleration *= GAME_ACCELERATION_CONST;

    pHand->fOneOverMass = 1.0f / pHand->fMass;

    pHand->fBuoyancyConstant = pHand->fMass * 0.008f * 100.0f / pHand->nPercentSubmerged;

    pHand->fCollisionDamageMultiplier = pHand->fCollisionDamageMultiplier * 2000.0f / pHand->fMass;

    uint16 nCount = 0;  // unused: the DWARF has it as the constant 0

    float fThrust = 0.0f;
    float fDrag = 100.0f;
    float fSpeed = pHand->Transmission.m_fMaxVelocity;
    while (fSpeed > 0.0f && fDrag > fThrust)
    {
        // fThrust's assignment is in the loop (hoisted, it has no line of its own; 404 or 406), its first value is 0
        fThrust = pHand->Transmission.m_fEngineAcceleration * (1.0 - 5.0 / 6.0);
        fSpeed -= 0.01;

        if (pHand->fDragCoeff < 0.01f)
            fDrag = -fSpeed * (1.0f / (pHand->fDragCoeff * fSpeed * fSpeed + 1.0f) - 1.0f);
        else
            fDrag = fSpeed * fSpeed * (0.5f * pHand->fDragCoeff / GAME_AIR_RESISTANCE_MASS);
    }

    if (pHand->nVehicleID == VT_RCBANDIT)
    {
        pHand->Transmission.m_fMaxFlatVelocity = pHand->Transmission.m_fMaxVelocity;
        pHand->Transmission.m_fMaxReverseVelocity = -pHand->Transmission.m_fMaxVelocity;
    }
    else if (pHand->hFlags & HF_USE_TOPSPEED_LIMIT)
    {
        pHand->Transmission.m_fMaxFlatVelocity = pHand->Transmission.m_fMaxVelocity / 1.2f;
        pHand->Transmission.m_fMaxReverseVelocity = MIN(pHand->Transmission.m_fMaxFlatVelocity * -0.25f, -0.2f);
    }
    else
    {
        pHand->Transmission.m_fMaxVelocity = fSpeed * 1.2f;
        pHand->Transmission.m_fMaxFlatVelocity = fSpeed;

        if (pHand->nVehicleID >= VT_BIKE && pHand->nVehicleID < VT_PREDATOR)
            pHand->Transmission.m_fMaxReverseVelocity = -0.05f;
        else
            pHand->Transmission.m_fMaxReverseVelocity = MIN(fSpeed * -0.3f, -0.2f);
    }

    if (pHand->Transmission.m_nDriveType == '4')
        pHand->Transmission.m_fEngineAcceleration *= 0.25f;
    else
        pHand->Transmission.m_fEngineAcceleration *= 0.5f;

    pHand->Transmission.InitGearRatios();
}

void cHandlingDataMgr::ConvertBikeDataToWorldUnits(tBikeHandlingData *pBikeHand)
{
    pBikeHand->fMaxBankAngle = CMaths::ASin(pBikeHand->fMaxBankAngle) * 180.0f / PI;
    pBikeHand->fFullAnimAngle = pBikeHand->fFullAnimAngle * 180.0f / PI;
    pBikeHand->fWheelieBalancePoint = CMaths::ASin(pBikeHand->fWheelieBalancePoint) * 180.0f / PI;
    pBikeHand->fStoppieBalancePoint = CMaths::ASin(pBikeHand->fStoppieBalancePoint) * 180.0f / PI;
}

void cHandlingDataMgr::ConvertBikeDataToGameUnits(tBikeHandlingData *pBikeHand)
{
    pBikeHand->fMaxBankAngle = CMaths::Sin(pBikeHand->fMaxBankAngle * PI / 180.0f);
    pBikeHand->fFullAnimAngle = pBikeHand->fFullAnimAngle * PI / 180.0f;
    pBikeHand->fWheelieBalancePoint = CMaths::Sin(pBikeHand->fWheelieBalancePoint * PI / 180.0f);
    pBikeHand->fStoppieBalancePoint = CMaths::Sin(pBikeHand->fStoppieBalancePoint * PI / 180.0f);
}

tFlyingHandlingData *cHandlingDataMgr::GetFlyingPointer(uint8 plane)
{
    if (plane >= VT_SEAPLANE && plane < VT_SEAPLANE + 24)
        return &m_aFlyingHandlingData[plane - VT_SEAPLANE];

    return &m_aFlyingHandlingData[0];
}

tBoatHandlingData *cHandlingDataMgr::GetBoatPointer(uint8 boat)
{
    if (boat >= VT_PREDATOR && boat <= VT_SEAPLANE)
        return &m_aBoatHandlingData[boat - VT_PREDATOR];

    return &m_aBoatHandlingData[0];
}
