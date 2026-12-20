#include "shopping.h"
#include "../Animation/AnimManager.h"
#include "../Audio/AERadioTrackManager.h"
#include "../Clothes/clothes.h"
#include "../Core/FileLoader.h"
#include "../Core/KeyGen.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/fileMgr.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Automobile.h"
#include "../Weapons/WeaponInfo.h"
#include <string.h>
#include <stdlib.h>

int32 CShopping::ms_priceSectionLoaded;
int32 CShopping::ms_numPrices;
int32 CShopping::ms_numPriceModifiers;
uint32 CShopping::ms_numBuyableItems;
CShopping::ItemPrice CShopping::ms_prices[300];
CShopping::PriceModifier CShopping::ms_priceModifiers[20];
uint32 CShopping::ms_keys[560];
CShopping::StatModifier CShopping::ms_statModifiers[560];
bool CShopping::ms_bHasBought[560];
int32 CShopping::ms_shopType;
char CShopping::ms_shopLoaded[24];
int32 CShopping::ms_numItemsInShop;
uint32 CShopping::ms_shopContents[300];
const char *CShopping::ms_sectionNames[] = {"None",    "CarMods", "CarPaintJobs", "Furniture", "Clothes", "Haircuts",
                                            "Tattoos", "Gifts",   "Food",         "Weapons",   "Property"};

static CPedClothesDesc gStoredClothesState;
static bool gClothesHaveBeenStored;
static CMultiBuilding *gpCurrentProperty;
static const float gPriceMultipliers[4] = {1.0f, 1.0f, 1.0f, 1.2f};

int32 CShopping::GetPriceSectionFromName(const char *pSectionName)
{
    for (int32 i = 0; i < NumberOfPrices; i++)
    {
        if (!strcasecmp(pSectionName, ms_sectionNames[i]))
            return i;
    }
    return -1;
}

void CShopping::Init()
{
    ms_numPrices = 0;
    ms_numPriceModifiers = 0;
    ms_numBuyableItems = 0;
    gClothesHaveBeenStored = false;

    for (int32 i = 0; i < 560; i++)
    {
        ms_bHasBought[i] = false;
        ms_keys[i] = 0;
    }

    LoadStats();
}

void CShopping::ShutdownForRestart()
{
    RemoveLoadedShop();
    ms_numPriceModifiers = 0;
    for (int32 i = 0; i < 560; i++)
        ms_bHasBought[i] = false;
}

int32 CShopping::GetItemIndex(uint32 key)
{
    for (int32 i = 0; i < 560; i++)
    {
        if (ms_keys[i] == key)
            return i;
    }

    return -1;
}

uint32 CShopping::GetKey(const char *pTag, int32 section)
{
    uint32 key;

    switch (section)
    {
    case ClothesPrices:
    case HaircutPrices:
    case TattoosPrices:
        key = CKeyGen::GetUppercaseKey(pTag);
        break;
    case WeaponsPrices:
        key = CWeaponInfo::FindWeaponType(pTag);
        break;
    case CarPaintJobPrices:
        break;
    default:
        key = -1;
        CModelInfo::GetModelInfo(pTag, (int32 *)&key);
        break;
    }

    return key;
}

int32 GetStatFromChangingStatIndex(int32 index)
{
    int32 stats[] = {21, 66, 80, 335, 22, 245};

    return stats[index];
}

int32 GetChangingStatIndex(const char *pString)
{
    if (!strcmp("-", pString))
        return -1;
    else if (!strcmp("fat", pString))
        return 0;
    else if (!strcmp("respect", pString))
        return 1;
    else if (!strcmp("sexy", pString))
        return 2;
    else if (!strcmp("health", pString))
        return 3;
    else if (!strcmp("stamina", pString))
        return 4;
    else if (!strcmp("calories", pString))
        return 5;

    return -1;
}

