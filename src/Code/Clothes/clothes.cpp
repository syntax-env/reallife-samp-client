#include "clothes.h"
#include "ClothesBuilder.h"
#include "../Animation/AnimBlendAssocGroup.h"
#include "../Animation/RpAnimBlend.h"
#include "../Animation/AnimManager.h"
#include "../Core/FileLoader.h"
#include "../Core/KeyGen.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/fileMgr.h"
#include "../Core/player.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/TxdStore.h"
#include "../Task/Task.h"
#include <stdlib.h>
#include <string.h>

uint32 CClothes::ms_clothesRules[600];
uint32 CClothes::ms_numRuleTags;
int32 CClothes::ms_clothesImageId;
static CPedClothesDesc gOldClothesState;

CPedClothesDesc::CPedClothesDesc()
{
    Initialise();
}

void CPedClothesDesc::Initialise()
{
    int32 i;

    for (i = 0; i < CLOTHES_MAX_MODELS; i++)
        modelsKeyArray[i] = 0;
    for (i = 0; i < CLOTHES_MAX_TEXTURES; i++)
        texturesKeyArray[i] = 0;
    m_fatStat = 0.0f;
    m_strengthStat = 0.0f;
}

void CPedClothesDesc::SetTextureAndModel(uint32 tex, uint32 model, int32 texType)
{
    int32 modelType = CClothes::GetTextureDependency(texType);
    texturesKeyArray[texType] = tex;
    if (modelType != CLOTHES_MAX_MODELS)
        modelsKeyArray[modelType] = model;
}

void CPedClothesDesc::SetTextureAndModel(const char *pTex, const char *pModel, int32 texType)
{
    uint32 tex = 0;
    uint32 model = 0;

    if (pTex)
        tex = CKeyGen::GetUppercaseKey(pTex);
    if (pModel)
        model = CKeyGen::GetUppercaseKey(pModel);
    SetTextureAndModel(tex, model, texType);
}

void CPedClothesDesc::SetModel(uint32 model, int32 modelType)
{
    modelsKeyArray[modelType] = model;
}

void CPedClothesDesc::SetModel(const char *pModel, int32 modelType)
{
    uint32 model = 0;

    if (pModel)
        model = CKeyGen::GetUppercaseKey(pModel);
    SetModel(model, modelType);
}

bool CPedClothesDesc::GetIsWearingBalaclava()
{
    return GetModel(CLOTHES_EXTRA1) == CKeyGen::GetUppercaseKey("balaclava");
}

bool CPedClothesDesc::HasVisibleNewHairCut(int nType)
{
    if (GetIsWearingBalaclava())
        return false;
    if (GetModel(CLOTHES_HEAD) == CKeyGen::GetUppercaseKey("head"))
        return false;
    if (GetModel(CLOTHES_HAT) != 0)
        return false;
    if (nType == 1 && GetModel(CLOTHES_HEAD) != CKeyGen::GetUppercaseKey("afro"))
        return false;
    return true;
}

bool CPedClothesDesc::HasVisibleTattoo()
{
    return texturesKeyArray[CLOTHES_TEX_TATTOOS1] != 0 || texturesKeyArray[CLOTHES_TEX_TATTOOS2] != 0 ||
           texturesKeyArray[CLOTHES_TEX_TATTOOS3] != 0 || texturesKeyArray[CLOTHES_TEX_TATTOOS4] != 0 ||
           texturesKeyArray[CLOTHES_TEX_TATTOOS5] != 0 || texturesKeyArray[CLOTHES_TEX_TATTOOS6] != 0 ||
           texturesKeyArray[CLOTHES_TEX_TATTOOS7] != 0 || texturesKeyArray[CLOTHES_TEX_TATTOOS8] != 0 ||
           texturesKeyArray[CLOTHES_TEX_TATTOOS9] != 0;
}

void SetFatStat(float fat)
{
    CStats::SetStatValue(FAT, fat);
    CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
}

void SetMuscleStat(float muscle)
{
    CStats::SetStatValue(BODY_MUSCLE, muscle);
    CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
}

