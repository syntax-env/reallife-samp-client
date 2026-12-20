#include "Boat.h"
#include "Heli.h"
#include "handlingMgr.h"
#include "../Control/cheat.h"
#include "../Control/carctrl.h"
#include "../Control/carai.h"
#include "../Control/darkel.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include <stdio.h>
#include <string.h>
#include "../Core/player.h"
#include "../Effects/fxSystem.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/Object.h"
#include "../RwStuff/handy.h"
#include "Automobile.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../Effects/fxManager.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "Planes.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Weapons/explosion.h"
#include "../Core/ModelIds.h"

// Name ours, not the original's (unconfirmed): fLockedHeading until bLockedToXY first takes the boat's heading
#define BOAT_HEADING_NOT_LOCKED -9999.99f

// Beyond this distance from the player an abandoned or wrecked boat stops dead
static const float SECOND_LOD_DISTANCE = 150.0f;

float CBoat::MAX_WAKE_LENGTH = 50.0f;
float CBoat::MIN_WAKE_INTERVAL = 2.0f;
float CBoat::WAKE_LIFETIME = 150.0f;
float fShapeLength = 0.4f;
float fShapeTime = 0.05f;
float fRangeMult = 0.6f;

CBoat *CBoat::apFrameWakeGeneratingBoats[4];

extern RwTexture *gpWaterTex;

RwObject *GetBoatAtomicObjectCB(RwObject *pObject, void *data)
{
    if (RpAtomicGetFlags(pObject) & rpATOMICRENDER)
        *(RpAtomic **)data = (RpAtomic *)pObject;

    return pObject;
}

CBoat::CBoat(int nModelIndex, UInt8 CreatedBy)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_BOAT;
    nPadNum = 0;
    m_fScan = 0.0f;
    m_fEngineSpeed = 0.0f;
    m_fPropellerAngle = 0.0f;

    m_vecOldMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecOldTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    m_nNextTalkTimer = CTimer::GetTimeInMilliseconds();

    SetModelIndex(nModelIndex);

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    pBoatHandling = mod_HandlingManager.GetBoatPointer(nHandlingIndex);

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass * 0.5f;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.1f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff * 0.5f / GAME_AIR_RESISTANCE_MASS;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    fSteer = 0.0f;

    nCurrentField = 0;

    fPrevVolume = 7.0f;

    m_nBoatFlags.bBoatInWater = true;

    m_nPhysicalFlags.bForceFullWaterCheck = true;

    TimeOfLastParticle = 0;

    m_nBoatFlags.bBoatEngineInWater = true;
    m_nBoatFlags.bLockedToXY = true;
    fLockedHeading = BOAT_HEADING_NOT_LOCKED;

    m_nPhysicalFlags.bIsInWater = true;
    m_BlowUpTimer = 0.0f;
    pEntityThatSetUsOnFire = NULL;

    m_nNumWakeCoords = 0;
    for (uint16 i = 0; i < 32; i++)
        m_fWakePtCounters[i] = 0.0f;

    AmmoInClip = 20;

    if (GetModelIndex() == MODEL_MARQUIS)
        BoatDoor.Init(PI * 0.1f, -PI * 0.1f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, 0);
    else
        BoatDoor.Init(PI * 0.2f, -PI * 0.2f, DOOR_DIRN_NEG_X, DOOR_AXIS_Z, 0);

    m_VehicleAudioEntity.Initialise(this);

    m_fxSysProp[0] = NULL;
    m_fxSysProp[1] = NULL;
}

CBoat::~CBoat()
{
    if (m_fxSysEngFire)
    {
        m_fxSysEngFire->Kill();
        m_fxSysEngFire = NULL;
    }

    for (int32 i = 0; i < 2; i++)
    {
        if (m_fxSysProp[i])
        {
            m_fxSysProp[i]->Kill();
            m_fxSysProp[i] = NULL;
        }
    }

    m_VehicleAudioEntity.Terminate();
}

void CBoat::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CBoat::SetupModelNodes()
{
    CVehicleModelInfo *pModelInfo;  // unused (the DWARF lists it, without a location)

    for (int32 i = 0; i < MAX_BOAT_NODES; i++)
        m_aBoatNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aBoatNodes);
}

void CBoat::GetComponentWorldPosition(int32 component, CVector &posn)
{
    RwMatrix *pMatrix = RwFrameGetLTM(m_aBoatNodes[component]);
    posn = *RwMatrixGetPos(pMatrix);
}

bool CBoat::IsComponentPresent(int32 component) const
{
    return true;
}

