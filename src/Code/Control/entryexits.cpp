#include "entryexits.h"
#include "gamelogic.h"
#include "garages.h"
#include "pathfind.h"
#include "script.h"
#include "shopping.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/audiozones.h"
#include "../Buildings/IplStore.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColStore.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Entity.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/PtrList.h"
#include "../Core/QuadTree.h"
#include "../Core/Renderer.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Event/Events.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Interiors/InteriorManager.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Maths/matrix.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/rubbish.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskSeekEntity.h"
#include "../Task/TaskTypes.h"
#include "../Templates/Pool.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/handlingMgr.h"
#include <string.h>
#include <strings.h>

// names ours, not the original's (unconfirmed)
#define ENTRYEXIT_SEARCH_DIST \
    30.0f  // entry exits are looked for in a square this size, centred this far ahead of the camera
#define ENTRYEXIT_MARKER_DIST 40.0f  // the markers show within this range of the camera
#define ENTRYEXIT_ALWAYS_OPEN_SHUT_TIME 24  // with an open time of 0: open all day
#define ENTRYEXIT_WARP_DIST 10.0f  // an exit further than this from the entrance warps the player

// osw.cpp
extern "C" int PC_Scratch[16384];

CEntryExit *CEntryExit::ms_spawnPoint;
CEntity *CEntryExit::ms_pDoor;
bool CEntryExit::ms_bWarping;
CQuadTreeNode *CEntryExitManager::mp_QuadTree;
CEntryExit *CEntryExitManager::mp_Active;
CEntryExitPool *CEntryExitManager::mp_poolEntryExits;
CEntity *CEntryExitManager::ms_visibleEntityList[ENTRYEXIT_MAX_VISIBLE_ENTITIES];
int32 CEntryExitManager::ms_numVisibleEntities;
int32 CEntryExitManager::ms_oldAreaCode;
int32 CEntryExitManager::ms_exitEnterState;
bool CEntryExitManager::ms_bDisabled;
bool CEntryExitManager::ms_bBurglaryHousesEnabled;
CEntryExit *CEntryExitManager::ms_entryExitStack[4];
int32 CEntryExitManager::ms_entryExitStackPosn;

static CEntryExit *gpEntryExitCycle;

void CEntryExitManager::Init()
{
    CRect worldBB(-3000.0f, -3000.0f, 3000.0f, 3000.0f);

    mp_QuadTree = new CQuadTreeNode(worldBB, 4);

    ms_exitEnterState = EE_DOING_NOTHING;
    ms_bDisabled = false;
    ms_entryExitStackPosn = 0;
    ms_bBurglaryHousesEnabled = false;

    mp_poolEntryExits = new CEntryExitPool(455, "Entry exits");
    mp_poolEntryExits->SetCanDealWithNoMemory(true);
}

void CEntryExitManager::Shutdown()
{
    int32 i = mp_poolEntryExits->GetSize();
    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE)
        {
            mp_QuadTree->DeleteItem(pEE);
        }
    }

    delete mp_poolEntryExits;
    mp_poolEntryExits = NULL;

    delete mp_QuadTree;
    mp_QuadTree = NULL;

    ms_entryExitStackPosn = 0;
}

void CEntryExitManager::ShutdownForRestart()
{
    int32 i = mp_poolEntryExits->GetSize();
    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE)
        {
            pEE->flags |= EEFLAG_ENABLED;
            if (pEE->flags & EEFLAG_DELETE_AFTER_USE)
                DeleteOne(i);
        }
    }

    EnableBurglaryHouses(false);

    if (mp_Active)
    {
        ResetAreaCodeForVisibleObjects();
        ms_exitEnterState = EE_DOING_NOTHING;
        mp_Active = NULL;
    }
    ms_bDisabled = false;

    ms_entryExitStackPosn = 0;
}