void CShopping::LoadStats()
{
    u_native fid = CFileMgr::OpenFile("data\\shopping.dat", "r");

    FindSection(fid, "prices");

    ms_numBuyableItems = 0;

    while (true)
    {
        const char *pSectionName = GetNextSection(fid);
        if (pSectionName == NULL)
            break;

        int32 priceSection = GetPriceSectionFromName(pSectionName);
        char *pLine;
        char *pItem;
        char *pNameTag;
        char *pExtra1;
        char *pExtra2;
        char *pStat1;
        char *pStat1Change;
        int32 stat1Change;
        char *pStat2;
        char *pStat2Change;
        int32 stat2Change;

        while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
        {
            if (*pLine == '\0' || *pLine == '#')
                continue;

            if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
                break;

            pItem = strtok(pLine, " \t,");

            ms_keys[ms_numBuyableItems] = GetKey(pItem, priceSection);
            ms_bHasBought[ms_numBuyableItems] = false;

            pNameTag = strtok(NULL, " \t,");

            switch (priceSection)
            {
            case ClothesPrices:
            case HaircutPrices:
            case TattoosPrices:
                pExtra1 = strtok(NULL, " \t,");
                pExtra2 = strtok(NULL, " \t,");
                break;
            case WeaponsPrices:
                pExtra1 = strtok(NULL, " \t,");
                break;
            }

            pStat1 = strtok(NULL, " \t,");
            pStat1Change = strtok(NULL, " \t,");
            pStat2 = strtok(NULL, " \t,");
            pStat2Change = strtok(NULL, " \t,");

            ms_statModifiers[ms_numBuyableItems].stat1 = GetChangingStatIndex(pStat1);
            ms_statModifiers[ms_numBuyableItems].stat2 = GetChangingStatIndex(pStat2);

            stat1Change = atoi(pStat1Change);
            stat2Change = atoi(pStat2Change);

            ms_statModifiers[ms_numBuyableItems].stat1Change = stat1Change;
            ms_statModifiers[ms_numBuyableItems].stat2Change = stat2Change;

            ms_numBuyableItems++;
        }
    }

    CFileMgr::CloseFile(fid);
}

void CShopping::LoadPrices(const char *pSectionName)
{
    int32 section = GetPriceSectionFromName(pSectionName);

    if (section == ms_priceSectionLoaded)
        return;

    if (ms_priceSectionLoaded)
        RemoveLoadedPrices();

    ms_priceSectionLoaded = section;
    ms_numPrices = 0;

    ms_numItemsInShop = 0;

    CTimer::Suspend();

    u_native fid = CFileMgr::OpenFile("data\\shopping.dat", "r");

    FindSectionInSection(fid, "prices", pSectionName);

    char *pLine;
    char *pItem;
    char *pPrice;
    char *pNameTag;
    char *pExtra1;
    char *pExtra2;
    char *pStat1;
    char *pStat1Change;
    char *pStat2;
    char *pStat2Change;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
            break;

        pItem = strtok(pLine, " \t,");

        ms_prices[ms_numPrices].key = GetKey(pItem, ms_priceSectionLoaded);

        pNameTag = strtok(NULL, " \t,");
        strncpy(ms_prices[ms_numPrices].nameTag, pNameTag, 8);

        switch (ms_priceSectionLoaded)
        {
        case WeaponsPrices:
            pExtra1 = strtok(NULL, " \t,");

            ms_prices[ms_numPrices].weapon.ammo = atoi(pExtra1);
            break;
        case ClothesPrices:
        case HaircutPrices:
            pExtra1 = strtok(NULL, " \t,");
            pExtra2 = strtok(NULL, " \t,");

            ms_prices[ms_numPrices].clothes.modelKey = CKeyGen::GetUppercaseKey(pExtra1);
            ms_prices[ms_numPrices].clothes.type = atoi(pExtra2);
            break;
        case TattoosPrices:
            pExtra1 = strtok(NULL, " \t,");
            pExtra2 = strtok(NULL, " \t,");

            if (*pExtra1 == '-')
                ms_prices[ms_numPrices].tattoos.type1 = -1;
            else
                ms_prices[ms_numPrices].tattoos.type1 = atoi(pExtra1);
            ms_prices[ms_numPrices].tattoos.texKey = CKeyGen::GetUppercaseKey(pExtra2);
            break;
        }

        pStat1 = strtok(NULL, " \t,");
        pStat1Change = strtok(NULL, " \t,");
        pStat2 = strtok(NULL, " \t,");
        pStat2Change = strtok(NULL, " \t,");

        pPrice = strtok(NULL, " \t,");

        ms_prices[ms_numPrices].price = atoi(pPrice);

        for (int32 i = 0; i < ms_numPriceModifiers; i++)
        {
            if (ms_prices[ms_numPrices].key == ms_priceModifiers[i].key)
                ms_prices[ms_numPrices].price = ms_priceModifiers[i].price;
        }

        ms_numPrices++;
    }

    CFileMgr::CloseFile(fid);

    int32 animBlockId = CAnimManager::GetAnimationBlockIndex(GetPriceSectionName(ms_priceSectionLoaded));
    if (animBlockId != -1)
    {
        CStreaming::RequestAnimations(animBlockId, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD | STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(true);
    }

    CTimer::Resume();
}

