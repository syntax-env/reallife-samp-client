#include "CutsceneMgr.h"
#include "AnimBlendAssocGroup.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendSequence.h"
#include "List.h"
#include "RpAnimBlend.h"
#include "../Collision/ColModel.h"
#include "../Collision/TempColModels.h"
#include "../Core/Camera.h"
#include "../Core/Directory.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/fileMgr.h"
#include "../Control/carctrl.h"
#include "../Peds/population.h"
#include "../Text/messages.h"
#include "AnimManager.h"
#include "../Core/Wanted.h"
#include "../Task/TaskCarAccessories.h"
#include "../../RWMBR/SDK/src/plcore/rwstring.h"
#include "../Core/TimeCycle.h"
#include "../Core/Pad.h"
#include "../Renderer/rubbish.h"
#include "../Buildings/IplStore.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Control/script.h"
#include "../Text/text.h"
#include "../Effects/fxSystem.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include "../Core/Debug.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../RwStuff/handy.h"
#include "../../RWMBR/SDK/plugin/hanim/rphanim.h"
#include "../Core/player.h"
#include "../FrontEnd/hud.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/PlayerPed.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/Streaming.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Core/ModelIds.h"

typedef struct
{
    const char *pName;
    int32 id;
} AudioTrackNameIdAssoc;

RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump);
CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump);
AnimBlendFrameData *RpAnimBlendClumpFindFrame(RpClump *pClump, const char *pName);

char CCutsceneMgr::ms_cutsceneName[8];
CAnimBlendAssocGroup CCutsceneMgr::ms_cutsceneAssociations;
int32 CCutsceneMgr::ms_cutscenePlayStatus;
float CCutsceneMgr::ms_cutsceneTimer;
CVector CCutsceneMgr::ms_cutsceneOffset;
int32 CCutsceneMgr::ms_numCutsceneObjs;
CObject *CCutsceneMgr::ms_pCutsceneObjects[50];
int32 CCutsceneMgr::ms_numLoadObjectNames;
char CCutsceneMgr::ms_cLoadObjectName[50][32];
char CCutsceneMgr::ms_cLoadAnimName[50][32];
int32 CCutsceneMgr::ms_iModelIndex[50];
int32 CCutsceneMgr::ms_numTextOutput;
int32 CCutsceneMgr::ms_currTextOutput;
char CCutsceneMgr::ms_cTextOutput[64][8];
int32 CCutsceneMgr::ms_iTextStartTime[64];
int32 CCutsceneMgr::ms_iTextDuration[64];
char CCutsceneMgr::ms_aUncompressedCutsceneAnims[8][32];
int32 CCutsceneMgr::ms_numUncompressedCutsceneAnims;
int32 CCutsceneMgr::ms_iAttachObjectToBone[50][3];
bool CCutsceneMgr::ms_bRepeatObject[50];
int32 CCutsceneMgr::ms_numAttachObjectToBones;
CEntity *CCutsceneMgr::ms_pHiddenEntities[50];
int32 CCutsceneMgr::ms_iNumHiddenEntities;
CutsceneRemove CCutsceneMgr::ms_crToHideItems[50];
CutscenePEffect CCutsceneMgr::ms_pParticleEffects[8];
int32 CCutsceneMgr::ms_iNumParticleEffects;
Int32 CCutsceneMgr::m_PrevExtraColour;
bool CCutsceneMgr::m_PrevExtraColourOn;
float CCutsceneMgr::m_fPrevPedDensity;
float CCutsceneMgr::m_fPrevCarDensity;

static bool g_bCutSceneFinishing;
static bool bCameraAvailable;

// how long before the cutscene camera's spline ends Update_overlay starts the fade out (ms)
const int32 g_iPreFadeOutTime = 1000;