void CEntryExitManager::Update()
{
    bool bDisabled = CCutsceneMgr::IsCutsceneProcessing() || CPad::GetPad(0)->IsDisabled() ||
                     CGameLogic::IsCoopGameGoingOn() || ms_bDisabled;

    if (ms_exitEnterState == EE_DOING_NOTHING)
    {
        CPtrListSingleLink Found;
        CRect rect(TheCamera.GetPosition() + ENTRYEXIT_SEARCH_DIST * TheCamera.GetMatrix().GetForward(),
                   ENTRYEXIT_SEARCH_DIST);

        mp_QuadTree->GetAllMatching(rect, Found);

        CPtrNode *pLinkNode = Found.GetHeadPtr();
        CEntryExit *pEntryExit;
        bool bInEntryExit = false;

        while (pLinkNode)
        {
            pEntryExit = (CEntryExit *)pLinkNode->GetPtr();
            if ((pEntryExit->flags & EEFLAG_ENABLED) &&
                (pEntryExit->pLink || pEntryExit->areacode != CGame::currArea) &&
                (pEntryExit->pLink == NULL || pEntryExit->areacode == CGame::currArea))
            {
                CVector posn;
                pEntryExit->rect.GetCentre(posn.x, posn.y);
                posn.z = pEntryExit->pz;

                if (TheCamera.IsSphereVisible(posn, 1.0f) && !bDisabled &&
                    CClock::GetIsTimeInRange(pEntryExit->openTime, pEntryExit->shutTime) == true)
                {
                    CVector camToEE = posn - TheCamera.GetPosition();
                    camToEE.z = 0.0f;
                    if (camToEE.MagnitudeSqr() < ENTRYEXIT_MARKER_DIST * ENTRYEXIT_MARKER_DIST)
                    {
                        posn.z += 1.0f;
                        C3dMarkers::PlaceMarkerCone((u_native)pEntryExit, posn, 2.0f, 255, 255, 0, 255, 1024, 1.0f, 5,
                                                    0);
                    }
                }
            }
            pLinkNode = pLinkNode->GetNextPtr();
        }
    }

    CPed *pPlayerPed = FindPlayerPed(-1);

    if (mp_Active)
    {
        if (mp_Active->TransitionFinished(pPlayerPed) == true)
            mp_Active = NULL;
    }
    else
    {
        CPtrListSingleLink Found;
        CVector Pos3D;

        if (pPlayerPed->m_nPedFlags.bInVehicle)
            Pos3D = pPlayerPed->m_pMyVehicle->GetPosition();
        else
            Pos3D = pPlayerPed->GetPosition();

        mp_QuadTree->GetAllMatching(CVector2D(Pos3D), Found);

        CPtrNode *pLinkNode = Found.GetHeadPtr();
        CEntryExit *pEntryExit;
        bool bInEntryExit = false;

        while (pLinkNode)
        {
            pEntryExit = (CEntryExit *)pLinkNode->GetPtr();
            if (pEntryExit->IsInArea(Pos3D) == true && (pEntryExit->flags & EEFLAG_ENABLED))
            {
                bInEntryExit = true;
                if (!bDisabled && pEntryExit->TransitionStarted(pPlayerPed) == true)
                {
                    mp_Active = pEntryExit;
                    break;
                }
            }
            pLinkNode = pLinkNode->GetNextPtr();
        }

        if (!bInEntryExit)
            ms_exitEnterState = ms_exitEnterState == EE_JUST_ENTERED ? EE_JUST_ENTERED2 : EE_DOING_NOTHING;
    }
}

void CEntryExitManager::SetEnabledByName(const char *p_cName, bool enabled)
{
    SetEntryExitFlag(p_cName, EEFLAG_ENABLED, enabled);
}

void CEntryExitManager::SetEntryExitFlag(const char *pName, uint32 flag, bool bSet)
{
    int32 iSize = mp_poolEntryExits->GetSize();

    for (int32 i = 0; i < iSize; i++)
    {
        if (!mp_poolEntryExits->GetIsFree(i))
        {
            CEntryExit *p_newEntryExit = mp_poolEntryExits->GetSlot(i);

            if (strncasecmp(p_newEntryExit->cTitle, pName, 8) == 0)
            {
                if (bSet)
                    p_newEntryExit->flags |= flag;
                else
                    p_newEntryExit->flags &= ~flag;
            }
        }
    }
}

void CEntryExitManager::SetEnabled(int32 index, bool enabled)
{
    SetEntryExitFlagWithIndex(index, EEFLAG_ENABLED, enabled);
}

void CEntryExitManager::SetEntryExitFlagWithIndex(const int32 index, uint32 flag, bool bSet)
{
    CEntryExit *p_newEntryExit = mp_poolEntryExits->GetSlot(index);

    if (bSet == true)
        p_newEntryExit->flags |= flag;
    else
        p_newEntryExit->flags &= ~flag;
}

int32 CEntryExitManager::AddOne(float px, float py, float pz, float prot, float wx, float wy, float wz, float spawnx,
                                float spawny, float spawnz, float spawnrot, int32 areacode, int32 flags, int32 extracol,
                                int32 openTime, int32 shutTime, Int32 ArgNumRandomPedsToCreate, const char *p_cTitle)
{
    int i;

    CEntryExit *p_newEntryExit = mp_poolEntryExits->New();

    if (p_newEntryExit == NULL)
        return 0;

    if (flags & EEFLAG_BURGLARY_HOUSE)
    {
        openTime = 0;
        shutTime = ENTRYEXIT_ALWAYS_OPEN_SHUT_TIME;
    }

    if ((flags & (EEFLAG_BURGLARY_HOUSE | EEFLAG_RANDOMLY_CLOSED)) == EEFLAG_RANDOMLY_CLOSED)
    {
        if (CGeneral::GetRandomTrueFalse())
        {
            openTime = 0;
            shutTime = 0;
        }
    }

    if (ms_bBurglaryHousesEnabled || !(flags & EEFLAG_BURGLARY_HOUSE))
        flags |= EEFLAG_ENABLED;

    p_newEntryExit->rect.left = px - wx * 0.5f;
    p_newEntryExit->rect.bottom = py - wy * 0.5f;
    p_newEntryExit->rect.right = px + wx * 0.5f;
    p_newEntryExit->rect.top = py + wy * 0.5f;
    p_newEntryExit->pz = pz + 1.0f;
    p_newEntryExit->prot = prot * 3.1415927f / 180.0f;
    p_newEntryExit->spawnx = spawnx;
    p_newEntryExit->spawny = spawny;
    p_newEntryExit->spawnz = spawnz + 1.0f;
    p_newEntryExit->spawnrot = spawnrot;
    p_newEntryExit->areacode = areacode;
    p_newEntryExit->extracol = extracol;
    p_newEntryExit->openTime = openTime;
    p_newEntryExit->shutTime = shutTime;
    p_newEntryExit->flags = flags;
    p_newEntryExit->pLink = NULL;

    p_newEntryExit->NumRandomPedsToCreate = ArgNumRandomPedsToCreate;

    if (p_cTitle)
    {
        strncpy(p_newEntryExit->cTitle, p_cTitle, 8);
    }
    else
    {
        p_newEntryExit->cTitle[0] = '\0';
    }

    CVector vecRotated[2];
    vecRotated[0].x = wx * -0.5f;
    vecRotated[0].y = wy * -0.5f;
    vecRotated[0].z = 0.0f;
    vecRotated[1].x = wx * 0.5f;
    vecRotated[1].y = wy * 0.5f;
    vecRotated[1].z = 0.0f;

    CMatrix mat;
    mat.SetRotateZ(prot);

    for (i = 0; i < 2; i++)
    {
        vecRotated[i] = mat * vecRotated[i];
        vecRotated[i].x += px;
        vecRotated[i].y += py;
    }

    CRect actualDim;

    if (vecRotated[0].x < vecRotated[1].x)
    {
        actualDim.left = vecRotated[0].x;
        actualDim.right = vecRotated[1].x;
    }
    else
    {
        actualDim.left = vecRotated[1].x;
        actualDim.right = vecRotated[0].x;
    }

    if (vecRotated[0].y < vecRotated[1].y)
    {
        actualDim.bottom = vecRotated[0].y;
        actualDim.top = vecRotated[1].y;
    }
    else
    {
        actualDim.bottom = vecRotated[1].y;
        actualDim.top = vecRotated[0].y;
    }

    mp_QuadTree->AddItem(p_newEntryExit, actualDim);

    if (p_newEntryExit->flags & EEFLAG_LINK_TO_PAIR)
        LinkEntryExit(p_newEntryExit);

    return mp_poolEntryExits->GetJustIndex(p_newEntryExit);
}