void CBoat::PreRender()
{
    CVehicle::PreRender();

    m_lightingFromCollision = 0.5f;

    CMatrix matrix;
    CVector posn;
    RpAtomic *pRotorAtomic = NULL;
    RpAtomic **ppAtomicData = &pRotorAtomic;

    SetComponentRotation(m_aBoatNodes[BOAT_RUDDER], ROT_AXIS_Z, -m_fSteerAngle, true);
    SetComponentRotation(m_aBoatNodes[BOAT_REARFLAP_LEFT], ROT_AXIS_Z, -m_fSteerAngle, true);
    SetComponentRotation(m_aBoatNodes[BOAT_REARFLAP_RIGHT], ROT_AXIS_Z, -m_fSteerAngle, true);

    int nPropAlpha = (1.0f - MIN(1.0f, 2.0f * m_fEngineSpeed / (PI / 8.0f))) * 255.0f;
    int32 nCompStatic = BOAT_STATIC_PROP;
    int32 nCompMoving = BOAT_MOVING_PROP;
    float fRotationDirn = 1.0f;

    m_fPropellerAngle += m_fEngineSpeed * CTimer::GetTimeStep();
    while (m_fPropellerAngle > TWOPI)
        m_fPropellerAngle -= TWOPI;

    while (nCompStatic <= BOAT_STATIC_PROP2)
    {
        if (m_aBoatNodes[nCompStatic])
        {
            SetComponentRotation(m_aBoatNodes[nCompStatic], ROT_AXIS_Y, 2.0f * fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aBoatNodes[nCompStatic], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, nPropAlpha);
        }

        if (m_aBoatNodes[nCompMoving])
        {
            SetComponentRotation(m_aBoatNodes[nCompMoving], ROT_AXIS_Y, -fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aBoatNodes[nCompMoving], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, MAX(150 - nPropAlpha, 0));
        }

        nCompStatic += 2;
        nCompMoving += 2;
        fRotationDirn = -1.0f;
    }

    // The Marquis's door (BoatDoor) is the frame in the left flap's slot
    if (GetModelIndex() == MODEL_MARQUIS)
    {
        if (m_aBoatNodes[BOAT_FLAP_LEFT])
        {
            matrix.Attach(RwFrameGetMatrix(m_aBoatNodes[BOAT_FLAP_LEFT]), false);
            posn = matrix.GetTranslate();

            float orien[3] = {0.0f, 0.0f, 0.0f};
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            BoatDoor.Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset);
            orien[BoatDoor.m_nAxis] = BoatDoor.RetDoorAngle();

            matrix.SetRotate(orien[0], orien[1], orien[2]);
            matrix.Translate(posn);
            matrix.UpdateRW();
        }
    }

    if (GetModelIndex() == MODEL_PREDATOR || GetModelIndex() == MODEL_REEFER || GetModelIndex() == MODEL_TROPIC)
    {
        if (m_aBoatNodes[BOAT_MOVING])
        {
            SetComponentRotation(m_aBoatNodes[BOAT_MOVING], ROT_AXIS_Z, m_fScan, true);
            if (CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
                RpAtomicRender((RpAtomic *)GetFirstObject(m_aBoatNodes[BOAT_MOVING]));
        }
        m_fScan += CTimer::GetTimeStep() * 0.02f;
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    float fVelMag = MIN(2.0f * m_vecMoveSpeed.Magnitude(), 1.0f);

    for (int32 i = 0; i < 2; i++)
    {
        RwV3d propPos;
        RwMatrix *pParentMat = GetRwMatrix();

        if (m_fxSysProp[i] == NULL && pParentMat)
        {
            if (m_aBoatNodes[i * 2 + BOAT_STATIC_PROP])
            {
                CVector offset(0.0f, 0.0f, 0.0f);

                propPos = *RwMatrixGetPos(RwFrameGetLTM(m_aBoatNodes[i * 2 + BOAT_STATIC_PROP]));

                pParentMat->pos.x = propPos.x;
                RwMatrixGetPos(pParentMat)->y = propPos.y;
                pParentMat->pos.z = propPos.z;
                RwMatrixUpdate(pParentMat);

                m_fxSysProp[i] = g_fxMan.CreateFxSystem("boat_prop", &offset, pParentMat, false);
                if (m_fxSysProp[i])
                {
                    m_fxSysProp[i]->Play();
                    m_fxSysProp[i]->SetLocalParticles(true);
                    m_fxSysProp[i]->CopyParentMatrix();
                }
            }
        }

        if (m_fxSysProp[i])
        {
            if (!m_nPhysicalFlags.bIsInWater)
            {
                if (m_fxSysProp[i]->GetPlayStatus() == FX_PLAYING)
                    m_fxSysProp[i]->Stop();
            }
            else
            {
                if (m_fxSysProp[i]->GetPlayStatus() == FX_STOPPED)
                    m_fxSysProp[i]->Play();

                propPos = *RwMatrixGetPos(RwFrameGetLTM(m_aBoatNodes[i * 2 + BOAT_STATIC_PROP]));

                pParentMat->pos.x = propPos.x;
                RwMatrixGetPos(pParentMat)->y = propPos.y;
                pParentMat->pos.z = propPos.z;
                RwMatrixUpdate(pParentMat);

                m_fxSysProp[i]->SetMatrix(pParentMat);
                m_fxSysProp[i]->SetConstTime(true, fVelMag);
            }
        }
    }

    DoBoatSplashes(m_fxBuoyancyForce.Magnitude());
}

static RxObjSpace3DVertex KeepWaterOutVertices[4];
static RwImVertexIndex KeepWaterOutIndices[6];

void CBoat::Render()
{
    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;

    if (!CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
        CVehicle::Render();

    if (GetModelIndex() == MODEL_SKIMMER)
        return;

    KeepWaterOutIndices[0] = 0;
    KeepWaterOutIndices[1] = 2;
    KeepWaterOutIndices[2] = 1;
    KeepWaterOutIndices[3] = 1;
    KeepWaterOutIndices[4] = 2;
    KeepWaterOutIndices[5] = 3;

    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[0], 255, 255, 255, 255);
    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[1], 255, 255, 255, 255);
    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[2], 255, 255, 255, 255);
    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[3], 255, 255, 255, 255);
    switch (m_nModelIndex)
    {
    case MODEL_SPEEDER:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.15f, 3.61f, 1.03f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.15f, 3.61f, 1.03f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.15f, 0.06f, 1.03f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.15f, 0.06f, 1.03f);
        break;
    case MODEL_REEFER:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.9f, 2.83f, 1.0f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.9f, 2.83f, 1.0f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.66f, -4.48f, 0.83f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.66f, -4.48f, 0.83f);
        break;
    case MODEL_PREDATOR:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.45f, 1.9f, 0.96f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.45f, 1.9f, 0.96f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.45f, -3.75f, 0.96f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.45f, -3.75f, 0.96f);
        break;
    case MODEL_DINGHY:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -0.797f, 1.641f, 0.573f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 0.797f, 1.641f, 0.573f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -0.865f, -1.444f, 0.509f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 0.865f, -1.444f, 0.509f);
        break;
    case MODEL_COASTG:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -0.663f, 3.565f, 0.382f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 0.663f, 3.565f, 0.382f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.087f, 0.831f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.087f, 0.831f, 0.381f);
        break;
    case MODEL_SQUALO:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.222f, 2.004f, 1.409f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.222f, 2.004f, 1.409f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.24f, -1.367f, 0.846f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.24f, -1.367f, 0.846f);
        break;
    case MODEL_MARQUIS:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.246f, -1.373f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.246f, -1.373f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.023f, -5.322f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.023f, -5.322f, 0.787f);
        break;
    case MODEL_TROPIC:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.886f, -2.347f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.886f, -2.347f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.886f, -4.67f, 0.842f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.886f, -4.67f, 0.842f);
        break;
    case MODEL_LAUNCH:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.0f, 2.5f, 0.3f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.0f, 2.5f, 0.3f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.0f, -5.4f, 0.3f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.0f, -5.4f, 0.3f);
        break;
    default:
        return;
    }

    RwIm3DVertexSetU(&KeepWaterOutVertices[0], 0.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[0], 0.0f);
    RwIm3DVertexSetU(&KeepWaterOutVertices[1], 1.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[1], 0.0f);
    RwIm3DVertexSetU(&KeepWaterOutVertices[2], 0.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[2], 1.0f);
    RwIm3DVertexSetU(&KeepWaterOutVertices[3], 1.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[3], 1.0f);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpWaterTex));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    if (!CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
    {
        RwMatrix TempMat;
        GetMatrix().UpdateRwMatrix(&TempMat);
        if (RwIm3DTransform(KeepWaterOutVertices, 4, &TempMat, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, KeepWaterOutIndices, 6);
            RwIm3DEnd();
        }
    }

    bool bDoSecondPoly = false;  // unused
    if (m_nModelIndex == MODEL_COASTG)
    {
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.087f, 0.831f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.087f, 0.831f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.097f, -2.977f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.097f, -2.977f, 0.381f);

        RwIm3DVertexSetU(&KeepWaterOutVertices[0], 0.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[0], 0.0f);
        RwIm3DVertexSetU(&KeepWaterOutVertices[1], 1.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[1], 0.0f);
        RwIm3DVertexSetU(&KeepWaterOutVertices[2], 0.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[2], 1.0f);
        RwIm3DVertexSetU(&KeepWaterOutVertices[3], 1.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[3], 1.0f);

        if (!CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
        {
            RwMatrix TempMat;
            GetMatrix().UpdateRwMatrix(&TempMat);
            if (RwIm3DTransform(KeepWaterOutVertices, 4, &TempMat, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, KeepWaterOutIndices, 6);
                RwIm3DEnd();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

static TweakFloat BOAT_STEER_SMOOTH_RATE = 0.2f;

void CBoat::ProcessControlInputs(uint8 CtrlNum)
{
    if (CtrlNum < 3)
        nPadNum = CtrlNum;
    else
        nPadNum = 3;

    m_fBrakePedal += (CPad::GetPad(CtrlNum)->GetBrake() / 255.0f - m_fBrakePedal) * 0.1f;
    m_fBrakePedal = MIN(MAX(m_fBrakePedal, 0.0f), 1.0f);

    if (m_fBrakePedal < 0.05f)
    {
        m_fBrakePedal = 0.0f;
        m_fGasPedal = CPad::GetPad(CtrlNum)->GetAccelerate() / 255.0f;
    }
    else
    {
        m_fGasPedal = -0.3f * m_fBrakePedal;
    }

    fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / 128.0f - fSteer) * BOAT_STEER_SMOOTH_RATE *
              CTimer::GetTimeStep();

    fSteer += GetNewSteeringAmt();

    fSteer = CMaths::Max(-1.0f, CMaths::Min(1.0f, fSteer));

    SetSteerAngle(fSteer * (pHandling->fSteeringLock * PI / 180.0f));
}

void CBoat::DebugCode()
{
    if (FindPlayerVehicle(-1, false) == this && !CPad::GetPad(nPadNum)->GetStart() &&
        CPad::GetPad(0)->DPadLeftJustDown())
    {
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
        uint16 nHandlingIndex = pModelInfo->GetHandlingId();
        pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);
        SetupModelNodes();
    }
}

void CBoat::ProcessControl()
{
    float fSpeed = 0.0f;

    m_VehicleAudioEntity.Service();

    PruneWakeTrail();

    ProcessDelayedExplosion();

    if (m_nPhysicalFlags.bRenderScorched)
    {
        if (m_fBuoyancyConstant > m_fMass * 0.008f * 100.0f / 125.0f)
            m_fBuoyancyConstant += m_fMass * -0.001f * 0.008f;
    }

    if (FindPlayerPed(-1)->GetWantedLevel() > 0)
    {
        if (GetModelIndex() == MODEL_PREDATOR)
        {
            CVehicle *pPlayerVehicle = FindPlayerVehicle(-1, false);
            if (pPlayerVehicle && pPlayerVehicle->GetVehicleAppearance() == APR_BOAT)
            {
                switch (AutoPilot.Mission)
                {
                case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
                case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
                case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
                case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
                case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
                {
                    UInt32 timer = CTimer::GetTimeInMilliseconds();
                    if (timer > m_nNextTalkTimer)
                        m_nNextTalkTimer = timer + 4500 + (CGeneral::GetRandomNumber() & 4095);
                    break;
                }
                default:
                    break;
                }
            }
        }
    }

    UpdateClumpAlpha();

    ProcessCarAlarm();
    switch (GetStatus())
    {
    case STATUS_PLAYER:
        m_nBoatFlags.bLockedToXY = false;
        fLockedHeading = BOAT_HEADING_NOT_LOCKED;

        // the player peds' types (PEDTYPE_PLAYER1/2) are their pads' numbers
        if (pDriver)
            ProcessControlInputs(pDriver->m_nPedType);

        if (GetModelIndex() == MODEL_PREDATOR)
            DoFixedMachineGuns();

        DoDriveByShootings();
        break;
    case STATUS_SIMPLE:
        m_nBoatFlags.bLockedToXY = false;
        fLockedHeading = BOAT_HEADING_NOT_LOCKED;

        CCarAI::UpdateCarAI(this);
        CPhysical::ProcessControl();
        m_nBoatFlags.bBoatInWater = true;
        m_nBoatFlags.bBoatEngineInWater = true;
        m_nPhysicalFlags.bIsInWater = true;
        return;
    case STATUS_PHYSICS:
        m_nBoatFlags.bLockedToXY = false;
        fLockedHeading = BOAT_HEADING_NOT_LOCKED;

        CCarAI::UpdateCarAI(this);
        CCarCtrl::SteerAICarWithPhysics(this);
        break;
    case STATUS_ABANDONED:
    case STATUS_WRECKED:
    {
        m_nBoatFlags.bBoatInWater = true;
        m_nBoatFlags.bBoatEngineInWater = true;
        m_nPhysicalFlags.bIsInWater = true;

        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);
        SetBrakePedal(0.5f);
        SetIsHandbrakeOn(false);

        CVector vecTemp = GetPosition() - FindPlayerCentreOfWorld_NoSniperShift(0);
        if (vecTemp.Magnitude() > SECOND_LOD_DISTANCE)
        {
            m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            return;
        }
        break;
    }
    default:
        break;
    }

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_PLAYER_REMOTE)
    {
        float fDesEngineSpeed = 0.0f;
        float fRateOfChange = CPlane::PLANE_ROC_PROP_SPEED;

        if (GetModelIndex() == MODEL_SKIMMER)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED;
        else if (m_fGasPedal != 0.0f)
            fRateOfChange *= 5.0f;

        if (m_fGasPedal > 0.0f)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED +
                              m_fGasPedal * (CPlane::PLANE_MAX_PROP_SPEED - CPlane::PLANE_STD_PROP_SPEED);
        else if (m_fGasPedal < 0.0f)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED +
                              m_fGasPedal * (CPlane::PLANE_STD_PROP_SPEED - CPlane::PLANE_MIN_PROP_SPEED);

        m_fEngineSpeed += CTimer::GetTimeStep() * (fRateOfChange * (fDesEngineSpeed - m_fEngineSpeed));
    }
    else if (m_fEngineSpeed > 0.0f)
    {
        m_fEngineSpeed *= 0.95f;
    }

    float fImpulse = GetDamageImpulseMagnitude() * pHandling->fCollisionDamageMultiplier;
    if (fImpulse > 25.0f && GetStatus() != STATUS_WRECKED && m_nHealth >= VEHICLE_HEALTH_ON_FIRE)
    {
        float OldHealth = m_nHealth;

        ReduceVehicleDamage(fImpulse);

        if (this == FindPlayerVehicle(-1, false))
        {
            if (m_nVehicleFlags.bTakeLessDamage)
                m_nHealth -= (fImpulse - 25.0f) / 6.0f;
            else
                m_nHealth -= (fImpulse - 25.0f) / 2.0f;
        }
        else
        {
            if (fImpulse > 60.0f && pDriver)
                pDriver->Say(CONTEXT_GLOBAL_CRASH_GENERIC, 0, 1.0f, false, false, false);

            if (m_nVehicleFlags.bTakeLessDamage)
                m_nHealth -= (fImpulse - 25.0f) / 12.0f;
            else
                m_nHealth -= (fImpulse - 25.0f) / 4.0f;
        }

        if (OldHealth > 0.0f && m_nHealth <= 0.0f)
        {
            m_nHealth = 1.0f;
            pEntityThatSetUsOnFire = GetDamageEntity();
        }
    }

    if (m_nHealth <= 460.0f && GetStatus() != STATUS_WRECKED)
    {
        if (ABS(GetPosition().x - TheCamera.GetPosition().x) < 200.0f &&
            ABS(GetPosition().y - TheCamera.GetPosition().y) < 200.0f)
        {
            float fSpeedSqr;
            CVector DamagePosition;
            CVector vecParticleSpeed;

            switch (m_nModelIndex)
            {
            case MODEL_SPEEDER:
                DamagePosition = CVector(0.4f, -2.4f, 1.8f);
                break;
            case MODEL_REEFER:
                DamagePosition = CVector(2.0f, -1.0f, 1.5f);
                break;
            default:
                DamagePosition = CVector(-1.5f, -0.5f, 2.2f);
                break;
            }

            if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
            {
                if (m_fxSysEngFire == NULL)
                {
                    RwMatrix *pParentMat = GetRwMatrix();
                    if (pParentMat)
                    {
                        m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_car", &DamagePosition, pParentMat, false);

                        if (m_fxSysEngFire)
                        {
                            m_fxSysEngFire->Play();

                            CEventVehicleOnFire event(this);
                            GetEventGlobalGroup()->Add(event, false);
                        }
                    }
                }

                m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
                if (m_BlowUpTimer > 5000.0f)
                    BlowUpCar(pEntityThatSetUsOnFire, false);
            }
        }
    }
    else
    {
        m_BlowUpTimer = 0.0f;

        if (m_fxSysEngFire)
        {
            m_fxSysEngFire->Kill();
            m_fxSysEngFire = NULL;
        }
    }

    bool bBoatHasHitWall = GetHasHitWall();
    bool bBoatGrounded = false;
    if (GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.1f)
        bBoatGrounded = true;

    CPhysical::ProcessControl();

    ProcessBoatControl(pBoatHandling, fPrevVolume, bBoatHasHitWall, bBoatGrounded);

    if (GetModelIndex() == MODEL_SKIMMER)
    {
        if (m_fEngineSpeed > CPlane::PLANE_MIN_PROP_SPEED || m_vecMoveSpeed.MagnitudeSqr() > 0.05)
            FlyingControl(FLIGHTMODEL_PLANE, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD,
                          FLYING_CONTROL_FROM_PAD);
    }
    else if (CCheat::IsCheatActive(CCheat::FLYINGFISH_CHEAT))
    {
        FlyingControl(FLIGHTMODEL_PLANE_GLIDER, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD,
                      FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD);
    }

    if (m_nBoatFlags.bLockedToXY)
    {
        m_vecMoveSpeed.x = m_vecMoveSpeed.y = 0.0f;

        if (fLockedHeading == BOAT_HEADING_NOT_LOCKED)
        {
            fLockedHeading = GetHeading();
        }
        else
        {
            float fHeadingDiff = fLockedHeading - GetHeading();
            CVector vecOldPos = GetPosition();
            GetMatrix().RotateZ(fHeadingDiff);
            GetMatrix().tx = vecOldPos.x;
            GetMatrix().ty = vecOldPos.y;
            GetMatrix().tz = vecOldPos.z;
        }
    }
}

