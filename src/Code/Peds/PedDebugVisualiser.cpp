#include "PedDebugVisualiser.h"
#include "Ped.h"
#include "PedAttractor.h"
#include "PedIntelligence.h"
#include "PedGeometryAnalyser.h"
#include "PlayerPed.h"
#include "../Core/Camera.h"
#include "../Core/Pools.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/font.h"
#include "../Vehicles/Vehicle.h"

uint8 CPedDebugVisualiser::nDisplayDebugInfo;
CPedDebugVisualiser::CTextDisplayFlags CPedDebugVisualiser::m_textDisplayFlags;

char PersonalityTypeTexts[32][18] = {
    "Player",    "Cop",         "Medic",     "Fireman",       "Gang 1",      "Gang 2",       "Gang 3",     "Gang 4",
    "Gang 5",    "Gang 6",      "Gang 7",    "Street Guy",    "Suit Guy",    "Sensible Guy", "Geek Guy",   "Old Guy",
    "Tough Guy", "Street Girl", "Suit Girl", "Sensible Girl", "Geek Girl",   "Old Girl",     "Tough Girl", "Tramp",
    "Tourist",   "Prostitute",  "Criminal",  "Busker",        "Taxi Driver", "Psycho",       "Steward",    "Sports Fan",
};

const char *CMoveStateStrings::GetMoveStateString(const int iMoveState)
{
    const eMoveState moveState = (eMoveState)iMoveState;
    switch (moveState)
    {
    case PEDMOVE_NONE:
        return m_sMoveStateNone;
    case PEDMOVE_STILL:
        return m_sMoveStateStill;
    case PEDMOVE_TURN_L:
        return m_sMoveStateTurnL;
    case PEDMOVE_TURN_R:
        return m_sMoveStateTurnR;
    case PEDMOVE_WALK:
        return m_sMoveStateWalk;
    case PEDMOVE_RUN:
        return m_sMoveStateRun;
    case PEDMOVE_SPRINT:
        return m_sMoveStateSprint;
    default:
        return m_sMoveStateNone;
    }
}

void CPedDebugVisualiser::VisualisePedsNearPlayer()
{
    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 k;

    CVector origin;
    if (TheCamera.WorldViewerBeingUsed)
        origin = TheCamera.GetPosition();
    else
        origin = FindPlayerPed(-1)->GetPosition();
}

void CPedDebugVisualiser::VisualiseNearbyAttractors(const CPed &ped) const
{
    // the sectors within the attractor search distance (50 m sectors, 120 across, centred on the origin)
    const int32 nLeft =
        MAX((int32)CMaths::Floor((ped.GetPosition().x - CPedAttractorManager::ms_fSearchDistance) / WORLD_SECTOR_SIZE +
                                 WORLD_SECTOR_OFFSET),
            0);
    const int32 nBottom =
        MAX((int32)CMaths::Floor((ped.GetPosition().y - CPedAttractorManager::ms_fSearchDistance) / WORLD_SECTOR_SIZE +
                                 WORLD_SECTOR_OFFSET),
            0);
    const int32 nRight =
        MIN((int32)CMaths::Floor((ped.GetPosition().x + CPedAttractorManager::ms_fSearchDistance) / WORLD_SECTOR_SIZE +
                                 WORLD_SECTOR_OFFSET),
            WORLD_MAX_SECTOR_X);
    const int32 nTop =
        MIN((int32)CMaths::Floor((ped.GetPosition().y + CPedAttractorManager::ms_fSearchDistance) / WORLD_SECTOR_SIZE +
                                 WORLD_SECTOR_OFFSET),
            WORLD_MAX_SECTOR_Y);
    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = CWorld::GetSector(x, y);
            VisualiseAttractorsInPtrList(sector.GetOverlapBuildingPtrList(), ped);
            CRepeatSector &repeatSector = CWorld::GetRepeatSector(x, y);
            VisualiseAttractorsInPtrList(repeatSector.GetOverlapObjectPtrList(), ped);
        }
    }

    // The DWARF has a function-scope `int i` (line 309) after the sector loops and the function runs on to line 322:
    // a loop whose body left no code. Its bound is unknown; an empty loop after the sector loops is what gives the
    // original's register assignment in the clamps above (without it, nBottom and nLeft swap registers).
    int i;
    for (i = 0; i < 10; i++)
    {
    }
}