void CShopping::LoadShop(const char *pShopName)
{
    if (!strcasecmp(pShopName, ms_shopLoaded))
        return;

    strcpy(ms_shopLoaded, pShopName);

    CTimer::Suspend();

    ms_numItemsInShop = 0;

    if (!strcasecmp("bought", pShopName))
    {
        for (int32 i = 0; i < ms_numPrices; i++)
        {
            int32 index = GetItemIndex(ms_prices[i].key);

            if (ms_bHasBought[index])
                ms_shopContents[ms_numItemsInShop++] = ms_prices[i].key;
        }
        return;
    }

    u_native fid = CFileMgr::OpenFile("data\\shopping.dat", "r");

    FindSectionInSection(fid, "shops", pShopName);

    char *pToken;
    char sectionName[32];
    int32 key;
    int32 type;
    char *pLine;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
            break;

        pToken = strtok(pLine, " \t");

        if (!strcmp("type", pToken))
        {
            pToken = strtok(NULL, " \t");

            strcpy(sectionName, pToken);
            LoadPrices(sectionName);
        }
        else if (!strcmp("item", pToken))
        {
            pToken = strtok(NULL, " \t");
            key = GetKey(pToken, ms_priceSectionLoaded);

            if (ms_priceSectionLoaded == CarModsPrices)
            {
                CVehicle *pVehicle = FindPlayerVehicle(-1, false);

                if (!IsValidModForVehicle(key, pVehicle))
                    continue;
            }

            ms_shopContents[ms_numItemsInShop] = key;
            ms_numItemsInShop++;
        }
    }

    CFileMgr::CloseFile(fid);

    CTimer::Resume();
}

void CShopping::RemoveLoadedPrices()
{
    int32 animBlockId = CAnimManager::GetAnimationBlockIndex(GetPriceSectionName(ms_priceSectionLoaded));
    if (animBlockId != -1)
        CStreaming::SetAnimationsAreDeletable(animBlockId);

    ms_priceSectionLoaded = NoPrices;
}

void CShopping::AddPriceModifier(const char *pName, const char *pSection, int32 price)
{
    int32 section = GetPriceSectionFromName(pSection);

    int32 key = GetKey(pName, section);

    AddPriceModifier(key, price);
}

void CShopping::AddPriceModifier(uint32 key, int32 price)
{
    int32 i;

    for (i = 0; i < ms_numPriceModifiers; i++)
    {
        if (ms_priceModifiers[i].key == key)
        {
            ms_priceModifiers[i].price = price;
            break;
        }
    }

    if (i == ms_numPriceModifiers)
    {
        ms_priceModifiers[ms_numPriceModifiers].key = key;
        ms_priceModifiers[ms_numPriceModifiers].price = price;
        ms_numPriceModifiers++;
    }

    int32 index = FindItem(key);
    if (index != -1)
        ms_prices[index].price = price;
}

void CShopping::RemovePriceModifier(const char *pName, const char *pSection)
{
    int32 section = GetPriceSectionFromName(pSection);

    int32 key = GetKey(pName, section);

    RemovePriceModifier(key);
}