void CEntryExitManager::DeleteOne(int32 index)
{
    CEntryExit *pEntryExit;

    if (!mp_poolEntryExits->GetIsFree(index))
    {
        pEntryExit = mp_poolEntryExits->GetSlot(index);

        mp_QuadTree->DeleteItem(pEntryExit);
        mp_poolEntryExits->Delete(pEntryExit);
    }
}

int32 CEntryExitManager::GetEntryExitIndex(const char *pName, uint16 flagsSet, uint16 flagsClear)
{
    int32 i = mp_poolEntryExits->GetSize();

    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & flagsSet) == flagsSet && (pEE->flags & flagsClear) == 0 &&
            strncasecmp(pEE->cTitle, pName, 8) == 0)
            return i;
    }

    return -1;
}

void CEntryExitManager::LinkEntryExit(CEntryExit *pEntryExit)
{
    int32 index = GetEntryExitIndex(pEntryExit->cTitle, EEFLAG_ENABLED, EEFLAG_LINK_TO_PAIR);
    CEntryExit *pOtherEE;

    if (index != -1)
    {
        pOtherEE = mp_poolEntryExits->GetSlot(index);
        pEntryExit->pLink = pOtherEE;

        if (pOtherEE->pLink == NULL)
            pOtherEE->pLink = pEntryExit;

        pOtherEE->openTime = 0;
        pOtherEE->shutTime = ENTRYEXIT_ALWAYS_OPEN_SHUT_TIME;
    }
}

void CEntryExitManager::PostEntryExitsCreation()
{
    int32 i = mp_poolEntryExits->GetSize();

    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & EEFLAG_LINK_TO_PAIR) && pEE->pLink == NULL)
            LinkEntryExit(pEE);
    }
}

void CEntryExitManager::GotoEntryExit(CEntryExit *pEE)
{
    static CEntryExit gDummyEE;

    if (mp_Active != NULL)
        return;

    ms_entryExitStackPosn = 0;

    CVector posn = FindPlayerCoors(0);
    CEntryExit::ms_spawnPoint = pEE;
    CEntryExit::ms_pDoor = NULL;
    CEntryExit::ms_bWarping = true;

    gDummyEE.areacode = CGame::currArea;
    gDummyEE.spawnx = posn.x;
    gDummyEE.spawny = posn.y;
    gDummyEE.spawnz = posn.z;

    gDummyEE.extracol = 0;
    strncpy(gDummyEE.cTitle, pEE->cTitle, 7);
    gDummyEE.flags = EEFLAG_ENABLED | EEFLAG_SKIP_WALK_IN;
    if (pEE->flags & EEFLAG_SHOP)
        gDummyEE.flags |= EEFLAG_LEAVE_SHOP;

    pEE->pLink = &gDummyEE;
    gDummyEE.pLink = pEE;

    mp_Active = &gDummyEE;
}

void CEntryExitManager::GotoEntryExitVC(const char *pName)
{
    int32 index = GetEntryExitIndex(pName, 0, EEFLAG_LINK_TO_PAIR);

    if (index != -1)
    {
        GotoEntryExit(mp_poolEntryExits->GetSlot(index));
    }
}

void CEntryExitManager::GotoNextEntryExit()
{
    CEntryExit *pNext = gpEntryExitCycle;
    int32 index;

    if (pNext)
        index = mp_poolEntryExits->GetJustIndex(pNext);
    else
        index = 0;

    do
    {
        index++;
        if (index == mp_poolEntryExits->GetSize())
            index = 0;
        pNext = mp_poolEntryExits->GetSlot(index);
    } while (pNext == NULL || !(pNext->flags & EEFLAG_LINK_TO_PAIR) || pNext->pLink == NULL);

    GotoEntryExit(pNext->pLink);

    gpEntryExitCycle = pNext;
}