void CPedDebugVisualiser::VisualiseAttractorsInPtrList(CPtrList &ptrList, const CPed &ped) const
{
    CPtrNode *pNode = ptrList.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        bool bProceed = true;
        const bool bIsObject = pEntity->GetIsTypeObject();
        if (bIsObject)
        {
            const bool bIsStatic = pEntity->GetIsStatic();
            const bool bIsExploded = ((CObject *)pEntity)->m_nObjectFlags.bHasExploded;
            if (!bIsStatic || bIsExploded)
                bProceed = false;
        }

        if (bProceed)
        {
            CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            int k;
            for (k = 0; k < pBaseModel->GetNum2dEffects(); k++)
            {
                C2dEffect *pEffect = pBaseModel->Get2dEffect(k);
                if (pEffect->m_type == ET_PEDQUEUE)
                {
                    CVector vPos;
                    vPos.FromMultiply(pEntity->GetMatrix(), pEffect->m_posn);
                    CVector vQueueDir;
                    vQueueDir.FromMultiply3X3(pEntity->GetMatrix(), CVector(pEffect->attr.q.m_queueDir));
                    CVector vUseDir;
                    vUseDir.FromMultiply3X3(pEntity->GetMatrix(), CVector(pEffect->attr.q.m_useDir));
                    CVector vForwardDir;
                    vForwardDir.FromMultiply3X3(pEntity->GetMatrix(), CVector(pEffect->attr.q.m_forwardDir));
                    VisualiseOneAttractor(vPos, vQueueDir, vUseDir, vForwardDir);
                }
            }
        }
    }
}

void CPedDebugVisualiser::VisualiseOneAttractor(const CVector &vPos, const CVector &vQueueDir, const CVector &vUseDir,
                                                const CVector &vForwardDir) const
{
}

void CPedDebugVisualiser::SetRenderStates()
{
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void *)0xff000000);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)2);

    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetBackground(false, false);
    CFont::SetWrapx(640.0f);
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetProportional(true);
    CFont::SetColor(CRGBA(255, 255, 0, 200));
    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
}

void CPedDebugVisualiser::VisualiseText(const CPed &ped) const
{
    int iNoOfTexts = 0;
    RwV3d ScreenCoors, In;
    float ScaleX, ScaleY;

    CVector origin;
    if (TheCamera.WorldViewerBeingUsed)
        origin = TheCamera.GetPosition();
    else
        origin = FindPlayerPed(-1)->GetPosition();
    if ((ped.GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() > 900.0f)
        return;

    In.x = ped.GetPosition().x;
    In.y = ped.GetPosition().y;
    In.z = ped.GetPosition().z + 2.0f;

    if (CSprite::CalcScreenCoors(In, &ScreenCoors, &ScaleX, &ScaleY, true, true))
    {
        float fVertDist = ScaleY;
        CFont::SetScale(MIN(fVertDist / 60.0f, 0.7f));
        CTask *pActiveTask = ped.GetPedIntelligence()->GetTaskActive();
    }
}

void CPedDebugVisualiser::VisualiseTextViaMenu(const CPed &ped) const
{
}

void CPedDebugVisualiser::VisualiseBoundingVolumes(CPed &ped) const
{
    int i = 0;  // unused
    CVector corners[4];
    CPedGeometryAnalyser::ComputeEntityBoundingBoxCorners(ped.GetPosition().z, ped, corners);
    CVector vCentre;
    CPedGeometryAnalyser::ComputeEntityBoundingBoxCentre(ped.GetPosition().z, ped, vCentre);
    CVector v1;
}

void CPedDebugVisualiser::VisualiseHitSidesToPlayer(CPed &ped) const
{
    const CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    int iSide;
    CVector dirs[4];
    if (ped.m_pMyVehicle && ped.m_nPedFlags.bInVehicle)
    {
        iSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pPlayerPed, *ped.m_pMyVehicle);
        CPedGeometryAnalyser::ComputeEntityDirs(*ped.m_pMyVehicle, dirs);
    }
    else
    {
        iSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pPlayerPed, ped);
        CPedGeometryAnalyser::ComputeEntityDirs(ped, dirs);
    }
}

void CPedDebugVisualiser::VisualiseEvents(const CPed &ped) const
{
}

void CPedDebugVisualiser::VisualiseTasks(const CPed &ped) const
{
}

void CPedDebugVisualiser::VisualiseFOV(const CPed &ped) const
{
}

void CPedDebugVisualiser::VisualisePosition(const CPed &ped) const
{
    const CVector &vPos = ped.GetPosition();
}

CPedDebugVisualiser::CTextDisplayFlags::CTextDisplayFlags()
{
    m_bDisplayAnimList = false;
    m_bDisplayTasks = false;
    m_bDisplayPersonality = false;
    m_bDisplayMoveState = false;
}

char DecisionMakers[22][16] = {
    "DM_player",   "DM_miss_default", "GangMbr.ped", "Cop.ped",     "R_Norm.ped",  "R_Tough.ped",
    "R_Weak.ped",  "RANDOM.ped",      "RANDOM.ped",  "Indoors.ped", "RANDOM.grp",  "RANDOM.grp",
    "DM_User_def", "DM_User_def",     "DM_User_def", "DM_User_def", "DM_User_def", "DM_User_def",
    "DM_User_def", "DM_User_def",     "DM_User_def", "DM_User_def",
};