void CShopping::RemovePriceModifier(uint32 key)
{
    int32 i;

    for (i = 0; i < ms_numPriceModifiers; i++)
    {
        if (ms_priceModifiers[i].key == key)
            break;
    }

    if (i != ms_numPriceModifiers)
    {
        ms_numPriceModifiers--;
        if (ms_numPriceModifiers > 0)
            ms_priceModifiers[i] = ms_priceModifiers[ms_numPriceModifiers];
    }
}

int32 CShopping::FindItem(uint32 key)
{
    for (int32 i = 0; i < ms_numPrices; i++)
    {
        if (ms_prices[i].key == key)
            return i;
    }

    return -1;
}

int32 CShopping::GetPrice(uint32 key)
{
    int32 item = FindItem(key);
    int32 level = CTheZones::GetLevelPlayerIsIn();
    int32 price = ms_prices[item].price;

    return price * gPriceMultipliers[level];
}

const char *CShopping::GetNameTag(uint32 key)
{
    int32 item = FindItem(key);

    return ms_prices[item].nameTag;
}

int32 CShopping::GetExtraInfo(uint32 key, int32 index)
{
    int32 item = FindItem(key);

    int32 info = 0;
    switch (index)
    {
    case 0:
        info = ms_prices[item].general.extra1;
        break;
    case 1:
        info = ms_prices[item].general.extra2;
        break;
    }

    return info;
}

void CShopping::RemoveLoadedShop()
{
    ms_shopLoaded[0] = '\0';
    RemoveLoadedPrices();
}

bool CShopping::FindSection(u_native fid, const char *pSectionName)
{
    const char *seps = " \t";
    char *pToken;
    int32 inSection = 0;
    int32 inParentSection = 0;
    char *pLine;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (!strncmp(pLine, "section", 7))
        {
            inSection++;

            pToken = strtok(pLine, seps);
            pToken = strtok(NULL, seps);

            if (inSection == 1 && !strcasecmp(pSectionName, pToken))
                return true;
        }
        else if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
        {
            inSection--;
            if (inSection < 0)
                return false;
        }
    }

    return false;
}

const char *CShopping::GetNextSection(u_native fid)
{
    const char *seps = " \t";
    char *pToken;
    int32 inSection = 0;
    int32 inParentSection = 0;
    char *pLine;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (!strncmp(pLine, "section", 7))
        {
            strtok(pLine, seps);
            return strtok(NULL, seps);
        }

        if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
            break;
    }

    return NULL;
}

bool CShopping::FindSectionInSection(u_native fid, const char *pParentSectionName, const char *pSectionName)
{
    if (FindSection(fid, pParentSectionName) == true)
    {
        if (FindSection(fid, pSectionName))
            return true;
    }

    return false;
}

void CShopping::IncrementStat(int32 statIndex, int32 change)
{
    if (statIndex == -1)
        return;

    int32 stat = GetStatFromChangingStatIndex(statIndex);
    IncrementStat2(stat, change);
}

void CShopping::IncrementStat2(int32 stat, int32 change)
{
    if (stat == -1)
        return;

    switch (stat)
    {
    case 66:
    case 80:
        change *= 10;
        break;
    }

    CStats::ModifyStat(stat, change);
}

void CShopping::UpdateStats(int32 index, bool bIncrement)
{
    if (bIncrement)
    {
        IncrementStat(ms_statModifiers[index].stat1, ms_statModifiers[index].stat1Change);
        IncrementStat(ms_statModifiers[index].stat2, ms_statModifiers[index].stat2Change);
    }
    else
    {
        IncrementStat(ms_statModifiers[index].stat1, -ms_statModifiers[index].stat1Change);
        IncrementStat(ms_statModifiers[index].stat2, -ms_statModifiers[index].stat2Change);
    }
}