void CBoat::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    CWorld::Add(this);
}

void CBoat::DisplayHandlingData()
{
    char szBuffer[64];
    int x = 1, y = 3;  // unused (the DWARF: x const 1, y 3 then 4)

    sprintf(szBuffer, "Thrust %3.2f", pHandling->Transmission.m_fEngineAcceleration * pHandling->fMass);

    sprintf(szBuffer, "Rudder Angle  %3.2f", pHandling->fSteeringLock);
}

void CBoat::ModifyHandlingValue(const bool &bPlus)
{
    float fSign = -1.0f;
    int nSign = 1;  // unused

    if (bPlus)
        fSign = 1.0f;

    switch (nCurrentField)
    {
    case 4:
        pHandling->fSteeringLock += fSign;
        break;
    }
}

void CBoat::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    m_vecMoveSpeed.z += 0.13f;

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    m_nHealth = 0.0f;
    DelayedExplosion = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;

    ChangeLawEnforcerState(false);

    CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_BOAT, GetPosition(), 0, true, -1.0f, bInACutscene);

    CDarkel::RegisterCarBlownUpByPlayer(this, 0);

    if (m_aBoatNodes[BOAT_MOVING])
    {
        RpAtomic *pCurrentAtomic = NULL;
        RpAtomic **ppAtomicData = &pCurrentAtomic;

        RwFrameForAllObjects(m_aBoatNodes[BOAT_MOVING], GetBoatAtomicObjectCB, ppAtomicData);
        if (pCurrentAtomic == NULL)
            return;

        CObject *pComponent = new CObject();

        if (pComponent == NULL)
            return;

        pComponent->SetModelIndexNoCreate(379);

        pComponent->RefModelInfo(m_nModelIndex);

        RwMatrix *pMatrix = RwFrameGetLTM(m_aBoatNodes[BOAT_MOVING]);
        RwFrame *pFrame = RwFrameCreate();

        pCurrentAtomic = RpAtomicClone(pCurrentAtomic);
        *RwFrameGetMatrix(pFrame) = *pMatrix;
        RpAtomicSetFrame(pCurrentAtomic, pFrame);

        CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

        pComponent->AttachToRwObject((RwObject *)pCurrentAtomic, true);
        pComponent->m_nFlags.bDontStream = true;

        pComponent->SetMass(10.0f);
        pComponent->SetTurnMass(25.0f);
        pComponent->SetAirResistance(0.99f);
        pComponent->SetElasticity(0.1f);
        pComponent->SetBuoyancyConstant(0.008f * 10.0f / 0.75f);

        CObject::nNoTempObjects++;
        pComponent->ObjectCreatedBy = TEMP_OBJECT;
        pComponent->SetIsStatic(false);
        pComponent->m_nObjectFlags.bIsPickUp = false;

        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000;

        pComponent->m_vecMoveSpeed = m_vecMoveSpeed;
        // An if/else (the line table: the merged store has no location, and 1434-1436 sit before the next statement)
        if (GetMatrix().zz > 0.0f)
            pComponent->m_vecMoveSpeed.z = 0.3f;
        else
            pComponent->m_vecMoveSpeed.z = 0.0f;

        pComponent->m_vecTurnSpeed = m_vecTurnSpeed * 2.0f;
        pComponent->m_vecTurnSpeed.x = 0.5f;

        CVector vecTemp = pComponent->GetPosition() - GetPosition();
        vecTemp.Normalise();
        // The tests read the up vector's z as a member: the line table puts the load 12 columns after the condition's
        // start (GetMatrix().zz). With GetUp().z, the if-block's GetUp() address is CSE'd with the test's and
        // CodeGenPrepare sinks it as a non-inbounds GEP, so the ARM pre-RA load/store optimiser can't prove up.y and
        // vecTemp.x apart and leaves the up.y load after the vecTemp.x store
        if (GetMatrix().zz > 0.0f)
            vecTemp += GetMatrix().GetUp();
        pComponent->GetMatrix().Translate(vecTemp);

        CWorld::Add(pComponent);

        pCurrentAtomic = NULL;
        RwFrameForAllObjects(m_aBoatNodes[BOAT_MOVING], GetBoatAtomicObjectCB, ppAtomicData);
        if (pCurrentAtomic)
            RpAtomicSetFlags(pCurrentAtomic, 0);
    }
}