static AudioTrackNameIdAssoc musicNameIdAssoc[] = {
    {"BCESAR2", 626}, {"BCESAR4", 627}, {"BCESA4W", 628}, {"BCESAR5", 629}, {"BCESA5W", 630}, {"BCRAS1", 631},
    {"BCRAS2", 632},  {"BHILL1", 633},  {"BHILL2", 634},  {"BHILL3a", 635}, {"BHILL3b", 636}, {"BHILL3c", 637},
    {"BHILL5a", 638}, {"BHILL5b", 639}, {"CAS_1a", 640},  {"CAS_1b", 642},  {"CAS_2", 643},   {"CAS_3", 644},
    {"CAS_4a", 645},  {"CAS_4b", 646},  {"CAS_4c", 647},  {"CAS_5a", 648},  {"CAS_6a", 649},  {"CAS6b_1", 650},
    {"CAS6b_2", 651}, {"CAS_7b", 652},  {"CAS_9a1", 653}, {"CAS_9a2", 654}, {"CAS_11a", 641}, {"CAT_1", 655},
    {"CAT_2", 656},   {"CAT_3", 657},   {"CAT_4", 658},   {"CESAR1A", 659}, {"CESAR2A", 660}, {"CRASH1A", 661},
    {"CRASH2A", 662}, {"CRASH3A", 663}, {"CRASHV1", 664}, {"CRASv2a", 665}, {"CRASv2b", 666}, {"D10_ALT", 667},
    {"D8_ALT", 668},  {"DESERT1", 671}, {"DESERT2", 672}, {"DESERT3", 673}, {"DESERT4", 674}, {"DESERT6", 675},
    {"DESERT8", 676}, {"DESERT9", 677}, {"DES_10A", 678}, {"DES_10B", 679}, {"DOC_2", 680},   {"EPILOG", 681},
    {"FARL_2A", 682}, {"FARL_3A", 683}, {"FARL_3B", 684}, {"FARL_4A", 685}, {"FARL_5A", 686}, {"FINAL1A", 687},
    {"FINAL2A", 688}, {"FINAL2B", 689}, {"GARAG1B", 690}, {"GARAG1C", 691}, {"GARAG3A", 692}, {"GROVE1a", 693},
    {"GROVE1b", 694}, {"GROVE1c", 695}, {"GROVE2", 696},  {"HEIST1a", 697}, {"HEIST2a", 698}, {"HEIST4a", 699},
    {"HEIST5a", 700}, {"HEIST6a", 701}, {"HEIST8a", 702}, {"INTRO1A", 703}, {"INTRO1B", 704}, {"INTRO2A", 705},
    {"PROLOG1", 706}, {"PROLOG2", 707}, {"PROLOG3", 708}, {"RIOT_1a", 709}, {"RIOT_1b", 710}, {"RIOT_2", 711},
    {"RIOT_4a", 712}, {"RIOT_4b", 713}, {"RIOT_4c", 714}, {"RIOT_4d", 715}, {"RIOT4e1", 716}, {"RIOT4e2", 717},
    {"RYDER1A", 718}, {"RYDER2A", 719}, {"RYDER3A", 720}, {"SCRASH1", 721}, {"SCRASH2", 722}, {"SMOKE1A", 723},
    {"SMOKE1B", 724}, {"SMOKE2A", 725}, {"SMOKE2B", 726}, {"SMOKE3A", 727}, {"SMOKE4A", 728}, {"STEAL_1", 729},
    {"STEAL_2", 730}, {"STEAL_4", 731}, {"STEAL_5", 732}, {"STRAP1A", 733}, {"STRAP2A", 734}, {"STRAP3A", 735},
    {"STRAP4A", 736}, {"STRP4B1", 737}, {"STRP4B2", 738}, {"SWEET1A", 739}, {"SWEET1B", 740}, {"SWEET1C", 741},
    {"SWEET2A", 742}, {"SWEET2B", 743}, {"SWEET3A", 744}, {"SWEET3B", 745}, {"SWEET4A", 746}, {"SWEET5A", 747},
    {"SWEET6A", 748}, {"SWEET6B", 749}, {"SWEET7A", 750}, {"SYND_2A", 751}, {"SYND_2B", 752}, {"SYND_3A", 753},
    {"SYND_4A", 754}, {"SYND_4B", 755}, {"SYND_7", 756},  {"TRUTH_1", 758}, {"TRUTH_2", 757}, {"W2_ALT", 759},
    {"WOOZI1A", 761}, {"WOOZI1B", 762}, {"WOOZIE2", 760}, {"WOOZIE4", 763}, {"ZERO_1", 764},  {"ZERO_2", 765},
    {"ZERO_4", 766},  {"DATE1a", 670},  {"DATE1b", 669},  {"DATE2a", 670},  {"DATE2b", 669},  {"DATE3a", 670},
    {"DATE3b", 669},  {"DATE4a", 670},  {"DATE4b", 669},  {"DATE5a", 670},  {"DATE5b", 669},  {"DATE6a", 670},
    {"DATE6b", 669},  {NULL, 0},
};

Int16 FindCutsceneAudioTrackId(const char *pName)
{
    AudioTrackNameIdAssoc *pAssoc = musicNameIdAssoc;

    while (pAssoc->pName)
    {
        if (CGeneral::faststricmp(pName, pAssoc->pName) == 0)
            return pAssoc->id;
        pAssoc++;
    }
    return -1;
}

const char *GetNextLine(const char *p_cSource, char *p_cTarget, uint32 uMax)
{
    while (*p_cSource == '\n' || *p_cSource == '\r')
        p_cSource++;

    if (*p_cSource == '\0')
        return NULL;

    for (; *p_cSource != '\0' && *p_cSource != '\n' && *p_cSource != '\r'; p_cSource++, p_cTarget++)
        *p_cTarget = *p_cSource;
    *p_cTarget = '\0';

    return p_cSource;
}

// ms_iModelIndex's markers while LoadCutsceneData_preload reads the object list: the player ("csplay"), a model to
// look up or stream as a special model, or a repeat of the previous object (another animation for it); each becomes
// the object's model index
enum
{
    SPECIAL_UKNOWN,
    SPECIAL_CHAR,
    SPECIAL_MODEL,
    SPECIAL_REPEAT,
};