void CEntryExitManager::GotoPreviousEntryExit()
{
    CEntryExit *pNext = gpEntryExitCycle;
    int32 index;

    if (pNext)
        index = mp_poolEntryExits->GetJustIndex(pNext);
    else
        index = 0;

    do
    {
        if (index == 0)
            index = mp_poolEntryExits->GetSize();
        index--;
        pNext = mp_poolEntryExits->GetSlot(index);
    } while (pNext == NULL || !(pNext->flags & EEFLAG_LINK_TO_PAIR) || pNext->pLink == NULL);

    GotoEntryExit(pNext->pLink);

    gpEntryExitCycle = pNext;
}

bool CEntryExitManager::WeAreInInteriorTransition()
{
    return ms_exitEnterState != EE_DOING_NOTHING;
}

void CEntryExitManager::AddEntryExitToStack(CEntryExit *pEE)
{
    CEntryExit *pSpawnEE = pEE->pLink;
    if (pSpawnEE == NULL)
        pSpawnEE = pEE;

    // going back out through the entry exit we came in by pops it; reaching the main map clears the stack
    if (ms_entryExitStackPosn > 0 && ms_entryExitStack[ms_entryExitStackPosn - 1] == pSpawnEE)
    {
        ms_entryExitStackPosn--;
    }
    else if (pSpawnEE->areacode == AREA_MAIN_MAP)
    {
        ms_entryExitStackPosn = 0;
    }
    else
    {
        ms_entryExitStack[ms_entryExitStackPosn++] = pEE;
    }
}

void CEntryExitManager::GetPositionRelativeToOutsideWorld(CVector &posn)
{
    int32 i = ms_entryExitStackPosn;
    while (i--)
        ms_entryExitStack[i]->GetPositionRelativeToOutsideWorld(posn);
}

void CEntryExitManager::EnableBurglaryHouses(bool bEnable)
{
    ms_bBurglaryHousesEnabled = bEnable;

    int32 i = mp_poolEntryExits->GetSize();
    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & EEFLAG_BURGLARY_HOUSE))
        {
            if (bEnable)
                pEE->flags |= EEFLAG_ENABLED;
            else
                pEE->flags &= ~EEFLAG_ENABLED;
        }
    }
}

bool CEntryExit::IsInArea(const CVector &posn)
{
    if (prot == 0.0f)
    {
        if (rect.IsInside(CVector2D(posn)) && CMaths::Abs(posn.z - pz) < 1.0f)
            return true;
    }
    else
    {
        CVector centre(rect.left + (rect.right - rect.left) * 0.5f, rect.bottom + (rect.top - rect.bottom) * 0.5f,
                       0.0f);
        CVector relpos = posn - centre;
        CMatrix mat;

        mat.SetRotateZ(prot);

        relpos = mat * relpos;
        relpos += centre;

        if (rect.IsInside(CVector2D(relpos)) && CMaths::Abs(posn.z - pz) < 1.0f)
            return true;
    }

    return false;
}