void CBoat::PruneWakeTrail()
{
    for (uint16 i = 0; i < 32; i++)
    {
        if (m_fWakePtCounters[i] > 0.0f)
        {
            if (m_fWakePtCounters[i] > CTimer::GetTimeStep())
            {
                m_fWakePtCounters[i] -= CTimer::GetTimeStep();
            }
            else
            {
                m_fWakePtCounters[i] = 0.0f;
                m_nNumWakeCoords = i;
                return;
            }
        }
        else
        {
            m_nNumWakeCoords = i;
            return;
        }
    }
}

void CBoat::AddWakePoint(CVector pos)
{
    uint8 boatSpeed = m_vecMoveSpeed.Magnitude() * 100.0f;

    if (m_fWakePtCounters[0] <= 0.0f)
    {
        m_vecWakeCoords[0].x = pos.x;
        m_vecWakeCoords[0].y = pos.y;
        m_fWakeBoatSpeed[0] = boatSpeed;
        m_fWakePtCounters[0] = WAKE_LIFETIME;
        m_nNumWakeCoords = 1;
    }
    else if ((GetPosition().x - m_vecWakeCoords[0].x) * (GetPosition().x - m_vecWakeCoords[0].x) +
                 (GetPosition().y - m_vecWakeCoords[0].y) * (GetPosition().y - m_vecWakeCoords[0].y) >
             MIN_WAKE_INTERVAL * MIN_WAKE_INTERVAL)
    {
        uint16 i;
        if (GetStatus() == STATUS_PLAYER)
            i = MIN(m_nNumWakeCoords, 31);
        else if (VehicleCreatedBy == MISSION_VEHICLE)
            i = MIN(m_nNumWakeCoords, 20);
        else
            i = MIN(m_nNumWakeCoords, 15);

        for (; i != 0; i--)
        {
            m_vecWakeCoords[i] = m_vecWakeCoords[i - 1];
            m_fWakePtCounters[i] = m_fWakePtCounters[i - 1];
            m_fWakeBoatSpeed[i] = m_fWakeBoatSpeed[i - 1];
        }

        m_vecWakeCoords[0].x = pos.x;
        m_vecWakeCoords[0].y = pos.y;
        m_fWakePtCounters[0] = WAKE_LIFETIME;
        m_fWakeBoatSpeed[0] = boatSpeed;

        if (m_nNumWakeCoords < 32)
            m_nNumWakeCoords++;
    }
}