void CCutsceneMgr::LoadCutsceneData_preload()
{
    uint32 size, posn;
    RwStream *pStream;
    char *p_cTempData;
    const char *p_cTempCurr;
    char cTempLine[1024];
    int32 iSpecialCharIndex = 0;
    int32 iSpecialModelIndex;
    int32 i;

    if (CGeneral::faststricmp(ms_cutsceneName, "finale"))
    {
        Int16 TrackID = FindCutsceneAudioTrackId(ms_cutsceneName);

        if (TrackID != -1)
            AudioEngine.PreloadCutsceneTrack(TrackID, true);
    }

    for (i = MODEL_CUTOBJ01; i <= MODEL_CUTOBJ20; i++)
    {
        if (CModelInfo::GetModelInfo(i)->GetNumRefs() > 0)
            continue;

        if (CStreaming::HasModelLoaded(i))
            CStreaming::RemoveModel(i);

        CModelInfo::GetModelInfo(i)->SetModelName("&*%");
    }

    m_PrevExtraColour = CTimeCycle::m_ExtraColour;
    m_PrevExtraColourOn = CTimeCycle::m_bExtraColourOn;
    m_fPrevPedDensity = CPopulation::PedDensityMultiplier;
    m_fPrevCarDensity = CCarCtrl::CarDensityMultiplier;

    ms_cutsceneOffset = CVector(0.0f, 0.0f, 0.0f);

    ms_numTextOutput = 0;
    ms_currTextOutput = 0;
    ms_numLoadObjectNames = 0;
    ms_numUncompressedCutsceneAnims = 0;
    ms_numAttachObjectToBones = 0;
    ms_iNumHiddenEntities = 0;
    ms_iNumParticleEffects = 0;
    g_bCutSceneFinishing = false;

    for (i = 0; i < 8; i++)
        ms_aUncompressedCutsceneAnims[i][0] = '\0';

    for (i = 0; i < 50; i++)
        ms_iModelIndex[i] = 0;

    TheCamera.SetNearClipScript(0.1f);
    CRubbish::SetVisibility(false);

    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerPed->GetPlayerWanted()->ClearQdCrimes();

    pPlayerPed->m_nFlags.bIsVisible = false;
    pPlayerPed->ResetSprintEnergy();
    CPad::GetPad(0)->DisableControlsCutscenes();

    pPlayer->MakePlayerSafe(true, 10000.0f);

    sprintf(gString, "%s.CUT", ms_cutsceneName);

    if (ms_pCutsceneDir->FindItem(gString, posn, size) == false)
    {
        LoadCutsceneData_postload();
        return;
    }

    // the directory gives the file's position and size in 2048-byte sectors
    posn *= CDSTREAM_SECTOR_SIZE;
    size *= CDSTREAM_SECTOR_SIZE;

    p_cTempData = new char[size];

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, "ANIM\\CUTS.IMG");

    RwStreamSkip(pStream, posn);
    RwStreamRead(pStream, p_cTempData, size);
    RwStreamClose(pStream, NULL);

    p_cTempCurr = p_cTempData;

    // the section of the .CUT file being read: a section name line starts one, "end" closes it
    enum
    {
        LS_NOTHING,
        LS_INFO,
        LS_MODEL,
        LS_TEXT,
        LS_UNCOMPRESSED,
        LS_ATTACH,
        LS_REMOVE,
        LS_PEFFECT,
        LS_EXTRACOL,
    };

    bool bFoundExtraCol = false;
    uint32 loadState = LS_NOTHING;

    while ((p_cTempCurr = GetNextLine(p_cTempCurr, cTempLine, 1024)) != NULL)
    {
        if (CGeneral::faststrcmp(cTempLine, "end") == 0)
        {
            loadState = LS_NOTHING;
        }
        else
        {
            switch (loadState)
            {
            case LS_NOTHING:
                if (CGeneral::faststrcmp(cTempLine, "info") == 0)
                    loadState = LS_INFO;
                if (CGeneral::faststrcmp(cTempLine, "model") == 0)
                    loadState = LS_MODEL;
                if (CGeneral::faststrcmp(cTempLine, "text") == 0)
                    loadState = LS_TEXT;
                if (CGeneral::faststrcmp(cTempLine, "uncompress") == 0)
                    loadState = LS_UNCOMPRESSED;
                if (CGeneral::faststrcmp(cTempLine, "attach") == 0)
                    loadState = LS_ATTACH;
                if (CGeneral::faststrcmp(cTempLine, "remove") == 0)
                    loadState = LS_REMOVE;
                if (CGeneral::faststrcmp(cTempLine, "peffect") == 0)
                    loadState = LS_PEFFECT;
                if (CGeneral::faststrcmp(cTempLine, "extracol") == 0)
                    loadState = LS_EXTRACOL;
                break;
            case LS_EXTRACOL:
                if (bFoundExtraCol == false)
                {
                    int32 iExtraCol;
                    sscanf(cTempLine, "%d", &iExtraCol);

                    if (iExtraCol)
                    {
                        iExtraCol--;
                        CTimeCycle::StartExtraColour(iExtraCol, false);
                        bFoundExtraCol = true;
                    }
                }
                break;
            case LS_INFO:
                if (CGeneral::faststrncmp(cTempLine, "offset", 6) == 0)
                {
                    float fX, fY, fZ;

                    sscanf(&cTempLine[7], "%f %f %f", &fX, &fY, &fZ);

                    CPed *pPed = FindPlayerPed(-1);

                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                    {
                        CTaskSimpleCarSetPedOut taskSetPedOutCar(pPed->m_pMyVehicle, 0, true);
                        taskSetPedOutCar.SetIsWarpingPedOutOfCar();
                        taskSetPedOutCar.ProcessPed(pPed);
                    }

                    SetCutsceneOffset(CVector(fX, fY, fZ));

                    CIplStore::AddIplsNeededAtPosn(ms_cutsceneOffset);

                    CStreaming::SetLoadVehiclesInLoadScene(false);
                    CStreaming::LoadScene(CVector(fX, fY, fZ));
                    CStreaming::SetLoadVehiclesInLoadScene(true);
                }
                break;
            case LS_MODEL:
            {
                uint32 type;
                char cName[32];
                char cAnimName[32];

                char *p_cToken = strtok(cTempLine, " ,");
                sscanf(p_cToken, "%d", &type);

                p_cToken = strtok(NULL, " ,");
                strcpy(cName, p_cToken);

                p_cToken = strtok(NULL, " ,");

                rwstrlwr(cName);

                bool bFirst = true;

                while (p_cToken)
                {
                    cAnimName[0] = '\0';

                    strcpy(cAnimName, p_cToken);
                    rwstrlwr(cAnimName);

                    strcpy(ms_cLoadObjectName[ms_numLoadObjectNames], cName);
                    strcpy(ms_cLoadAnimName[ms_numLoadObjectNames], cAnimName);

                    if (bFirst)
                    {
                        ms_iModelIndex[ms_numLoadObjectNames] = SPECIAL_MODEL;
                        ms_bRepeatObject[ms_numLoadObjectNames] = false;
                    }
                    else
                    {
                        ms_bRepeatObject[ms_numLoadObjectNames] = true;
                        ms_iModelIndex[ms_numLoadObjectNames] = SPECIAL_REPEAT;
                    }

                    bFirst = false;

                    ms_numLoadObjectNames++;

                    p_cToken = strtok(NULL, " ,");
                }
                break;
            }
            case LS_TEXT:
            {
                uint32 begin, length;
                char cName[8];
                UInt8 loop;

                sscanf(cTempLine, "%d,%d,%s", &begin, &length, cName);

                loop = 0;
                while (loop < strlen(cName))
                {
                    if ((cName[loop] >= 'a') && (cName[loop] <= 'z'))
                        cName[loop] -= 32;

                    loop++;
                }

                strcpy(ms_cTextOutput[ms_numTextOutput], cName);
                ms_iTextStartTime[ms_numTextOutput] = begin;
                ms_iTextDuration[ms_numTextOutput] = length;

                ms_numTextOutput++;
                break;
            }
            case LS_UNCOMPRESSED:
            {
                char *p_cToken = strtok(cTempLine, " ,");
                LoadAnimationUncompressed(p_cToken);
                break;
            }
            case LS_ATTACH:
            {
                uint32 parent, child, boneid;

                sscanf(cTempLine, "%d,%d,%d", &parent, &child, &boneid);

                ms_iAttachObjectToBone[ms_numAttachObjectToBones][CUTS_ATTACH_PARENTID] = parent;
                ms_iAttachObjectToBone[ms_numAttachObjectToBones][CUTS_ATTACH_CHILDID] = child;
                ms_iAttachObjectToBone[ms_numAttachObjectToBones][CUTS_ATTACH_BONEID] = boneid;
                ms_numAttachObjectToBones++;
                break;
            }
            case LS_REMOVE:
            {
                char cObjectName[32];
                float fXPos, fYPos, fZPos;

                sscanf(cTempLine, "%f,%f,%f,%s", &fXPos, &fYPos, &fZPos, cObjectName);

                ms_crToHideItems[ms_iNumHiddenEntities].m_fX = fXPos;
                ms_crToHideItems[ms_iNumHiddenEntities].m_fY = fYPos;
                ms_crToHideItems[ms_iNumHiddenEntities].m_fZ = fZPos;
                strcpy(ms_crToHideItems[ms_iNumHiddenEntities].m_cObjectName, cObjectName);
                ms_iNumHiddenEntities++;
                break;
            }
            case LS_PEFFECT:
            {
                char cEffectName[32];
                char cItemAttach[32];

                memset(cEffectName, 0, sizeof(cEffectName));
                memset(cItemAttach, 0, sizeof(cItemAttach));

                int32 iStartTime, iDuration;
                int32 iObjectAttach;
                float fPosX, fPosY, fPosZ;
                float fDirX, fDirY, fDirZ;

                char *p_cToken = strtok(cTempLine, ",");
                strncpy(cEffectName, p_cToken, 31);
                p_cToken = strtok(NULL, ",");
                iStartTime = atoi(p_cToken);
                p_cToken = strtok(NULL, ",");
                iDuration = atoi(p_cToken);
                p_cToken = strtok(NULL, ",");
                iObjectAttach = atoi(p_cToken);
                p_cToken = strtok(NULL, ",");
                strncpy(cItemAttach, p_cToken, 31);

                p_cToken = strtok(NULL, ",");
                fPosX = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fPosY = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fPosZ = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fDirX = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fDirY = atof(p_cToken);
                p_cToken = strtok(NULL, ",");
                fDirZ = atof(p_cToken);

                ms_pParticleEffects[ms_iNumParticleEffects].mp_fxSystem = NULL;
                ms_pParticleEffects[ms_iNumParticleEffects].m_iStartTime = iStartTime;
                ms_pParticleEffects[ms_iNumParticleEffects].m_iDuration = iDuration;
                ms_pParticleEffects[ms_iNumParticleEffects].m_iObjectAttach = iObjectAttach;
                strcpy(ms_pParticleEffects[ms_iNumParticleEffects].m_cItemAttach, cItemAttach);
                ms_pParticleEffects[ms_iNumParticleEffects].m_fPosX = fPosX;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fPosY = fPosY;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fPosZ = fPosZ;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fDirX = fDirX;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fDirY = fDirY;
                ms_pParticleEffects[ms_iNumParticleEffects].m_fDirZ = fDirZ;
                ms_pParticleEffects[ms_iNumParticleEffects].m_bPlaying = false;
                ms_pParticleEffects[ms_iNumParticleEffects].m_bPlayed = false;

                strcpy(ms_pParticleEffects[ms_iNumParticleEffects].m_cEffectName, cEffectName);
                ms_iNumParticleEffects++;
                break;
            }
            }
        }
    }

    delete[] p_cTempData;

    if (bFoundExtraCol == false)
        CTimeCycle::StopExtraColour(false);

    for (i = 0; i < ms_numAppendObjectNames; i++)
    {
        strcpy(ms_cLoadObjectName[ms_numLoadObjectNames], ms_cAppendObjectName[i]);
        strcpy(ms_cLoadAnimName[ms_numLoadObjectNames], ms_cAppendAnimName[i]);
        ms_iModelIndex[ms_numLoadObjectNames] = SPECIAL_MODEL;

        ms_numLoadObjectNames++;
    }

    ms_numAppendObjectNames = 0;

    if (ms_numLoadObjectNames == 0)
    {
        LoadCutsceneData_postload();
        return;
    }

    iSpecialModelIndex = 0;

    for (i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (strcasecmp(ms_cLoadObjectName[i], "csplay") == 0)
        {
            ms_iModelIndex[i] = SPECIAL_CHAR;
        }
        else
            switch (ms_iModelIndex[i])
            {
            case SPECIAL_MODEL:
            {
                int32 index;
                if (CModelInfo::GetModelInfo(ms_cLoadObjectName[i], &index))
                {
                    ms_iModelIndex[i] = index;
                    CStreaming::RequestModel(index,
                                             STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                }
                else
                {
                    ms_iModelIndex[i] = iSpecialModelIndex + MODEL_CUTOBJ01;
                    CStreaming::RequestSpecialModel(ms_iModelIndex[i], ms_cLoadObjectName[i],
                                                    STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD |
                                                        STRFLAG_PRIORITY_LOAD);
                    iSpecialModelIndex++;

                    while (CStreaming::HasModelLoaded(iSpecialModelIndex + MODEL_CUTOBJ01))
                        iSpecialModelIndex++;
                }
                break;
            }
            case SPECIAL_REPEAT:
                ms_iModelIndex[i] = ms_iModelIndex[i - 1];
                break;
            }
    }

    CStreaming::LoadAllRequestedModels(true);

    ms_cutsceneLoadStatus = CUTS_LOADING;
}