void TryClothes(const char *pTex, const char *pModel, const char *pSection)
{
    CPlayerPedData *pData = CWorld::Players[0].pPed->GetPlayerData();

    if (!strcmp(pTex, "-"))
        pTex = NULL;
    if (!strcmp(pModel, "-"))
        pModel = NULL;
    if (!strcmp(pSection, "torso"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_SHIRT);
    if (!strcmp(pSection, "legs"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_TROUSERS);
    if (!strcmp(pSection, "feet"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_SHOES);
    if (!strcmp(pSection, "head"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_HEAD);
    if (!strcmp(pSection, "necklace"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_NECKLACE);
    if (!strcmp(pSection, "watch"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_WATCH);
    if (!strcmp(pSection, "glasses"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_GLASSES);
    if (!strcmp(pSection, "hat"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_HAT);
    if (!strcmp(pSection, "extra1"))
        pData->m_pClothes->SetTextureAndModel(pTex, pModel, CLOTHES_TEX_EXTRA1);
    CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
}

void TryTattoo(const char *pTex, const char *pTattoo)
{
    CPlayerPedData *pData = CWorld::Players[0].pPed->GetPlayerData();

    if (!strcmp(pTex, "-"))
        pTex = NULL;
    int32 tattoo = atoi(pTattoo);
    if (tattoo < 1 || tattoo > 8)
        return;

    pData->m_pClothes->SetTextureAndModel(pTex, NULL, tattoo + CLOTHES_TEX_TATTOOS1 - 1);
    CClothes::RebuildPlayer(CWorld::Players[0].pPed, false);
}

int32 GetClothesModelFromName(const char *pName)
{
    if (!strcmp(pName, "torso"))
        return CLOTHES_SHIRT;
    if (!strcmp(pName, "head"))
        return CLOTHES_HEAD;
    if (!strcmp(pName, "hands"))
        return CLOTHES_HANDS;
    if (!strcmp(pName, "legs"))
        return CLOTHES_TROUSERS;
    if (!strcmp(pName, "feet"))
        return CLOTHES_SHOES;
    if (!strcmp(pName, "necklace"))
        return CLOTHES_NECKLACE;
    if (!strcmp(pName, "watch"))
        return CLOTHES_WATCH;
    if (!strcmp(pName, "glasses"))
        return CLOTHES_GLASSES;
    if (!strcmp(pName, "hat"))
        return CLOTHES_HAT;
    if (!strcmp(pName, "extra1"))
        return CLOTHES_EXTRA1;
    return CLOTHES_SHIRT;
}

void CClothes::Init()
{
    for (int32 i = 0; i < CLOTHES_MAX_TEXTURES; i++)
        gOldClothesState.SetTextureAndModel(0xffffffff, 0xffffffff, i);
    ms_numRuleTags = 0;
    ms_clothesImageId = CStreaming::AddImageToList("TEXDB\\PLAYER.IMG", false);
    LoadClothesFile();
}

void CClothes::LoadClothesFile()
{
    // the original declares the enum here (the DWARF's CClothes::LoadClothesFile::ClothesLoadingState)
    enum ClothesLoadingState
    {
        LOADING_NOTHING,
        LOADING_RULES,
    };
    ClothesLoadingState loadingState = LOADING_NOTHING;
    char *pLine;
    static const char whitespace[] = " \t,";
    u_native fd;
    char *pToken1;
    char *pToken2;
    char *pToken3;
    char *pToken4;
    int32 rule;

    ms_numRuleTags = 0;
    fd = CFileMgr::OpenFile("DATA\\CLOTHES.DAT", "r");

    while ((pLine = CFileLoader::LoadLine(fd)) != NULL)
    {
        if (*pLine == '\0' || *pLine == '#')
            continue;

        if (loadingState == LOADING_NOTHING)
        {
            if (!strncmp("rule", pLine, 4))
                loadingState = LOADING_RULES;
        }
        else if (!strncmp("end", pLine, 3))
        {
            loadingState = LOADING_NOTHING;
        }
        else
        {
            pToken1 = strtok(pLine, whitespace);
            if (pToken1)
            {
                if (!strcasecmp(pToken1, "cuts"))
                    rule = CUTSCENE_REPLACE;
                else if (!strcasecmp(pToken1, "setc"))
                    rule = CLOTHES_REPLACE;
                else if (!strcasecmp(pToken1, "tex"))
                    rule = CLOTHES_TEXTURE;
                else if (!strcasecmp(pToken1, "hide"))
                    rule = HIDE_CLOTHES;
                else if (!strcasecmp(pToken1, "ignore"))
                    rule = IGNORE_ADD;
                else if (!strcasecmp(pToken1, "endignore"))
                    rule = IGNORE_REMOVE;
                else if (!strcasecmp(pToken1, "exclusive"))
                    rule = EXCLUSIVE_ADD;
                else if (!strcasecmp(pToken1, "endexclusive"))
                    rule = EXCLUSIVE_REMOVE;

                ms_clothesRules[ms_numRuleTags++] = rule;

                pToken2 = strtok(NULL, whitespace);
                pToken3 = strtok(NULL, whitespace);

                switch (rule)
                {
                case CUTSCENE_REPLACE:
                    ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken2);
                    ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken3);
                    break;
                case CLOTHES_REPLACE:
                    pToken4 = strtok(NULL, whitespace);
                    pToken1 = strtok(NULL, whitespace);
                    ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken2);
                    ms_clothesRules[ms_numRuleTags++] = GetClothesModelFromName(pToken3);
                    if (strcmp("-", pToken4))
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken4);
                    else
                        ms_clothesRules[ms_numRuleTags++] = 0;
                    if (strcmp("-", pToken1))
                        ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken1);
                    else
                        ms_clothesRules[ms_numRuleTags++] = 0;
                    break;
                case HIDE_CLOTHES:
                    ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken2);
                    ms_clothesRules[ms_numRuleTags++] = GetClothesModelFromName(pToken3);
                    break;
                case CLOTHES_TEXTURE:
                    ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken2);
                    ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken3);
                    break;
                case IGNORE_REMOVE:
                case IGNORE_ADD:
                case EXCLUSIVE_REMOVE:
                case EXCLUSIVE_ADD:
                    ms_clothesRules[ms_numRuleTags++] = CKeyGen::GetUppercaseKey(pToken2);
                    break;
                }
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

void CClothes::RebuildCutscenePlayer(CPlayerPed *pPlayer, int32 modelId)
{
    pPlayer->GetPlayerData()->m_pClothes->SetFatStat(CStats::GetStatValue(FAT));
    pPlayer->GetPlayerData()->m_pClothes->SetStrengthStat(CStats::GetStatValue(BODY_MUSCLE));
    ConstructPedModel(modelId, *pPlayer->GetPlayerData()->m_pClothes, NULL, true);
}

void CClothes::RebuildPlayer(CPlayerPed *pPlayer, bool bForReplay)
{
    CAnimBlendAssociation *pAnims = RpAnimBlendClumpExtractAssociations((RpClump *)pPlayer->GetRwObject());

    CTask *pTask = pPlayer->GetPedIntelligence()->GetTaskSecondaryIK();
    if (pTask)
        pTask->MakeAbortable(pPlayer, CTask::ABORT_PRIORITY_IMMEDIATE, NULL);

    pPlayer->DeleteRwObject();
    CWorld::Remove(pPlayer);

    if (!bForReplay)
    {
        pPlayer->GetPlayerData()->m_pClothes->SetFatStat(CStats::GetStatValue(FAT));
        pPlayer->GetPlayerData()->m_pClothes->SetStrengthStat(CStats::GetStatValue(BODY_MUSCLE));
    }

    ConstructPedModel(pPlayer->GetModelIndex(), *pPlayer->GetPlayerData()->m_pClothes, &gOldClothesState, false);
    pPlayer->Dress();
    RpAnimBlendClumpGiveAssociations((RpClump *)pPlayer->GetRwObject(), pAnims);
    gOldClothesState = *pPlayer->GetPlayerData()->m_pClothes;
}

void CClothes::RebuildPlayerIfNeeded(CPlayerPed *pPlayer)
{
    if (pPlayer->GetPlayerData()->m_pClothes->GetFatStat() != CStats::GetStatValue(FAT) ||
        pPlayer->GetPlayerData()->m_pClothes->GetStrengthStat() != CStats::GetStatValue(BODY_MUSCLE))
        RebuildPlayer(pPlayer, false);
}

void CClothes::ConstructPedModel(uint32 modelId, CPedClothesDesc &clothesDesc, const CPedClothesDesc *pOldClothesDesc,
                                 bool bCutsceneVersion)
{
    CTimer::Suspend();

    CPedModelInfo *pPedModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(modelId);
    CClumpModelInfo *pBonesModelInfo = pPedModelInfo;
    RpClump *pBonesClump = pBonesModelInfo->GetClump();
    RwTexDictionary *pTxd = CTxdStore::GetTxd(pPedModelInfo->GetTexDictionary());
    if (pTxd == NULL)
    {
        pTxd = RwTexDictionaryCreate();
        CTxdStore::SetTxd(pPedModelInfo->GetTexDictionary(), pTxd);
    }

    RpClump *pPedClump =
        CClothesBuilder::CreateSkinnedClump(pBonesClump, pTxd, clothesDesc, pOldClothesDesc, bCutsceneVersion);
    if (pPedClump)
    {
        RequestMotionGroupAnims();
        pPedModelInfo->AddTexDictionaryRef();
        pPedModelInfo->DeleteRwObject();
        pPedModelInfo->SetClump(pPedClump);
        pPedModelInfo->RemoveTexDictionaryRef();
        CStreaming::LoadAllRequestedModels(true);
    }

    CTimer::Resume();
}

void CClothes::RequestMotionGroupAnims()
{
    AssocGroupId grpId = GetPlayerMotionGroupToLoad();
    int32 fatAnimBlockId = CAnimManager::GetAnimationBlockIndex("fat");
    int32 muscleAnimBlockId = CAnimManager::GetAnimationBlockIndex("muscular");

    switch (grpId)
    {
    case ANIM_PLAYER_FAT_PED:
        CStreaming::RequestAnimations(fatAnimBlockId, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
        CStreaming::SetAnimationsAreDeletable(muscleAnimBlockId);
        break;
    case ANIM_PLAYER_MUSCLE_PED:
        CStreaming::RequestAnimations(muscleAnimBlockId, STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
        CStreaming::SetAnimationsAreDeletable(fatAnimBlockId);
        break;
    default:
        CStreaming::SetAnimationsAreDeletable(muscleAnimBlockId);
        CStreaming::SetAnimationsAreDeletable(fatAnimBlockId);
        break;
    }
}

ePlayerClothesModels CClothes::GetTextureDependency(int32 tex)
{
    switch (tex)
    {
    case CLOTHES_TEX_SHIRT:
        return CLOTHES_SHIRT;
    case CLOTHES_TEX_HEAD:
        return CLOTHES_HEAD;
    case CLOTHES_TEX_TROUSERS:
        return CLOTHES_TROUSERS;
    case CLOTHES_TEX_SHOES:
        return CLOTHES_SHOES;
    case CLOTHES_TEX_NECKLACE:
        return CLOTHES_NECKLACE;
    case CLOTHES_TEX_WATCH:
        return CLOTHES_WATCH;
    case CLOTHES_TEX_GLASSES:
        return CLOTHES_GLASSES;
    case CLOTHES_TEX_HAT:
        return CLOTHES_HAT;
    case CLOTHES_TEX_EXTRA1:
        return CLOTHES_EXTRA1;
    default:
        return CLOTHES_MAX_MODELS;
    }
}

ePlayerClothesTextures CClothes::GetDependentTexture(int32 model)
{
    switch (model)
    {
    case CLOTHES_SHIRT:
        return CLOTHES_TEX_SHIRT;
    case CLOTHES_HEAD:
        return CLOTHES_TEX_HEAD;
    case CLOTHES_TROUSERS:
        return CLOTHES_TEX_TROUSERS;
    case CLOTHES_SHOES:
        return CLOTHES_TEX_SHOES;
    case CLOTHES_NECKLACE:
        return CLOTHES_TEX_NECKLACE;
    case CLOTHES_WATCH:
        return CLOTHES_TEX_WATCH;
    case CLOTHES_GLASSES:
        return CLOTHES_TEX_GLASSES;
    case CLOTHES_HAT:
        return CLOTHES_TEX_HAT;
    case CLOTHES_EXTRA1:
        return CLOTHES_TEX_EXTRA1;
    default:
        return CLOTHES_MAX_TEXTURES;
    }
}

AssocGroupId CClothes::GetDefaultPlayerMotionGroup()
{
    AssocGroupId groupId = GetPlayerMotionGroupToLoad();
    if (groupId != ANIM_PLAYER_PED && (CAnimManager::GetAnimBlendAssoc(groupId)->GetAnimBlock() == NULL ||
                                       !CAnimManager::GetAnimBlendAssoc(groupId)->GetAnimBlock()->m_loaded))
        groupId = ANIM_PLAYER_PED;
    return groupId;
}

AssocGroupId CClothes::GetPlayerMotionGroupToLoad()
{
    if (CStats::GetStatValue(FAT) > 500.0f && CStats::GetStatValue(BODY_MUSCLE) < CStats::GetStatValue(FAT))
        return ANIM_PLAYER_FAT_PED;
    if (CStats::GetStatValue(BODY_MUSCLE) > 500.0f)
        return ANIM_PLAYER_MUSCLE_PED;
    return ANIM_PLAYER_PED;
}