void CBoat::FillBoatList()
{
    int16 nBoats = 0;

    memset(apFrameWakeGeneratingBoats, 0, sizeof(apFrameWakeGeneratingBoats));

    float fBoatCamDistSqr = -999.9f, fBoatOffsetX, fBoatOffsetY, fBoatCamDotProd;
    float fCamX = TheCamera.GetPosition().x;
    float fCamY = TheCamera.GetPosition().y;

    float fCamForwardX = TheCamera.m_cameraMatrix.GetForward().x;
    float fCamForwardY = TheCamera.m_cameraMatrix.GetForward().y;
    float fCamForwardMag = CMaths::Sqrt(fCamForwardX * fCamForwardX + fCamForwardY * fCamForwardY);
    if (fCamForwardMag > 0.0f)
    {
        fCamForwardX /= fCamForwardMag;
        fCamForwardY /= fCamForwardMag;
    }

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && ((CBoat *)pVehicle)->m_nNumWakeCoords)
        {
            fBoatOffsetX = pVehicle->GetPosition().x - fCamX;
            fBoatOffsetY = pVehicle->GetPosition().y - fCamY;
            fBoatCamDotProd = fCamForwardX * fBoatOffsetX + fCamForwardY * fBoatOffsetY;
            if (fBoatCamDotProd <= 100.0f && fBoatCamDotProd >= -15.0f &&
                (fBoatCamDistSqr = fBoatOffsetX * fBoatOffsetX + fBoatOffsetY * fBoatOffsetY) <= 6400.0f)
            {
                if (nBoats < 4)
                {
                    apFrameWakeGeneratingBoats[nBoats] = (CBoat *)pVehicle;
                    nBoats++;
                }
                else
                {
                    int16 nClosestBoat = -1;
                    float fClosestBoatDistSqr = 999999.9f;
                    float fBoatDistSqr;
                    float fTestBoatOffsetX, fTestBoatOffsetY;

                    for (int16 j = 0; j < 4; j++)
                    {
                        fTestBoatOffsetX = apFrameWakeGeneratingBoats[j]->GetPosition().x - fCamX;
                        fTestBoatOffsetY = apFrameWakeGeneratingBoats[j]->GetPosition().y - fCamY;
                        if ((fBoatDistSqr = fTestBoatOffsetX * fTestBoatOffsetX + fTestBoatOffsetY * fTestBoatOffsetY) <
                            fClosestBoatDistSqr)
                        {
                            fClosestBoatDistSqr = fBoatDistSqr;
                            nClosestBoat = j;
                        }
                    }

                    if (nClosestBoat != -1 &&
                        (fBoatCamDistSqr < fClosestBoatDistSqr || pVehicle->GetStatus() == STATUS_PLAYER))
                        apFrameWakeGeneratingBoats[nClosestBoat] = (CBoat *)pVehicle;
                }
            }
        }
    }
}

