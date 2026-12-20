#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector.h"
#include "../Templates/Pool.h"

class CEntity;
class CEntryExit;
class CPed;
class CPtrList;
class CQuadTreeNode;
class CVector2D;

// CEntryExit::flags. Names ours, not the original's (unconfirmed): the DWARF has no names for them, and none of
// entryexits.cpp's expressions uses an enum for them, so they stay defines
#define EEFLAG_RUBBISH_VISIBLE 0x0001  // the destination shows CRubbish's litter
#define EEFLAG_SKIP_WALK_IN 0x0002  // fade at once: no walk to the door under a fixed camera
#define EEFLAG_LINK_TO_PAIR 0x0004  // linked to the enabled entry exit of the same title that lacks this flag
#define EEFLAG_SHOP 0x0008  // arriving loads the shop named by the title
#define EEFLAG_LEAVE_SHOP 0x0010  // arriving unloads the shop
#define EEFLAG_CARS_ALLOWED 0x0020
#define EEFLAG_BIKES_ALLOWED 0x0040
#define EEFLAG_WARP_GANG 0x0100  // the player's group follows him through
#define EEFLAG_NO_TELEPORT 0x0200  // fades and changes the area, but leaves the player where he is
#define EEFLAG_RANDOMLY_CLOSED 0x0400  // half of them are closed all day (unless a burglary house)
#define EEFLAG_VEHICLES_ONLY 0x0800
#define EEFLAG_BURGLARY_HOUSE 0x1000  // only enabled while EnableBurglaryHouses(true), open all day
#define EEFLAG_IN_USE 0x2000  // set from TransitionStarted until the transition finishes
#define EEFLAG_ENABLED 0x4000
#define EEFLAG_DELETE_AFTER_USE 0x8000  // deleted once its transition finishes (and on a restart)

class CEntryExit
{
public:
    char cTitle[8];
    CRect rect;
    float pz;
    float prot;
    float spawnx;
    float spawny;
    float spawnz;
    float spawnrot;
    uint16 flags;
    uint8 areacode;
    uint8 extracol;
    uint8 openTime;
    uint8 shutTime;
    int8 NumRandomPedsToCreate;
    CEntryExit *pLink;
    static CEntryExit *ms_spawnPoint;
    static CEntity *ms_pDoor;
    static bool ms_bWarping;
    void SetFlag(uint16 flag) { flags |= flag; }
    bool IsInArea(const CVector &posn);
    bool TransitionStarted(CPed *pPed);
    bool TransitionFinished(CPed *pPed);
    void WarpGangWithPlayer(CPed *pPed);
    void FindValidTeleportPoint(CVector &posn);
    void GetCentre(CVector &c)
    {
        rect.GetCentre(c.x, c.y);
        c.z = pz;
    }
    void GetPositionRelativeToOutsideWorld(CVector &posn);
    void RequestAmbientPeds();
    void GenerateAmbientPeds(const CVector &spawn);
    void ProcessStealableObjects(CPed *pPed);
    void RequestObjectsInFrustum();
    CEntryExit *GetEntryExitToDisplayNameOf();
};

typedef class CPool<CEntryExit, CEntryExit> CEntryExitPool;

// CEntryExitManager's ms_exitEnterState: CEntryExit::TransitionFinished steps it while mp_Active is set, and
// CEntryExitManager::Update moves it back to EE_DOING_NOTHING once the player is out of every entry exit's area (one
// frame of EE_JUST_ENTERED2 after EE_JUST_ENTERED), so the one he arrived in doesn't send him straight back
enum
{
    EE_DOING_NOTHING,
    EE_ENTERING,  // walking to the door under a fixed camera
    EE_CAMERA_FADE,  // fading out
    EE_JUST_ENTERED,  // arrived
    EE_JUST_ENTERED2,
};

// name ours, not the original's (unconfirmed)
#define ENTRYEXIT_MAX_VISIBLE_ENTITIES 32  // ms_visibleEntityList's size

// The DWARF makes the statics and the last few functions private; they're public here for the units that reach them
class CEntryExitManager
{
public:
    static CQuadTreeNode *mp_QuadTree;
    static CEntryExitPool *mp_poolEntryExits;
    static CEntryExit *mp_Active;
    static CEntryExit *mp_CurrentWarpEntryExit;
    static CEntryExit *ms_entryExitStack[4];
    static int32 ms_entryExitStackPosn;
    static CEntity *ms_visibleEntityList[ENTRYEXIT_MAX_VISIBLE_ENTITIES];
    static int32 ms_numVisibleEntities;
    static int32 ms_oldAreaCode;
    static int32 ms_exitEnterState;
    static bool ms_bDisabled;
    static bool ms_bBurglaryHousesEnabled;
    static void Init();
    static void Shutdown();
    static void ShutdownForRestart();
    static void Update();
    static void Render();
    static int32 AddOne(float px, float py, float pz, float prot, float wx, float wy, float wz, float spawnx,
                        float spawny, float spawnz, float spawnrot, int32 areacode, int32 flags, int32 extracol,
                        int32 openTime, int32 shutTime, Int32 ArgNumRandomPedsToCreate, const char *p_cTitle);
    static void DeleteOne(int32 index);
    static int32 GetEntryExitIndex(const char *pName, uint16 flagsSet, uint16 flagsClear);
    static int32 GetEnterState() { return ms_exitEnterState; }
    static CEntryExit *GetEntryExit(int32 index) { return mp_poolEntryExits->GetSlot(index); }
    static void SetEnabled(int32 index, bool enabled);
    static void SetEnabledByName(const char *p_cName, bool enabled);
    static void SetEntryExitFlag(const char *pName, uint32 flag, bool bSet);
    static void SetEntryExitFlagWithIndex(const int32 index, uint32 flag, bool bSet);
    static void DisableAllEntryExits(bool bDisable) { ms_bDisabled = bDisable; }
    static int32 FindNearestEntryExit(const CVector2D &pos, float range, int32 areaLeaving);
    static void PostEntryExitsCreation();
    static void LinkEntryExit(CEntryExit *pEntryExit);
    static bool WeAreInInteriorTransition();
    static CEntryExit *GetActive();
    static void AddEntryExitToStack(CEntryExit *pEE);
    static void ClearEntryExitStack() { ms_entryExitStackPosn = 0; }
    static void GetPositionRelativeToOutsideWorld(CVector &posn);
    static CEntity *FindNearestDoor(const CEntryExit &entryExit, float range);
    static void EnableBurglaryHouses(bool bEnable);
    static CEntryExitPool &GetEntryExitPool() { return *mp_poolEntryExits; }
    static bool Save();
    static bool Load();
    static void FindNearestDoorSectorList(CPtrList &, const CVector &, float *, CEntity **);
    static void SetAreaCodeForVisibleObjects();
    static void ResetAreaCodeForVisibleObjects();
    static void GotoEntryExit(CEntryExit *pEE);
    static void GotoEntryExitVC(const char *pName);
    static void GotoNextEntryExit();
    static void GotoPreviousEntryExit();
};