bool IsValidModForVehicle(uint32 modelId, CVehicle *pVehicle)
{
    CVehicleModelInfo *pVehicleModelInfo;
    CAtomicModelInfo *pModelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId);

    pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

    if (pModelInfo->GetIsReplacementUpgrade() && pModelInfo->GetUpgradeId() == CAR_WHEEL_RF)
    {
        int32 wheelClass = pVehicleModelInfo->GetWheelUpgradeClass();

        for (int32 i = 0; i < CVehicleModelInfo::GetNumWheelUpgrades(wheelClass); i++)
        {
            if (CVehicleModelInfo::GetWheelUpgrade(wheelClass, i) == modelId)
                return true;
        }
        return false;
    }
    else if (!pModelInfo->GetIsReplacementUpgrade() && pModelInfo->GetUpgradeId() == VEH_UPGRADE_STEREO)
    {
        if (pVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == AE_RADIO &&
            (pVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting != BASS_BOOST ||
             pVehicle->m_nVehicleFlags.bUpgradedStereo))
            return true;
        return false;
    }

    for (int32 i = 0; i < VEH_UPGRADE_MAX; i++)
    {
        if (pVehicleModelInfo->GetVehicleUpgrade(i) == modelId)
            return true;
    }

    return false;
}

static void BuyCarMod(uint32 modelId)
{
    CVehicle *pVehicle = FindPlayerVehicle(-1, false);
    CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
    CAtomicModelInfo *pModelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId);

    pVehicle->AddVehicleUpgrade(modelId);

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pCar = (CAutomobile *)pVehicle;
        int32 comp;

        if (pModelInfo->GetIsReplacementUpgrade())
            comp = pModelInfo->GetUpgradeId();
        else
            comp = pVehicleModelInfo->GetUpgradeDescriptor((VehicleUpgradePosn)pModelInfo->GetUpgradeId()).parentCompId;

        switch (comp)
        {
        case CAR_WHEEL_RF:  // the wheels' replacement upgrade (CVehicle::AddVehicleUpgrade puts it on all four)
            pCar->FixTyre(FRONT_LEFT_WHEEL);
            pCar->FixTyre(FRONT_RIGHT_WHEEL);
            pCar->FixTyre(REAR_LEFT_WHEEL);
            pCar->FixTyre(REAR_RIGHT_WHEEL);
            break;
        case CAR_BUMPFRONT:
            pCar->FixPanel(CAR_BUMPFRONT, FRONT_BUMPER);
            break;
        case CAR_BUMPREAR:
            pCar->FixPanel(CAR_BUMPREAR, REAR_BUMPER);
            break;
        case CAR_BONNET:
            pCar->FixDoor(CAR_BONNET, BONNET);
            break;
        case CAR_BOOT:
            pCar->FixDoor(CAR_BOOT, BOOT);
            break;
        }
    }
}