bool CBoat::IsSectorAffectedByWake(CVector2D CentreCoords, float SemiSize, CBoat **apBoatList)
{
    int nFoundBoats = 0;
    CBoat *pBoat;
    float fRadius = 0.0f;

    if (apFrameWakeGeneratingBoats[0] == NULL)
        return false;

    for (int16 i = 0; i < 4; i++)
    {
        pBoat = apFrameWakeGeneratingBoats[i];
        if (pBoat == NULL)
            break;

        for (int16 j = 0; j < pBoat->m_nNumWakeCoords; j++)
        {
            fRadius = fShapeLength * j + fShapeTime * (WAKE_LIFETIME - pBoat->m_fWakePtCounters[j]);
            if (CMaths::Abs(pBoat->m_vecWakeCoords[j].x - CentreCoords.x) < fRadius + SemiSize &&
                CMaths::Abs(pBoat->m_vecWakeCoords[j].y - CentreCoords.y) < fRadius + SemiSize)
            {
                apBoatList[nFoundBoats] = pBoat;
                nFoundBoats++;
                break;
            }
        }
    }

    return nFoundBoats != 0;
}

float fTimeMult = 1.2f / CBoat::WAKE_LIFETIME;
static int16 nWakeSkipCounters[4];
static int16 nWakeSkipCounterVertex[4];

