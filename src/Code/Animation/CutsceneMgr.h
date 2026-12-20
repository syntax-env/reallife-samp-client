#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CAnimBlendAssocGroup;
class CDirectory;
class CEntity;
class CObject;
struct CutscenePEffect;
struct CutsceneRemove;
class FxSystem_c;

struct CutsceneRemove
{
    float m_fX;
    float m_fY;
    float m_fZ;
    char m_cObjectName[32];
};

struct CutscenePEffect
{
    char m_cEffectName[32];
    FxSystem_c *mp_fxSystem;
    int32 m_iStartTime;
    int32 m_iDuration;
    int32 m_iObjectAttach;
    char m_cItemAttach[32];
    float m_fPosX;
    float m_fPosY;
    float m_fPosZ;
    float m_fDirX;
    float m_fDirY;
    float m_fDirZ;
    bool m_bPlaying;
    bool m_bPlayed;
};

// CCutsceneMgr::ms_cutscenePlayStatus, the DWARF's anonymous enum (CutsceneMgr.h:25): Update steps through the
// started states one frame each
enum
{
    CUTS_DOING_NOTHING,
    CUTS_WANT_TO_START,
    CUTS_STARTED,
    CUTS_STARTED2,
    CUTS_START_AUDIO,
};

// CCutsceneMgr::ms_cutsceneLoadStatus, the DWARF's anonymous enum (CutsceneMgr.h:34)
enum
{
    CUTS_NOTLOADED,
    CUTS_LOADING,
    CUTS_LOADED,
};

// the columns of CCutsceneMgr::ms_iAttachObjectToBone, the DWARF's anonymous enum (CutsceneMgr.h:41)
enum
{
    CUTS_ATTACH_PARENTID,
    CUTS_ATTACH_CHILDID,
    CUTS_ATTACH_BONEID,
};
class CCutsceneMgr
{
public:
    static bool IntroTextIsActiveHack;
private:
    static char ms_cutsceneName[8];
    static bool ms_hasFileInfo;
    static bool ms_animLoaded;
    static bool ms_running;
    static bool ms_cutsceneProcessing;
    static bool ms_useLodMultiplier;
    static bool ms_useCutsceneShadows;
    static bool ms_wasCutsceneSkipped;
    static int32 ms_cutscenePlayStatus;
    static int32 ms_cutsceneLoadStatus;
    static float ms_cutsceneTimer;
    static CAnimBlendAssocGroup ms_cutsceneAssociations;
    static bool ms_bRepeatObject[50];
    static int32 ms_numLoadObjectNames;
    static char ms_cLoadObjectName[50][32];
    static char ms_cLoadAnimName[50][32];
    static int32 ms_numAppendObjectNames;
    static char ms_cAppendObjectName[50][32];
    static char ms_cAppendAnimName[50][32];
    static int32 ms_iModelIndex[50];
    static int32 ms_numTextOutput;
    static int32 ms_currTextOutput;
    static char ms_cTextOutput[64][8];
    static int32 ms_iTextStartTime[64];
    static int32 ms_iTextDuration[64];
    static CutsceneRemove ms_crToHideItems[50];
    static CEntity *ms_pHiddenEntities[50];
    static int32 ms_iNumHiddenEntities;
    static CutscenePEffect ms_pParticleEffects[8];
    static int32 ms_iNumParticleEffects;
    static int32 ms_numCutsceneObjs;
    static CObject *ms_pCutsceneObjects[50];
    static CVector ms_cutsceneOffset;
    static CDirectory *ms_pCutsceneDir;
    static char ms_aUncompressedCutsceneAnims[8][32];
    static int32 ms_numUncompressedCutsceneAnims;
    static int32 ms_iAttachObjectToBone[50][3];
    static int32 ms_numAttachObjectToBones;
    static Int32 m_PrevExtraColour;
    static bool m_PrevExtraColourOn;
    static float m_fPrevPedDensity;
    static float m_fPrevCarDensity;
public:
    static void Initialise();
    static void Shutdown();
    static bool IsCutsceneLoaded() { return ms_cutsceneLoadStatus == CUTS_LOADED; }
    static bool IsCutsceneRunning() { return ms_running; }
    static void LoadCutsceneData(const char *pName);
    static void AppendToNextCutscene(const char *pModelName, const char *pAnimName);
    static void DeleteCutsceneData();
    static void SetProcessingCutscene() { ms_cutsceneProcessing = true; }
    static bool IsCutsceneProcessing() { return ms_cutsceneProcessing; }
    static void DisableCutsceneShadows();
    static bool WasCutsceneSkipped() { return ms_wasCutsceneSkipped; }
    static CObject *CreateCutsceneObject(int32 id);
    static CObject *AddCutsceneHead(CObject *pPed, int32 headId);
    static void SetCutsceneAnim(const char *pName, CObject *pObject);
    static void SetCutsceneAnimToLoop(const char *pName);
    static void SetHeadAnim(const char *pName, CObject *pObject);
    static void SetCutsceneOffset(const CVector &offset) { ms_cutsceneOffset = offset; }
    static CVector &GetCutsceneOffset() { return ms_cutsceneOffset; }
    static void BuildCutscenePlayer();
    static void RemoveCutscenePlayer();
    static void RemoveEverythingBecauseCutsceneDoesntFitInMemory();
    static void LoadEverythingBecauseCutsceneDeletedAllOfIt();
    static void StartCutscene();
    static void SetupCutsceneToStart();
    static void ProcessCutscene();
    static void Update();
    static void SkipCutscene();
    static void FinishCutscene();
    static uint32 GetCutsceneTimeInMilleseconds();
    static bool HasCutsceneFinished();
    static CObject *GetCutsceneObject(int32 i) { return ms_pCutsceneObjects[i]; }
    static bool UsesLodMultiplier() { return ms_useLodMultiplier; }
    static void AttachObjectToBone(CObject *pObject, CObject *pParent, int32 boneId);
    static void AttachObjectToFrame(CObject *pObject, CEntity *pParent, const char *pName);
    static void AttachObjectToParent(CObject *pObject, CEntity *pParent);
    static void LoadAnimationUncompressed(const char *pAnimName);
    static bool IsCutsceneSkipButtonBeingPressed();
    static void HideRequestedObjects();
private:
    static void LoadCutsceneData_loading();
    static void LoadCutsceneData_preload();
    static void LoadCutsceneData_postload();
    static void LoadCutsceneData_overlay(const char *pName);
    static void DeleteCutsceneData_overlay();
    static void Update_overlay();
};