void CShopping::Buy(uint32 key, int32 extraInfo)
{
    int32 index = FindItem(key);
    int32 keyIndex = GetItemIndex(ms_prices[index].key);
    CPlayerPed *pPlayer = CWorld::Players[CWorld::PlayerInFocus].pPed;
    CPedClothesDesc *pOldClothes = pPlayer->GetPlayerData()->m_pClothes;
    int32 level;
    uint32 oldKey;

    if (gClothesHaveBeenStored)
        pOldClothes = &gStoredClothesState;

    int32 price = GetPrice(key);
    CWorld::Players[CWorld::PlayerInFocus].Score -= price;
    UpdateStats(keyIndex, true);
    CStats::ModifyStat(TOTAL_SHOPPING_BUDGET, price);

    ms_bHasBought[keyIndex] = true;

    switch (ms_priceSectionLoaded)
    {
    case CarModsPrices:
        CStats::ModifyStat(CAR_MOD_BUDGET, price);
        BuyCarMod(key);
        break;
    case CarPaintJobPrices:
        CStats::ModifyStat(CAR_MOD_BUDGET, price);
        break;
    case ClothesPrices:
    {
        CStats::ModifyStat(FASHION_BUDGET, price);

        oldKey = pOldClothes->GetTexture(ms_prices[index].clothes.type);
        if (oldKey)
            UpdateStats(GetItemIndex(oldKey), false);

        pPlayer->GetPlayerData()->m_pClothes->SetTextureAndModel(key, ms_prices[index].clothes.modelKey,
                                                                 ms_prices[index].clothes.type);

        int32 modelType = CClothes::GetTextureDependency(ms_prices[index].clothes.type);
        switch (modelType)
        {
        case CLOTHES_SHIRT:
        case CLOTHES_HEAD:
        case CLOTHES_TROUSERS:
        case CLOTHES_GLASSES:
        case CLOTHES_HAT:
            FindPlayerWanted(-1)->ClearWantedLevelAndGoOnParole();
            break;
        }
        break;
    }
    case HaircutPrices:
        CStats::ModifyStat(HAIRDRESSING_BUDGET, price);

        oldKey = pOldClothes->GetTexture(ms_prices[index].clothes.type);
        if (oldKey)
            UpdateStats(GetItemIndex(oldKey), false);

        pPlayer->GetPlayerData()->m_pClothes->SetTextureAndModel(key, ms_prices[index].clothes.modelKey,
                                                                 ms_prices[index].clothes.type);
        FindPlayerWanted(-1)->ClearWantedLevelAndGoOnParole();
        break;
    case TattoosPrices:
        CStats::ModifyStat(TATTOO_BUDGET, price);
        pPlayer->GetPlayerData()->m_pClothes->SetTextureAndModel(key, 0, ms_prices[index].tattoos.type1);
        break;
    case GiftsPrices:
        pPlayer->GiveWeapon(WEAPONTYPE_FLOWERS, 0, false);
        break;
    case FoodPrices:
        CStats::ModifyStat(MEALS_EATEN, 1.0f);
        CStats::ModifyStat(FOOD_BUDGET, price);
        break;
    case WeaponsPrices:
        CStats::ModifyStat(WEAPON_BUDGET, price);

        if (key == WEAPONTYPE_ARMOUR)
        {
            pPlayer->m_nArmour = CWorld::Players[CWorld::PlayerInFocus].MaxArmour;
        }
        else
        {
            pPlayer->GiveWeapon((eWeaponType)key, ms_prices[index].weapon.ammo, false);
            pPlayer->SetCurrentWeapon(pPlayer->GetWeaponSlot((eWeaponType)key));
        }
        break;
    }
}

void CShopping::SetCurrentProperty(CMultiBuilding *pProperty)
{
    gpCurrentProperty = pProperty;
}

void CShopping::StoreClothesState()
{
    CPlayerPed *pPlayer = CWorld::Players[CWorld::PlayerInFocus].pPed;
    gStoredClothesState = *pPlayer->GetPlayerData()->m_pClothes;
    gClothesHaveBeenStored = true;
}

void CShopping::RestoreClothesState()
{
    CPlayerPed *pPlayer = CWorld::Players[CWorld::PlayerInFocus].pPed;
    *pPlayer->GetPlayerData()->m_pClothes = gStoredClothesState;
    gClothesHaveBeenStored = false;
}

static int16 gStoredVehicleMods[15];
static int8 gComponentDamageState[MAX_CAR_NODES];

void CShopping::StoreVehicleMods()
{
    CVehicle *pVehicle = FindPlayerVehicle(-1, false);
    int32 i;

    for (i = 0; i < 15; i++)
        gStoredVehicleMods[i] = pVehicle->m_upgrades[i];

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pCar = (CAutomobile *)pVehicle;

        for (i = 0; i < MAX_CAR_NODES; i++)
        {
            switch (i)
            {
            case CAR_WHEEL_LF:
                gComponentDamageState[i] = pCar->Damage.GetWheelStatus(FRONT_LEFT_WHEEL);
                break;
            case CAR_WHEEL_LR:
                gComponentDamageState[i] = pCar->Damage.GetWheelStatus(REAR_LEFT_WHEEL);
                break;
            case CAR_WHEEL_RF:
                gComponentDamageState[i] = pCar->Damage.GetWheelStatus(FRONT_RIGHT_WHEEL);
                break;
            case CAR_WHEEL_RR:
                gComponentDamageState[i] = pCar->Damage.GetWheelStatus(REAR_RIGHT_WHEEL);
                break;
            case CAR_BUMPFRONT:
                gComponentDamageState[i] = pCar->Damage.GetPanelStatus(FRONT_BUMPER);
                break;
            case CAR_BUMPREAR:
                gComponentDamageState[i] = pCar->Damage.GetPanelStatus(REAR_BUMPER);
                break;
            case CAR_BONNET:
                gComponentDamageState[i] = pCar->Damage.GetDoorStatus(BONNET);
                break;
            case CAR_BOOT:
                gComponentDamageState[i] = pCar->Damage.GetDoorStatus(BOOT);
                break;
            default:
                gComponentDamageState[i] = 0;
                break;
            }
        }
    }
}