float CBoat::IsVertexAffectedByWake(CVector Coords, CBoat *pBoat, int16 nWakeQuadrant, bool bForceCheck)
{
    float fRadius, fRadiusSqr = 0.0f;
    float xdiff, ydiff;
    float fRangeSqr = 0.0f;
    float fRangeDiffApprox;

    if (bForceCheck == true)
    {
        nWakeSkipCounters[nWakeQuadrant] = 0;
        nWakeSkipCounterVertex[nWakeQuadrant] = 8;
    }
    else if (nWakeSkipCounters[nWakeQuadrant] > 0)
    {
        return 0.0f;
    }

    for (int16 j = 0; j < pBoat->m_nNumWakeCoords; j++)
    {
        fRadius = fShapeLength * j + fShapeTime * (WAKE_LIFETIME - pBoat->m_fWakePtCounters[j]);
        fRadiusSqr = fRadius * fRadius;

        xdiff = pBoat->m_vecWakeCoords[j].x - Coords.x;
        ydiff = pBoat->m_vecWakeCoords[j].y - Coords.y;

        fRangeSqr = xdiff * xdiff + ydiff * ydiff;
        if (fRangeSqr < fRadiusSqr)
        {
            nWakeSkipCounterVertex[nWakeQuadrant] = 0;
            return 1.0f - MIN(1.0f, CMaths::Sqrt(fRangeSqr / fRadiusSqr) * fRangeMult +
                                        fTimeMult * (WAKE_LIFETIME - pBoat->m_fWakePtCounters[j]));
        }

        fRangeDiffApprox = fRangeSqr - fRadiusSqr;
        if (fRangeDiffApprox > 20.0f)
            nWakeSkipCounterVertex[nWakeQuadrant] =
                nWakeSkipCounterVertex[nWakeQuadrant] > 3 ? 3 : nWakeSkipCounterVertex[nWakeQuadrant];
        else if (fRangeDiffApprox > 10.0f)
            nWakeSkipCounterVertex[nWakeQuadrant] =
                nWakeSkipCounterVertex[nWakeQuadrant] > 2 ? 2 : nWakeSkipCounterVertex[nWakeQuadrant];
    }

    return 0.0f;
}

void CBoat::CheckForSkippingCalculations()
{
    for (int16 i = 0; i < 4; i++)
    {
        if (nWakeSkipCounterVertex[i] > 0 && nWakeSkipCounterVertex[i] < 8)
        {
            nWakeSkipCounters[i] =
                nWakeSkipCounters[i] > nWakeSkipCounterVertex[i] ? nWakeSkipCounters[i] - 1 : nWakeSkipCounterVertex[i];
        }
        else if (nWakeSkipCounters[i] > 0)
        {
            nWakeSkipCounters[i] -= 1;
        }

        nWakeSkipCounterVertex[i] = 8;
    }
}