bool CEntryExit::TransitionStarted(CPed *pPed)
{
    if (!(flags & EEFLAG_ENABLED) || CEntryExitManager::ms_exitEnterState != EE_DOING_NOTHING ||
        CClock::GetIsTimeInRange(openTime, shutTime) != true)
        return false;

    if (pPed->m_nPedFlags.bInVehicle)
    {
        CVehicle *pVehicle = pPed->m_pMyVehicle;

        if ((pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_CAR &&
             pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE) ||
            (pVehicle->pHandling->mFlags & MF_IS_BIG))
            return false;

        if (!(flags & EEFLAG_CARS_ALLOWED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            return false;

        if (!(flags & EEFLAG_BIKES_ALLOWED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            return false;
    }
    else if (flags & EEFLAG_VEHICLES_ONLY)
        return false;

    if (pLink)
    {
        ms_spawnPoint = pLink;
        pLink->pLink = this;
    }
    else
        ms_spawnPoint = this;

    const CVector posn((rect.left + rect.right) * 0.5f, (rect.bottom + rect.top) * 0.5f, pz);
    const CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);
    CVector vec = spawn - posn;

    if (!((CPlayerPed *)pPed)->CanPlayerStartMission())
        return false;

    flags |= EEFLAG_IN_USE;
    ms_pDoor = NULL;
    pPed->m_nPedFlags.bCanExitCar = false;

    if (!(flags & (EEFLAG_SKIP_WALK_IN | EEFLAG_NO_TELEPORT)) && !pPed->m_nPedFlags.bInVehicle)
    {
        if (vec.Magnitude() > ENTRYEXIT_WARP_DIST)
            ms_bWarping = true;
        else
            ms_bWarping = false;

        vec.Normalise();

        static float fBehind = 3.0f;
        static float fUp = 1.0f;
        static float fInfront = 1.0f;
        CVector Source;
        CVector LookAt;

        CEntity *pDoor = CEntryExitManager::FindNearestDoor(*this, 10.0f);

        if (pDoor)
        {
            CTask *pTask = new CTaskComplexGotoDoorAndOpen((CObject *)pDoor);
            // 3: CTaskManager::TASK_PRIORITY_PRIMARY, a number in the original (its unit's DWARF lacks the enum)
            CEventScriptCommand event(3, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            ms_pDoor = pDoor;

            vec = pDoor->GetPosition() - posn;
            vec.z = 0.0f;
            vec.Normalise();
        }
        else if (!ms_bWarping)
        {
            CTask *pTask = new CTaskComplexGotoDoorAndOpen(posn, vec * 4.0f + posn);
            CEventScriptCommand event(3, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
        else
        {
            flags |= EEFLAG_SKIP_WALK_IN;
            return true;
        }

        Source = posn - vec * fBehind;
        Source.z += fUp;
        LookAt = vec * fInfront + posn;

        // a fixed nudge of the camera's target for the entry exits at x = 2229
        if (ABS(LookAt.x - 2229.0f) < 1.0f)
        {
            LookAt.x += 1.875f;
            LookAt.y -= 0.5f;
        }

        TheCamera.SetCamPositionForFixedMode(Source, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(LookAt, CCamera::TRANS_JUMP_CUT, 1);
    }
    else
    {
        if (vec.Magnitude() > ENTRYEXIT_WARP_DIST)
            ms_bWarping = true;
    }

    CPad::GetPad(0)->DisableControlsPedCode();

    if (!pPed->m_nPedFlags.bInVehicle)
    {
        CTask *pTask = new CTaskSimpleUninterruptable();
        CEventScriptCommand event(3, pTask, false);
        pPed->GetPedIntelligence()->AddEvent(event, false);
    }

    return true;
}

bool CEntryExit::TransitionFinished(CPed *pPed)
{
    CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);

    CEntity *pHoldEntity = pPed->GetEntityThatThisPedIsHolding();
    if (pHoldEntity)
        pHoldEntity->SetAreaCode(ms_spawnPoint->areacode);

    if ((flags & (EEFLAG_SKIP_WALK_IN | EEFLAG_NO_TELEPORT)) || pPed->m_nPedFlags.bInVehicle)
    {
        switch (CEntryExitManager::ms_exitEnterState)
        {
        case EE_DOING_NOTHING:
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(0.5f, CCamera::FADE_OUT);
            CEntryExitManager::ms_exitEnterState = EE_CAMERA_FADE;

            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            if (pPedGroup)
            {
                CEvent *pEventAreaCode = new CEventLeaderEntryExit(pPed);
                CEventGroupEvent eventGroupEvent(pPed, pEventAreaCode);
                const bool bAccepted = pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
            }

            CEntryExit *pNameEE = GetEntryExitToDisplayNameOf();
            if (pNameEE)
                CHud::SetZoneName(TheText.Get(pNameEE->cTitle), true);
            return false;
        }
        case EE_CAMERA_FADE:
            if (TheCamera.GetFading())
                return false;
            CEntryExitManager::ms_exitEnterState = EE_JUST_ENTERED;
            return false;
        default:
            CGame::currArea = (eVisibleArea)ms_spawnPoint->areacode;
            CEntryExitManager::ms_numVisibleEntities = 0;
            break;
        }
    }
    else
    {
        CColStore::AddCollisionNeededAtPosn(spawn);
        CIplStore::AddIplsNeededAtPosn(spawn);

        if (ms_bWarping)
        {
            CRenderer::SetIsLoadingPriority(false);
            CStreaming::AddModelsToRequestList(spawn, STRFLAG_LOADSCENE);
            ms_spawnPoint->RequestObjectsInFrustum();
            ThePaths.SetPathsNeededAtPosition(spawn);
        }

        switch (CEntryExitManager::ms_exitEnterState)
        {
        case EE_DOING_NOTHING:
        {
            CEntryExitManager::SetAreaCodeForVisibleObjects();
            CEntryExitManager::ms_exitEnterState = EE_ENTERING;
            CGame::currArea = (eVisibleArea)ms_spawnPoint->areacode;

            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            if (pPedGroup)
            {
                CEvent *pEventAreaCode = new CEventLeaderEntryExit(pPed);
                CEventGroupEvent eventGroupEvent(pPed, pEventAreaCode);
                const bool bAccepted = pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
            }
            return false;
        }
        case EE_ENTERING:
        {
            if (pPed->GetPedIntelligence()->GetTaskPrimary() == NULL ||
                pPed->GetPedIntelligence()->GetTaskPrimary()->GetTaskType() !=
                    CTaskTypes::TASK_COMPLEX_GOTO_DOOR_AND_OPEN)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(1.0f, CCamera::FADE_OUT);
                CEntryExitManager::ms_exitEnterState = EE_CAMERA_FADE;
            }

            CEntryExit *pNameEE = GetEntryExitToDisplayNameOf();
            if (pNameEE)
                CHud::SetZoneName(TheText.Get(pNameEE->cTitle), true);
            return false;
        }
        case EE_CAMERA_FADE:
            if (TheCamera.GetFading())
                return false;
            CEntryExitManager::ms_exitEnterState = EE_JUST_ENTERED;
            break;
        default:
            break;
        }
    }

    pPed->SetAreaCode(CGame::currArea);
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pPed->m_pMyVehicle->SetAreaCode(CGame::currArea);

    if (CGame::currArea == AREA_MAIN_MAP)
        pPed->m_pLastEntryExit = NULL;
    else
        pPed->m_pLastEntryExit = this;

    CEntryExitManager::AddEntryExitToStack(this);

    pPed->m_nPedFlags.bCanExitCar = true;
    CPad::GetPad(0)->EnableControlsPedCode();

    CClothes::RebuildPlayerIfNeeded((CPlayerPed *)pPed);

    if (flags & EEFLAG_NO_TELEPORT)
    {
        ms_spawnPoint->flags &= ~EEFLAG_IN_USE;
        return true;
    }

    TheCamera.SetPosition(spawn);
    TheCamera.RestoreWithJumpCut();
    CAudioZones::Update(true, spawn);
    CWaterLevel::FindNearestWaterAndItsFlow();
    CGarages::CloseHideOutGaragesBeforeSave();
    CEntryExitManager::ResetAreaCodeForVisibleObjects();

    g_interiorMan.SetEntryExitPtr(this);

    CPopulation::RemoveAllRandomPeds();
    RequestAmbientPeds();

    bLoadingScene = true;
    CStreaming::LoadAllRequestedModels(false);
    bLoadingScene = false;

    CTimer::Suspend();

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        float farClip = CTimeCycle::FindFarClipForCoors(spawn);
        RwCameraSetFarClipPlane(TheCamera, farClip);
    }

    ms_spawnPoint->RequestObjectsInFrustum();
    CStreaming::LoadScene(spawn);

    CStreaming::LoadAllRequestedModels(false);
    GenerateAmbientPeds(spawn);

    if (g_interiorMan.Update() == true)
    {
        CStreaming::SetLoadVehiclesInLoadScene(false);
        CStreaming::LoadScene(spawn);
        CStreaming::SetLoadVehiclesInLoadScene(true);
    }

    CTimer::Resume();

    CStreaming::ClearFlagForAll(STRFLAG_LOADSCENE);

    if (ms_spawnPoint->extracol == 0)
        CTimeCycle::StopExtraColour(false);
    else
        CTimeCycle::StartExtraColour(ms_spawnPoint->extracol - 1, false);

    CRubbish::SetVisibility(ms_spawnPoint->flags & EEFLAG_RUBBISH_VISIBLE);

    if (pPed->m_nPedFlags.bInVehicle)
    {
        CVector vehicleSpawn = spawn;
        CVehicle *pVehicle = pPed->m_pMyVehicle;

        vehicleSpawn.z -= 1.0f;
        vehicleSpawn.z += pVehicle->GetHeightAboveRoad();

        pVehicle->Teleport(vehicleSpawn, false);
        pVehicle->SetHeading(ms_spawnPoint->spawnrot * PI / 180.0f);
    }
    else
    {
        FindValidTeleportPoint(spawn);

        pPed->Teleport(spawn, false);
        pPed->m_fCurrentHeading = ms_spawnPoint->spawnrot * PI / 180.0f;
        pPed->m_fDesiredHeading = pPed->m_fCurrentHeading;
        pPed->SetHeading(pPed->m_fCurrentHeading);
    }

    TheCamera.Fade(1.0f, CCamera::FADE_IN);

    CTheScripts::ClearSpaceForMissionEntity(pPed->GetPosition(), pPed);

    if (ms_spawnPoint->flags & EEFLAG_LEAVE_SHOP)
    {
        CShopping::RemoveLoadedShop();
    }
    else if (ms_spawnPoint->flags & EEFLAG_SHOP)
    {
        CShopping::LoadShop(cTitle);

        if (pLink)
            SetFlag(EEFLAG_LEAVE_SHOP);
    }

    CPopulation::ManageAllPopulation();

    CTheScripts::Process();

    if (ms_spawnPoint->flags & EEFLAG_WARP_GANG)
        WarpGangWithPlayer(pPed);

    ProcessStealableObjects(pPed);

    ms_spawnPoint->flags &= ~EEFLAG_IN_USE;

    if (ms_spawnPoint->flags & EEFLAG_DELETE_AFTER_USE)
    {
        int32 index = CEntryExitManager::mp_poolEntryExits->GetJustIndex(ms_spawnPoint);
        CEntryExitManager::DeleteOne(index);
    }

    ((CTaskComplexFacial *)pPed->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->StopAll();

    CGame::TidyUpMemory(true, true);

    return true;
}

CEntryExit *CEntryExit::GetEntryExitToDisplayNameOf()
{
    if (ms_spawnPoint->areacode && cTitle[0])
    {
        if (areacode == AREA_MAIN_MAP)
            return this;

        if (CEntryExitManager::ms_entryExitStackPosn > 1 &&
            CEntryExitManager::ms_entryExitStack[CEntryExitManager::ms_entryExitStackPosn - 1] == ms_spawnPoint)
            return CEntryExitManager::ms_entryExitStack[CEntryExitManager::ms_entryExitStackPosn - 2];

        return this;
    }

    return NULL;
}

void CEntryExit::RequestObjectsInFrustum()
{
    CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);
    CRenderer::RequestObjectsInDirection(spawn, spawnrot, STRFLAG_LOADSCENE);
}

void CEntryExit::RequestAmbientPeds()
{
    if (CGame::currArea == AREA_MAIN_MAP)
    {
        CStreaming::RemoveDodgyPedsFromRandomSlots();
        return;
    }

    if (!strcasecmp("bar1", cTitle))
    {
        Int32 Array[8] = {12, 56, 93, 101, 20, 22, 58, 60};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!strcasecmp("strip2", cTitle))
    {
        Int32 Array[8] = {256, 257, -1, -1, -1, -1, -1, -1};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!strcasecmp("LAstrip", cTitle))
    {
        Int32 Array[8] = {87, 244, 246, -1, -1, -1, -1, -1};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!strcasecmp("MAFCAS", cTitle))
    {
        Int32 Array[8] = {9, 40, 59, 98, 56, 82, 95, 14};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!strcasecmp("TRICAS", cTitle))
    {
        Int32 Array[8] = {12, 20, 38, 43, 94, 91, 58, 83};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }
}

void CEntryExit::GenerateAmbientPeds(const CVector &spawn)
{
    if (CGame::currArea == AREA_MAIN_MAP)
    {
        CPopulation::NumberOfPedsInUseInterior = 0;
        CPopulation::bInPoliceStation = false;
        CPopulation::CreateWaitingCoppers(spawn, ms_spawnPoint->spawnrot * PI / 180.0f);
    }
    else
    {
        CPopulation::bInPoliceStation = false;
        if (!strcasecmp("POLICE1", cTitle) || !strcasecmp("POLICE2", cTitle) || !strcasecmp("POLICE3", cTitle) ||
            !strcasecmp("POLICE4", cTitle))
            CPopulation::bInPoliceStation = true;

        // The DWARF gives PedsToSpawn a first value of 5, which both branches below overwrite
        Int32 PedsToSpawn = 5;

        if (pLink)
            PedsToSpawn = pLink->NumRandomPedsToCreate;
        else
            PedsToSpawn = NumRandomPedsToCreate;

        if (!strcasecmp("LAstrip", cTitle) || !strcasecmp("MAFCAS", cTitle) || !strcasecmp("TRICAS", cTitle))
            PedsToSpawn = 40;

        CPopulation::NumberOfPedsInUseInterior = PedsToSpawn;
        CPopulation::PopulateInterior(PedsToSpawn, spawn);
    }
}

void CEntryExit::ProcessStealableObjects(CPed *pPed)
{
    CEntity *pHoldEntity = pPed->GetEntityThatThisPedIsHolding();
    if (pHoldEntity && pHoldEntity->GetIsTypeObject())
    {
        if (((CObject *)pHoldEntity)->m_nObjectFlags.bIsStealable)
        {
            if (((CObject *)pHoldEntity)->ObjectCreatedBy != MISSION_OBJECT &&
                ((CObject *)pHoldEntity)->ObjectCreatedBy != MISSION_BRAIN_OBJECT)
            {
                if (ms_spawnPoint->areacode == AREA_MAIN_MAP)
                {
                    g_interiorMan.SetStealableObjectStolen(pHoldEntity, true);
                }
                else if (g_interiorMan.FindStealableObjectId(pHoldEntity) != -1)
                {
                    g_interiorMan.SetStealableObjectStolen(pHoldEntity, false);
                }
            }

            pHoldEntity->SetAreaCode(ms_spawnPoint->areacode);
        }
    }
}

void CEntryExit::GetPositionRelativeToOutsideWorld(CVector &posn)
{
    CEntryExit *pSpawnEE = this;
    CVector centre;
    GetCentre(centre);
    if (pLink)
        pSpawnEE = pLink;

    if (pSpawnEE->areacode)
    {
        posn += centre;
        posn -= CVector(pSpawnEE->spawnx, pSpawnEE->spawny, pSpawnEE->spawnz);
    }
}

bool IsTeleportPointValid(const CVector &initPosn, const CVector &posn)
{
    if (CWorld::TestSphereAgainstWorld(posn, 0.35f, NULL, true, true, true, true, true, false))
        return false;
    return CWorld::GetIsLineOfSightClear(initPosn, posn, true, true, false, true, true, false, false);
}

void CEntryExit::FindValidTeleportPoint(CVector &posn)
{
    posn = CVector(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);

    if (!CWorld::TestSphereAgainstWorld(posn, 0.35f, NULL, true, true, true, true, true, false))
        return;

    for (int32 i = 0; i < 8; i++)
    {
        float x = CMaths::Cos(i * PI * 2.0f / 8.0f) * 1.25f;
        float y = CMaths::Sin(i * PI * 2.0f / 8.0f) * 1.25f;
        CVector newPosn = posn;

        newPosn.x += x;
        newPosn.y += y;
        if (IsTeleportPointValid(posn, newPosn))
        {
            posn = newPosn;
            return;
        }
    }

    for (int32 i = 0; i < 8; i++)
    {
        float x = CMaths::Cos(i * PI * 2.0f / 8.0f) * 2.0f;
        float y = CMaths::Sin(i * PI * 2.0f / 8.0f) * 2.0f;
        CVector newPosn = posn;

        newPosn.x += x;
        newPosn.y += y;
        if (IsTeleportPointValid(posn, newPosn) == true)
        {
            posn = newPosn;
            return;
        }
    }
}

void CEntryExit::WarpGangWithPlayer(CPed *pPed)
{
    CPlayerPedData *pPlayerData = pPed->GetPlayerData();
    CPedGroup *pGroup = &CPedGroups::ms_groups[pPlayerData->m_PlayerGroup];
    CPedGroupMembership *pGroupMembership = pGroup->GetGroupMembership();
    CVector posn;
    CVector2D vOffset;
    int iOffset = 0;

    if (CPedGroups::ms_activeGroups[pPlayerData->m_PlayerGroup])
    {
        if (pGroupMembership->IsLeader(pPed) == true)
        {
            for (int32 i = 0; i < CPedGroupMembership::LEADER; i++)
            {
                CPed *pMember = pGroupMembership->GetMember(i);

                if (pMember && pMember != pPed && iOffset < CFollowLeaderOffSets::MAX_NUM_OFFSETS)
                {
                    bool bCanWarp = false;

                    vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(iOffset);
                    posn = pPed->GetPosition() + CVector(vOffset.x, vOffset.y, 0.0f);
                    iOffset++;
                    if (IsTeleportPointValid(pPed->GetPosition(), posn))
                    {
                        bCanWarp = true;
                    }
                    else if (iOffset < CFollowLeaderOffSets::MAX_NUM_OFFSETS)
                    {
                        vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(iOffset);
                        posn = pPed->GetPosition() + CVector(vOffset.x, vOffset.y, 0.0f);
                        iOffset++;
                        if (IsTeleportPointValid(pPed->GetPosition(), posn))
                        {
                            bCanWarp = true;
                        }
                        else if (iOffset < CFollowLeaderOffSets::MAX_NUM_OFFSETS)
                        {
                            vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(iOffset);
                            posn = pPed->GetPosition() + CVector(vOffset.x, vOffset.y, 0.0f);
                            iOffset++;
                            if (IsTeleportPointValid(pPed->GetPosition(), posn) == true)
                                bCanWarp = true;
                        }
                    }

                    if (bCanWarp)
                    {
                        CVector vDir;
                        vDir.FromSubtract(pPed->GetPosition(), pMember->GetPosition());
                        vDir.z = 0.0f;
                        vDir.Normalise();
                        float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
                        fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);

                        pMember->Teleport(posn, false);
                        pMember->GetPedIntelligence()->FlushImmediately(false);
                        pMember->m_fCurrentHeading = fDesiredHeading;
                        pMember->m_fDesiredHeading = fDesiredHeading;
                        pMember->SetHeading(fDesiredHeading);
                        pMember->SetAreaCode(pPed->GetAreaCode());
                        pMember->m_pLastEntryExit = pPed->m_pLastEntryExit;
                    }
                    else
                        break;
                }
            }
        }
    }
}

int32 CEntryExitManager::FindNearestEntryExit(const CVector2D &pos, float range, int32 areaLeaving)
{
    CPtrListSingleLink Found;
    const CRect bb(pos, range);
    CVector2D diff, enexpos;
    float fDistance = range * 2.0f;
    float fNewDist;

    mp_QuadTree->GetAllMatching(bb, Found);

    CPtrNode *pLinkNode = Found.GetHeadPtr();
    CEntryExit *pEntryExit;
    CEntryExit *pClosest = NULL;

    while (pLinkNode)
    {
        pEntryExit = (CEntryExit *)pLinkNode->GetPtr();
        pLinkNode = pLinkNode->GetNextPtr();

        int32 areaCode = pEntryExit->areacode;
        if (pEntryExit->pLink)
            areaCode = pEntryExit->pLink->areacode;

        if (areaCode == areaLeaving)
            continue;

        pEntryExit->rect.GetCentre(enexpos.x, enexpos.y);
        diff = pos - enexpos;
        fNewDist = diff.Magnitude();

        if (fNewDist < fDistance)
        {
            pClosest = pEntryExit;
            fDistance = fNewDist;
        }
    }

    if (pClosest)
        return mp_poolEntryExits->GetJustIndex(pClosest);
    return -1;
}

CEntity *CEntryExitManager::FindNearestDoor(const CEntryExit &entryExit, float range)
{
    CEntity *pNearEntities[100];
    CEntity *pResult = NULL;
    int16 numNearEntities;
    float nearestDist = range;

    CVector centre;
    entryExit.rect.GetCentre(centre.x, centre.y);
    centre.z = entryExit.pz;

    CWorld::FindObjectsInRange(centre, range, false, &numNearEntities, 100, pNearEntities, false, false, false, true,
                               false);

    while (numNearEntities--)
    {
        CEntity *pEntity = pNearEntities[numNearEntities];

        if (((CPhysical *)pEntity)->m_nPhysicalFlags.bDoorPhysics)
        {
            CVector diff = centre - pEntity->GetPosition();
            float distance = diff.Magnitude();

            if (distance < nearestDist)
            {
                pResult = pEntity;
                nearestDist = distance;
            }
        }
    }

    return pResult;
}

void CEntryExitManager::SetAreaCodeForVisibleObjects()
{
    // keep what the camera sees visible through the area change (AREA_EVERYWHERE), until
    // ResetAreaCodeForVisibleObjects gives it its area back; the renderer's list goes in the scratch buffer
    CEntity **pSprEntities = (CEntity **)&PC_Scratch[256];
    int32 num = CRenderer::GetObjectsInFrustum(pSprEntities, 6.0f, NULL);
    CEntity *pPlayer = FindPlayerPed(-1);

    ms_numVisibleEntities = 0;
    while (num-- && ms_numVisibleEntities < ENTRYEXIT_MAX_VISIBLE_ENTITIES)
    {
        if (*pSprEntities != pPlayer && (*pSprEntities)->GetAreaCode() == CGame::currArea)
        {
            ms_visibleEntityList[ms_numVisibleEntities++] = *pSprEntities;
            (*pSprEntities)->SetAreaCode(AREA_EVERYWHERE);
        }
        pSprEntities++;
    }

    ms_oldAreaCode = CGame::currArea;
}

void CEntryExitManager::ResetAreaCodeForVisibleObjects()
{
    while (ms_numVisibleEntities--)
        ms_visibleEntityList[ms_numVisibleEntities]->SetAreaCode(ms_oldAreaCode);
}