void CCutsceneMgr::HideRequestedObjects()
{
    int32 iIndex;
    int16 iNumFound;
    CEntity *pFoundEnties[32];
    int32 iNumToRemove = ms_iNumHiddenEntities;

    ms_iNumHiddenEntities = 0;

    for (int32 i = 0; i < iNumToRemove; i++)
    {
        if (CModelInfo::GetModelInfo(ms_crToHideItems[i].m_cObjectName, &iIndex))
        {
            CWorld::FindObjectsOfTypeInRange(
                iIndex, CVector(ms_crToHideItems[i].m_fX, ms_crToHideItems[i].m_fY, ms_crToHideItems[i].m_fZ), 1.5f,
                true, &iNumFound, 32, pFoundEnties, true, false, false, true, true);

            for (int32 i = 0; i < iNumFound; i++)
            {
                if (pFoundEnties[i]->GetIsVisible())
                {
                    ms_pHiddenEntities[ms_iNumHiddenEntities] = pFoundEnties[i];
                    REGREF(pFoundEnties[i], &ms_pHiddenEntities[ms_iNumHiddenEntities]);
                    ms_pHiddenEntities[ms_iNumHiddenEntities]->SetIsVisible(false);
                    ms_iNumHiddenEntities++;
                }
            }
        }
    }
}