void CShopping::RestoreVehicleMods()
{
    CVehicle *pVehicle = FindPlayerVehicle(-1, false);
    int32 i;

    for (i = 0; i < 15; i++)
    {
        if (pVehicle->m_upgrades[i] != -1)
            pVehicle->RemoveVehicleUpgrade(pVehicle->m_upgrades[i]);

        pVehicle->m_upgrades[i] = gStoredVehicleMods[i];
        if (pVehicle->m_upgrades[i] != -1)
            CStreaming::RequestVehicleUpgrade(pVehicle->m_upgrades[i], STRFLAG_FORCE_LOAD | STRFLAG_DONTDELETE);
    }

    CStreaming::LoadAllRequestedModels(false);

    pVehicle->SetupUpgradesAfterLoad();

    for (int32 i = 0; i < 15; i++)
    {
        if (gStoredVehicleMods[i] != -1)
            CStreaming::SetModelIsDeletable(gStoredVehicleMods[i]);
    }

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pCar = (CAutomobile *)pVehicle;

        for (int32 i = 0; i < MAX_CAR_NODES; i++)
        {
            switch (i)
            {
            case CAR_WHEEL_LF:
                if (gComponentDamageState[i] > 0)
                    pCar->Damage.SetWheelStatus(FRONT_LEFT_WHEEL, gComponentDamageState[i]);
                break;
            case CAR_WHEEL_LR:
                if (gComponentDamageState[i] > 0)
                    pCar->Damage.SetWheelStatus(REAR_LEFT_WHEEL, gComponentDamageState[i]);
                break;
            case CAR_WHEEL_RF:
                if (gComponentDamageState[i] > 0)
                    pCar->Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, gComponentDamageState[i]);
                break;
            case CAR_WHEEL_RR:
                if (gComponentDamageState[i] > 0)
                    pCar->Damage.SetWheelStatus(REAR_RIGHT_WHEEL, gComponentDamageState[i]);
                break;
            case CAR_BUMPFRONT:
                if (gComponentDamageState[i] > 0)
                {
                    pCar->Damage.SetPanelStatus(FRONT_BUMPER, gComponentDamageState[i]);
                    pCar->SetPanelDamage(FRONT_BUMPER, true);
                }
                break;
            case CAR_BUMPREAR:
                if (gComponentDamageState[i] > 0)
                {
                    pCar->Damage.SetPanelStatus(REAR_BUMPER, gComponentDamageState[i]);
                    pCar->SetPanelDamage(REAR_BUMPER, true);
                }
                break;
            case CAR_BONNET:
                if (gComponentDamageState[i] > 0)
                {
                    pCar->Damage.SetDoorStatus(BONNET, gComponentDamageState[i]);
                    pCar->SetDoorDamage(BONNET, true);
                }
                break;
            case CAR_BOOT:
                if (gComponentDamageState[i] > 0)
                {
                    pCar->Damage.SetDoorStatus(BOOT, gComponentDamageState[i]);
                    pCar->SetDoorDamage(BOOT, true);
                }
                break;
            }
        }
    }
}

bool CShopping::HasPlayerBought(uint32 key)
{
    int32 index = GetItemIndex(key);

    return ms_bHasBought[index];
}

void CShopping::SetPlayerHasBought(uint32 key)
{
    int32 index = GetItemIndex(key);

    ms_bHasBought[index] = true;
}