void CCutsceneMgr::LoadCutsceneData_postload()
{
    uint32 size, posn;
    RwStream *pStream;
    u_native fid;

    CMessages::ClearThisBigPrintNow(BIG_MESSAGE_COMPLETE);

    CPopulation::PedDensityMultiplier = 0.0f;
    CCarCtrl::CarDensityMultiplier = 0.0f;

    CStreaming::EnableStreaming();

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, "ANIM\\CUTS.IMG");

    sprintf(gString, "%s.IFP", ms_cutsceneName);

    if (ms_pCutsceneDir->FindItem(gString, posn, size) == true)
    {
        CStreaming::MakeSpaceFor(size << 10);

        CStreaming::ImGonnaUseStreamingMemory();

        RwStreamSkip(pStream, posn * CDSTREAM_SECTOR_SIZE);

        RwMemory memInfo;
        memInfo.length = size * CDSTREAM_SECTOR_SIZE;
        memInfo.start = (RwUInt8 *)malloc(memInfo.length);
        RwStreamRead(pStream, memInfo.start, memInfo.length);

        RwStream *memStream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);

        CAnimManager::LoadAnimFile(memStream, true, ms_aUncompressedCutsceneAnims);

        RwStreamClose(memStream, NULL);
        free(memInfo.start);

        ms_cutsceneAssociations.CreateAssociations(ms_cutsceneName, ms_cLoadAnimName[0], ms_cLoadObjectName[0], 32);

        CStreaming::IHaveUsedStreamingMemory();

        ms_animLoaded = true;
    }
    else
    {
        ms_animLoaded = false;
    }

    RwStreamClose(pStream, NULL);

    fid = CFileMgr::OpenFile("ANIM\\CUTS.IMG", "rb");

    sprintf(gString, "%s.DAT", ms_cutsceneName);

    if (ms_pCutsceneDir->FindItem(gString, posn, size) == true)
    {
        CStreaming::ImGonnaUseStreamingMemory();
        CFileMgr::Seek(fid, posn * CDSTREAM_SECTOR_SIZE, 0);
        TheCamera.LoadPathSplines(fid);
        CStreaming::IHaveUsedStreamingMemory();
        bCameraAvailable = true;
    }
    else
    {
        bCameraAvailable = false;
    }

    ms_cutsceneLoadStatus = CUTS_LOADED;
    ms_cutsceneTimer = 0.0f;

    CPlayerPed *pPlayerPed = FindPlayerPed(-1);

    pPlayerPed->GetPlayerWanted()->ClearQdCrimes();
}

void CCutsceneMgr::LoadCutsceneData_loading()
{
    int32 i;

    for (i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (ms_iModelIndex[i] >= MODEL_CUTOBJ01 && ms_iModelIndex[i] <= MODEL_CUTOBJ20)
        {
            if (!CStreaming::HasModelLoaded(ms_iModelIndex[i]))
                return;
        }
    }

    LoadCutsceneData_postload();

    CObject *pCutSceneObject = NULL;

    for (i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (!ms_bRepeatObject[i])
            pCutSceneObject = CreateCutsceneObject(ms_iModelIndex[i]);

        if (ms_cLoadAnimName[i][0] != '\0')
            SetCutsceneAnim(ms_cLoadAnimName[i], pCutSceneObject);
    }

    for (i = 0; i < ms_iNumParticleEffects; i++)
    {
        CutscenePEffect *pEffect = &ms_pParticleEffects[i];
        RwMatrix EffectOrientationMatrix;
        RwMatrix *pParent;
        CVector pos = CVector(pEffect->m_fPosX, pEffect->m_fPosY, pEffect->m_fPosZ);
        CVector dir = CVector(pEffect->m_fDirX, pEffect->m_fDirY, pEffect->m_fDirZ);

        g_fx.CreateMatFromVec(&EffectOrientationMatrix, &pos, &dir);

        pParent = NULL;
        if (pEffect->m_iObjectAttach > 0 && pEffect->m_iObjectAttach <= ms_numCutsceneObjs)
        {
            CObject *p_parentObj = ms_pCutsceneObjects[pEffect->m_iObjectAttach - 1];
            RpClump *pClump = (RpClump *)p_parentObj->GetRwObject();

            if (IsClumpSkinned(pClump))
            {
                int32 iBoneID = atoi(pEffect->m_cItemAttach);
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
                int32 boneId = RpHAnimIDGetIndex(pHierarchy, iBoneID);
                pParent = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];
                TestMatrix(pParent);
            }
            else
            {
                RwFrame *pFrame = CClumpModelInfo::GetFrameFromName(pClump, ms_pParticleEffects[i].m_cItemAttach);
                if (pFrame)
                {
                    pParent = RwFrameGetLTM(pFrame);
                    TestMatrix(pParent);
                }
            }
        }

        FxSystem_c *p_fx = g_fxMan.CreateFxSystem(pEffect->m_cEffectName, &EffectOrientationMatrix, pParent, true);

        pEffect->mp_fxSystem = p_fx;
    }

    for (i = 0; i < ms_numAttachObjectToBones; i++)
    {
        AttachObjectToBone(ms_pCutsceneObjects[ms_iAttachObjectToBone[i][CUTS_ATTACH_CHILDID]],
                           ms_pCutsceneObjects[ms_iAttachObjectToBone[i][CUTS_ATTACH_PARENTID]],
                           ms_iAttachObjectToBone[i][CUTS_ATTACH_BONEID]);
    }
}

void CCutsceneMgr::LoadCutsceneData_overlay(const char *pName)
{
    CTimer::Suspend();

    ms_cutsceneProcessing = true;
    ms_wasCutsceneSkipped = false;

    CStreaming::RemoveCurrentZonesModels();

    ms_pCutsceneDir->Empty();
    ms_pCutsceneDir->ReadDirFile("ANIM\\CUTS.IMG");

    CStreaming::RemoveUnusedModelsInLoadedList();
    CGame::DrasticTidyUpMemory(true);

    strcpy(ms_cutsceneName, pName);

    LoadCutsceneData_preload();

    CTimer::Resume();
}

void CCutsceneMgr::DeleteCutsceneData_overlay()
{
    int32 i;

    if (ms_cutsceneLoadStatus == CUTS_NOTLOADED)
        return;

    CTimer::Suspend();

    CPopulation::PedDensityMultiplier = m_fPrevPedDensity;
    CCarCtrl::CarDensityMultiplier = m_fPrevCarDensity;

    if (m_PrevExtraColourOn)
        CTimeCycle::StartExtraColour(m_PrevExtraColour, false);
    else
        CTimeCycle::StopExtraColour(false);

    for (i = 0; i < ms_iNumHiddenEntities; i++)
    {
        if (ms_pHiddenEntities[i])
        {
            ms_pHiddenEntities[i]->CleanUpOldReference(&ms_pHiddenEntities[i]);
            ms_pHiddenEntities[i]->SetIsVisible(true);
        }
    }

    ms_iNumHiddenEntities = 0;

    for (i = 0; i < ms_iNumParticleEffects; i++)
    {
        if (ms_pParticleEffects[i].mp_fxSystem)
            g_fxMan.DestroyFxSystem(ms_pParticleEffects[i].mp_fxSystem);

        ms_pParticleEffects[i].mp_fxSystem = NULL;
    }

    ms_iNumParticleEffects = 0;

    CMessages::ClearMessages(false);
    CRubbish::SetVisibility(true);

    ms_cutsceneProcessing = false;
    ms_useLodMultiplier = false;

    ms_useCutsceneShadows = true;

    while (ms_numCutsceneObjs--)
    {
        CWorld::Remove(ms_pCutsceneObjects[ms_numCutsceneObjs]);
        ms_pCutsceneObjects[ms_numCutsceneObjs]->DeleteRwObject();
        delete ms_pCutsceneObjects[ms_numCutsceneObjs];
        ms_pCutsceneObjects[ms_numCutsceneObjs] = NULL;
    }
    ms_numCutsceneObjs = 0;

    if (ms_animLoaded)
        CAnimManager::RemoveLastAnimFile();
    ms_animLoaded = false;

    ms_cutsceneAssociations.DestroyAssociations();

    ms_aUncompressedCutsceneAnims[0][0] = '\0';
    ms_numUncompressedCutsceneAnims = 0;

    if (bCameraAvailable)
    {
        TheCamera.RestoreWithJumpCut();
        TheCamera.SetWideScreenOff();
        TheCamera.DeleteCutSceneCamDataMemory();
    }

    CIplStore::ClearIplsNeededAtPosn();

    ms_cutsceneLoadStatus = CUTS_NOTLOADED;
    ms_running = false;

    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerPed->m_nFlags.bIsVisible = true;
    CPad::GetPad(0)->EnableControlsCutscenes();

    pPlayer->MakePlayerSafe(false, 10000.0f);

    if (CGeneral::faststricmp(ms_cutsceneName, "finale"))
    {
        AudioEngine.StopCutsceneTrack(true);
        AudioEngine.EnableEffectsLoading();
        CAEPedSpeechAudioEntity::EnableAllPedSpeech();
    }

    CStreaming::EnableStreaming();
    CWorld::bProcessCutsceneOnly = false;

    if (bCameraAvailable)
    {
        if (TheCamera.GetScreenFadeStatus() == DARK_SCREEN)
            CGame::DrasticTidyUpMemory(true);
        else
            CGame::DrasticTidyUpMemory(false);
    }

    CPad::GetPad(0)->Clear(false, false);

    for (int32 i = 0; i < ms_numLoadObjectNames; i++)
    {
        if (!CTheScripts::ScriptResourceManager.HasResourceBeenRequested(ms_iModelIndex[i], SCRIPT_RESOURCE_MODEL))
            CStreaming::SetMissionDoesntRequireModel(ms_iModelIndex[i]);
    }

    CStreaming::SetMissionDoesntRequireModel(1);
    CStreaming::StreamZoneModels(FindPlayerCoors(-1));

    CTimer::Resume();

    CStreaming::ForceLayerToRead(1);
}

RpAtomic *CalculateBoundingSphereRadiusCB(RpAtomic *pAtomic, void *data)
{
    float *pRadius = (float *)data;
    float radius = RpAtomicGetBoundingSphere(pAtomic)->radius;
    RwV3d centre = RpAtomicGetBoundingSphere(pAtomic)->center;
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

    while (RwFrameGetParent(pFrame))
    {
        RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
        RwV3dTransformPoints(&centre, &centre, 1, pMatrix);
        pFrame = RwFrameGetParent(pFrame);
    }

    radius += RwV3dLength(&centre);
    if (radius > *pRadius)
        *pRadius = radius;
    return pAtomic;
}

void UpdateCutsceneObjectBoundingBox(RpClump *pClump, int32 modelIndex)
{
    float radius = CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].GetBoundRadius();
    float limit = radius;

    RpClumpForAllAtomics(pClump, CalculateBoundingSphereRadiusCB, &radius);

    if (limit < 20.0f)
        limit = 20.0f;

    if (radius > limit)
        radius = limit;

    CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].SetBoundRadius(radius);
    CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].SetBoundBoxMin(CVector(-radius, -radius, -radius));
    CTempColModels::ms_colModelCutObj[modelIndex - MODEL_CUTOBJ01].SetBoundBoxMax(CVector(radius, radius, radius));
}

CObject *CCutsceneMgr::CreateCutsceneObject(int32 id)
{
    CStreaming::ImGonnaUseStreamingMemory();

    if (id >= MODEL_CUTOBJ01 && id <= MODEL_CUTOBJ20)
    {
        CModelInfo::GetModelInfo(id)->SetColModel(&CTempColModels::ms_colModelCutObj[id - MODEL_CUTOBJ01], false);
        RpClump *pClump = (RpClump *)CModelInfo::GetModelInfo(id)->GetRwObject();
        float radius = 0.0f;
        CTempColModels::ms_colModelCutObj[id - MODEL_CUTOBJ01].SetBoundRadius(radius);
        UpdateCutsceneObjectBoundingBox(pClump, id);
    }

    CCutsceneObject *pObj = new CCutsceneObject;

    pObj->SetModelIndex(id);

    ms_pCutsceneObjects[ms_numCutsceneObjs] = pObj;
    ms_numCutsceneObjs++;

    CStreaming::IHaveUsedStreamingMemory();

    return pObj;
}

CObject *CCutsceneMgr::AddCutsceneHead(CObject *pPed, int32 headId)
{
    return NULL;
}

void CCutsceneMgr::SetCutsceneAnim(const char *pName, CObject *pObject)
{
    RpClump *pClump = (RpClump *)pObject->m_pRwObject;
    CAnimBlendClumpData *pAnimBlendClump;

    CAnimBlendStaticAssociation *pAssoc = ms_cutsceneAssociations.GetAnimation(pName);
    if (pAssoc == NULL)
        return;

    if (pAssoc->GetAnimHierarchy()->IsUncompressed() == false)
        pAssoc->GetAnimHierarchy()->SetRunCompressed(true);

    CStreaming::ImGonnaUseStreamingMemory();

    CAnimBlendAssociation *pAnim = ms_cutsceneAssociations.CopyAnimation(pName);

    CStreaming::IHaveUsedStreamingMemory();

    pAnim->SetCurrentTime(0.0f);
    pAnim->SetFlag(ABA_FLAG_CANEXTRACTVELOCITY);
    pAnim->ClearFlag(ABA_FLAG_ISPLAYING);

    pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);
    AddListLink(pAnimBlendClump->GetList(), pAnim->GetList());

    if (pAnim->GetAnimHierarchy()->IsRunningCompressed())
        pAnimBlendClump->GetFrameDataArray()->Flags |= ANIMFRAME_COMPRESSED;
}

void CCutsceneMgr::SetCutsceneAnimToLoop(const char *pName)
{
    CAnimBlendStaticAssociation *pAnim = ms_cutsceneAssociations.GetAnimation(pName);
    pAnim->SetFlag(ABA_FLAG_ISLOOPED);
}

void CCutsceneMgr::SetHeadAnim(const char *pName, CObject *pObject)
{
}

void CCutsceneMgr::AttachObjectToBone(CObject *pObject, CObject *pParent, int32 boneId)
{
    RpClump *pClump = (RpClump *)pParent->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    int32 bone = RpHAnimIDGetIndex(pHierarchy, boneId);
    ((CCutsceneObject *)pObject)->AttachToBone((CCutsceneObject *)pParent, bone);
}

void CCutsceneMgr::AttachObjectToFrame(CObject *pObject, CEntity *pParent, const char *pName)
{
    RpClump *pClump = (RpClump *)pParent->GetRwObject();
    AnimBlendFrameData *pFrameData = RpAnimBlendClumpFindFrame(pClump, pName);
    ((CCutsceneObject *)pObject)->AttachToFrame(pFrameData->pFrame);
}

void CCutsceneMgr::AttachObjectToParent(CObject *pObject, CEntity *pParent)
{
    RpClump *pClump = (RpClump *)pParent->GetRwObject();
    ((CCutsceneObject *)pObject)->AttachToFrame(RpClumpGetFrame(pClump));
}

void CCutsceneMgr::StartCutscene()
{
    ms_cutscenePlayStatus = CUTS_WANT_TO_START;

    if (bCameraAvailable)
    {
        TheCamera.SetCamCutSceneOffSet(ms_cutsceneOffset);
        TheCamera.TakeControlWithSpline(CCamera::TRANS_JUMP_CUT);
        TheCamera.SetWideScreenOn();
        CHud::SetHelpMessage(NULL, NULL, true, false, false, 0);
        CPlantMgr::PreUpdateOnceForNewCameraPos(TheCamera.GetPosition());
    }
}

void CCutsceneMgr::SetupCutsceneToStart()
{
    CAnimBlendAssociation *pAssoc;
    int32 numObjs = ms_numCutsceneObjs;

    ms_cutsceneOffset.z += 1.0f;

    while (numObjs--)
    {
        pAssoc = RpAnimBlendClumpGetFirstAssociation((RpClump *)ms_pCutsceneObjects[numObjs]->m_pRwObject);
        if (pAssoc)
        {
            if (((CCutsceneObject *)ms_pCutsceneObjects[numObjs])->IsAttachedToMatrix())
                pAssoc->ClearFlag(ABA_FLAG_CANEXTRACTVELOCITY);
            else
            {
                CAnimBlendHierarchy *pAnim = pAssoc->GetAnimHierarchy();
                CAnimBlendSequence *pSeq = pAnim->GetAnimSequence(0);
                int32 numKeys = pSeq->GetNumKeyFrames();  // unused
                CVector posn;

                if (pAnim->IsUncompressed() == false)
                    DecompressAnimTranslationVector(posn, pSeq->GetCompressedKeyFrame(0).m_vecTranslation);
                else
                    posn = pSeq->GetKeyFrame(0).m_vecTranslation;

                ms_pCutsceneObjects[numObjs]->SetPosition(ms_cutsceneOffset + posn);
                CVector vecSet = posn + ms_cutsceneOffset;
                ((CCutsceneObject *)ms_pCutsceneObjects[numObjs])->SetInitialPos(vecSet);
            }
            pAssoc->SetFlag(ABA_FLAG_ISPLAYING);
        }
        else
        {
            ms_pCutsceneObjects[numObjs]->SetPosition(ms_cutsceneOffset);
            ((CCutsceneObject *)ms_pCutsceneObjects[numObjs])->SetInitialPos(ms_cutsceneOffset);
        }

        CWorld::Add(ms_pCutsceneObjects[numObjs]);

        if (RwObjectGetType(ms_pCutsceneObjects[numObjs]->GetRwObject()) == rpCLUMP)
            ms_pCutsceneObjects[numObjs]->UpdateRpHAnim();
    }

    CTimer::Update();
    CTimer::Update();

    ms_cutsceneTimer = 0.0f;
    ms_running = true;
}

void CCutsceneMgr::Update_overlay()
{
    int32 i;

    CIplStore::AddIplsNeededAtPosn(ms_cutsceneOffset);

    if (ms_cutsceneLoadStatus == CUTS_LOADING)
    {
        CTimer::Suspend();
        int startTime = OS_TimeMS();
        LoadCutsceneData_loading();

        CTimer::Resume();
        return;
    }

    if (ms_cutsceneLoadStatus != CUTS_LOADED)
        return;

    switch (ms_cutscenePlayStatus)
    {
    case CUTS_WANT_TO_START:
        SetupCutsceneToStart();
        HideRequestedObjects();

        if (CGeneral::faststricmp(ms_cutsceneName, "finale"))
        {
            AudioEngine.DisableEffectsLoading();
            CAEPedSpeechAudioEntity::DisableAllPedSpeech();

            AudioEngine.PlayPreloadedCutsceneTrack();
        }

        ms_cutscenePlayStatus++;
        break;
    case CUTS_STARTED:
    case CUTS_STARTED2:
        ms_cutscenePlayStatus++;
        break;
    case CUTS_START_AUDIO:
        ms_cutscenePlayStatus = CUTS_DOING_NOTHING;
        break;
    }

    if (IsCutsceneRunning())
    {
        ms_cutsceneTimer += CTimer::GetTimeStepInSecondsNonClipped();

        uint32 uTimeMilli = GetCutsceneTimeInMilleseconds();

        for (i = 0; i < ms_iNumParticleEffects; i++)
        {
            if (ms_pParticleEffects[i].m_bPlaying && (ms_pParticleEffects[i].m_iDuration != -1))
            {
                if ((ms_pParticleEffects[i].mp_fxSystem) &&
                    (uTimeMilli > ms_pParticleEffects[i].m_iStartTime + ms_pParticleEffects[i].m_iDuration))
                {
                    ms_pParticleEffects[i].mp_fxSystem->Stop();
                    ms_pParticleEffects[i].m_bPlaying = false;
                    ms_pParticleEffects[i].m_bPlayed = true;
                }
            }

            if (ms_pParticleEffects[i].mp_fxSystem && !ms_pParticleEffects[i].m_bPlaying)
            {
                if ((uTimeMilli >= ms_pParticleEffects[i].m_iStartTime) && ms_pParticleEffects[i].m_bPlayed == false)
                {
                    ms_pParticleEffects[i].mp_fxSystem->Play();
                    ms_pParticleEffects[i].m_bPlaying = true;
                }
            }
        }

        if (ms_currTextOutput < ms_numTextOutput)
        {
            if (uTimeMilli > ms_iTextStartTime[ms_currTextOutput])
            {
                GxtChar *pString = TheText.Get(ms_cTextOutput[ms_currTextOutput]);

                CMessages::AddMessageJumpQ(ms_cTextOutput[ms_currTextOutput], pString,
                                           ms_iTextDuration[ms_currTextOutput], 1, true);

                ms_currTextOutput++;
            }
        }

        for (int32 i = 0; i < ms_numCutsceneObjs; i++)
        {
            CObject *pObject = ms_pCutsceneObjects[i];
            int32 modelIndex = pObject->GetModelIndex();

            if (modelIndex >= MODEL_CUTOBJ01 && modelIndex <= MODEL_CUTOBJ20)
                UpdateCutsceneObjectBoundingBox((RpClump *)pObject->GetRwObject(), modelIndex);
        }

        if (bCameraAvailable)
        {
            if (CGeneral::faststricmp(ms_cutsceneName, "finale") != 0 &&
                TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FLYBY && ms_cutsceneLoadStatus == CUTS_LOADED)
            {
                uint32 uiFinishTime = TheCamera.GetCutSceneFinishTime();

                if (uTimeMilli + g_iPreFadeOutTime > uiFinishTime && !g_bCutSceneFinishing)
                {
                    g_bCutSceneFinishing = true;
                    TheCamera.Fade(1.0f, CCamera::FADE_OUT);
                }

                if (IsCutsceneSkipButtonBeingPressed() == true)
                    SkipCutscene();
            }
        }
    }
}

void CCutsceneMgr::SkipCutscene()
{
    CHud::m_BigMessage[BIG_MESSAGE_TITLE][0] = 0;
    ms_wasCutsceneSkipped = true;
    FinishCutscene();
}

void CCutsceneMgr::FinishCutscene()
{
    if (bCameraAvailable)
    {
        ms_cutsceneTimer = TheCamera.GetCutSceneFinishTime() / 1000.0f;
        TheCamera.FinishCutscene();
    }

    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerPed->m_nFlags.bIsVisible = true;

    pPlayer->MakePlayerSafe(false, 10000.0f);
}

uint32 CCutsceneMgr::GetCutsceneTimeInMilleseconds()
{
    return ms_cutsceneTimer * 1000.0f;
}

bool CCutsceneMgr::HasCutsceneFinished()
{
    if (bCameraAvailable)
        return TheCamera.GetPositionAlongSpline() == 1.0f;
    return true;
}
