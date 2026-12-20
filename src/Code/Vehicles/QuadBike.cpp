#include "QuadBike.h"
#include "Bike.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/Pad.h"
#include "../Control/record.h"
#include "../Control/cheat.h"
#include "../FrontEnd/HID.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskTypes.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"

CQuadBike::CQuadBike(int nModelIndex, UInt8 CreatedBy)
    : CAutomobile(nModelIndex, CreatedBy, false)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    RideAnimData.m_animGroup = ANIM_QUAD_PED;

    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    pBikeHandling = mod_HandlingManager.GetBikePointer(nHandlingIndex);

    m_vehicleType = VEHICLE_TYPE_QUADBIKE;

    m_fSwingArmLength = 0.0f;
    m_fForkYOffset = 0.0f;
    m_fForkZOffset = 0.0f;
    m_fSteerAngleTan = 0.0f;

    SetupSuspensionLines();

    m_fSteerAngle = 0.0f;
    bWheelieForCamera = false;
}

CQuadBike::~CQuadBike()
{
}

void CQuadBike::SetupSuspensionLines()
{
    m_fSwingArmLength = 1.0f;

    CAutomobile::SetupSuspensionLines();
}

void CQuadBike::ResetSuspension()
{
    CAutomobile::ResetSuspension();
}

CVector vecQuadResistance(0.995f, 0.995f, 1.0f);

bool bDoQuadDamping = true;

// The original declares four tweak floats here (QuadBike.cpp:104-108): QUAD_RESISTANCE_INAIR_X = 0.995f,
// QUAD_SPEED_DAMP_X, QUAD_SPEED_DAMP_Y and QUAD_SPEED_DAMPEXTRA_Y = 1.0f. The DWARF lists them in the order of their
// first use (DAMP_X, DAMP_Y, RESISTANCE_INAIR_X, DAMPEXTRA_Y), so the other two are in ProcessControl's wheelie and
// stoppie branches, but which of the 0.995f literals and which (folded) 1.0f they are is unconfirmed: the line table
// merges those branches.
static TweakFloat QUAD_SPEED_DAMP_X = 0.5f;
static TweakFloat QUAD_SPEED_DAMP_Y = 1.0f;

void CQuadBike::ProcessControl()
{
    if (GetStatus() == STATUS_PLAYER && bDoQuadDamping)
    {
        float fSpeedMultX = QUAD_SPEED_DAMP_X;
        float fSpeedMultY = QUAD_SPEED_DAMP_Y;
        CVector TurnResistance = vecQuadResistance;
        CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

        // a ratio of 1 is a fully extended suspension line: that wheel is off the ground
        if (m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f && m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f)
        {
            fSpeedMultX = 0.995f;

            if ((m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f || m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f) &&
                GetMatrix().GetForward().z > 0.0f)
            {
                TurnResistance.x -=
                    MIN(0.07f, 0.25f * CMaths::Abs(pBikeHandling->fWheelieBalancePoint - GetMatrix().GetForward().z));
            }
            else
            {
                TurnResistance.x = 0.995f;
            }
        }
        // original bug: the rear wheels' contact counters (4 on contact, counting down to 0 after it), not their
        // ratios as above, so this stoppie branch only runs when both counters happen to be exactly 1
        else if (m_aWheelCounts[REAR_LEFT_WHEEL] == 1.0f && m_aWheelCounts[REAR_RIGHT_WHEEL] == 1.0f)
        {
            fSpeedMultX = 0.995f;

            if (GetMatrix().GetForward().z < 0.0f)
            {
                TurnResistance.x *=
                    MIN(0.1f, 0.3f * CMaths::Abs(pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z)) +
                    0.9f;
            }
        }

        TurnResistance.x *= 1.0f / (1.0f + fSpeedMultX * m_vecTurnSpeedTemp.x * m_vecTurnSpeedTemp.x);

        TurnResistance.y *= 1.0f / (1.0f + fSpeedMultY * m_vecTurnSpeedTemp.y * m_vecTurnSpeedTemp.y);

        TurnResistance.x = CMaths::Pow(TurnResistance.x, CTimer::GetTimeStep());
        TurnResistance.y = CMaths::Pow(TurnResistance.y, CTimer::GetTimeStep());

        float fTempTurnForceX = m_vecTurnSpeedTemp.x * TurnResistance.x - m_vecTurnSpeedTemp.x;
        float fTempTurnForceY = m_vecTurnSpeedTemp.y * TurnResistance.y - m_vecTurnSpeedTemp.y;

        TurnResistance = -1.0f * GetMatrix().GetUp() * fTempTurnForceY * m_fTurnMass;
        CVector TurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);

        TurnResistance = GetMatrix().GetUp() * fTempTurnForceX * m_fTurnMass;
        TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);
    }

    CAutomobile::ProcessControl();
}

static TweakFloat QUAD_INAIR_ROTF = 0.0015f;
static TweakFloat QUAD_INAIR_ROTLIM = 0.03f;
static TweakFloat QUAD_INAIR_MOUSE_MULT = 0.01f;

bool CQuadBike::ProcessAI(uint32 &nProcContFlags)
{
    if (GetStatus() != STATUS_PLAYER)
    {
        return CAutomobile::ProcessAI(nProcContFlags);
    }

    CColModel *pColModel = &GetColModel();

    AutoPilot.SlowingDownForCar = false;
    AutoPilot.SlowingDownForPed = false;

    if (AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
    {
        return false;
    }

    m_vecCOM = pHandling->CentreOfMass;

    if (pDriver && pDriver->IsPlayer())
    {
        PruneReferences();

        if (pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN) ||
            pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
            pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
            pDriver->GetPedState() == PED_ARRESTED)
        {
            SetIsHandbrakeOn(true);
            SetBrakePedal(1.0f);
            SetGasPedal(0.0f);
        }
        else
        {
            CPad *pPad = NULL;

            if (pDriver && pDriver->IsPlayer())
            {
                ProcessControlInputs(((CPlayerPed *)pDriver)->m_nPedType);
                pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
            }

            float fLeanForce = 0.0f;
            float fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetRight());

            if (RideAnimData.m_fLeanFwd < 0.0f && fRotSpeed < pBikeHandling->fLeanBakCOMMult)
            {
                if (nNoOfContactWheels)
                {
                    if (GetBrakePedal() == 0.0f && !GetIsHandbrakeOn())
                    {
                        fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanBakForceMult *
                                     CMaths::Min(m_vecMoveSpeed.Magnitude(), 0.1f);
                    }
                }
                else
                {
                    fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * QUAD_INAIR_ROTF;
                }

                fLeanForce *= CTimer::GetTimeStep();

                ApplyTurnForce(-fLeanForce * GetMatrix().GetUp(), m_vecCOM + GetMatrix().GetForward());
            }
            else if (RideAnimData.m_fLeanFwd > 0.0f && fRotSpeed > -pBikeHandling->fLeanFwdCOMMult)
            {
                if (nNoOfContactWheels)
                {
                    if (GetBrakePedal() > 0.0f)
                    {
                        fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanFwdForceMult *
                                     CMaths::Min(m_vecMoveSpeed.Magnitude(), 0.1f);
                    }
                }
                else
                {
                    fLeanForce = RideAnimData.m_fLeanFwd * m_fTurnMass * QUAD_INAIR_ROTF;
                }

                fLeanForce *= CTimer::GetTimeStep();

                ApplyTurnForce(-fLeanForce * GetMatrix().GetUp(), m_vecCOM + GetMatrix().GetForward());
            }

            if (m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f && m_aWheelRatios[REAR_LEFT_WHEEL] == 1.0f &&
                m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f && m_aWheelRatios[REAR_RIGHT_WHEEL] == 1.0f && pPad)
            {
                float fStickX = pPad->GetSteeringLeftRight() * (1.0f / 128.0f);

                if (CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD && CMaths::Abs(fStickX) < 0.05f)
                {
                    fStickX =
                        CMaths::Min(1.5f, CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().x * QUAD_INAIR_MOUSE_MULT));
                }

                if (GetIsHandbrakeOn())
                {
                    if ((DotProduct(m_vecTurnSpeed, GetMatrix().GetUp()) < QUAD_INAIR_ROTLIM && fStickX < 0.0f) ||
                        (DotProduct(m_vecTurnSpeed, GetMatrix().GetUp()) > -QUAD_INAIR_ROTLIM && fStickX > 0.0f))
                    {
                        ApplyTurnForce((fStickX * CTimer::GetTimeStep() * QUAD_INAIR_ROTF * m_fTurnMass) *
                                           GetMatrix().GetRight(),
                                       m_vecCOM + GetMatrix().GetForward());
                    }
                }
                else if (!pPad->GetAccelerate())
                {
                    if ((DotProduct(m_vecTurnSpeed, GetMatrix().GetForward()) < QUAD_INAIR_ROTLIM && fStickX < 0.0f) ||
                        (DotProduct(m_vecTurnSpeed, GetMatrix().GetForward()) > -QUAD_INAIR_ROTLIM && fStickX > 0.0f))
                    {
                        ApplyTurnForce((fStickX * CTimer::GetTimeStep() * QUAD_INAIR_ROTF * m_fTurnMass) *
                                           GetMatrix().GetRight(),
                                       m_vecCOM + GetMatrix().GetUp());
                    }
                }
            }

            float fLeanRateOfChange = CMaths::Pow(pBikeHandling->fDesLeanReturnFrac, CTimer::GetTimeStep());
            RideAnimData.m_fLeanAngle = fLeanRateOfChange * RideAnimData.m_fLeanAngle +
                                        (1.0f - fLeanRateOfChange) * (pBikeHandling->fFullAnimAngle * m_fSteerAngle /
                                                                      (-pHandling->fSteeringLock * PI / 180.0f));

            DoDriveByShootings();

            if (CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT))
            {
                DoHoverSuspensionRatios();
            }
        }
    }

    return false;
}

void CQuadBike::ProcessControlInputs(uint8 CtrlNum)
{
    CAutomobile::ProcessControlInputs(CtrlNum);

    RideAnimData.m_fLeanFwd +=
        (-CPad::GetPad(CtrlNum)->GetSteeringUpDown() * (1.0f / 128.0f) - RideAnimData.m_fLeanFwd) * 0.2f *
        CTimer::GetTimeStep();
    RideAnimData.m_fLeanFwd = MIN(MAX(RideAnimData.m_fLeanFwd, -1.0f), 1.0f);

    if (CPad::GetPad(CtrlNum)->DisablePlayerControls)
    {
        RideAnimData.m_fLeanFwd = 0.0f;
    }
}

void CQuadBike::ProcessSuspension()
{
    CAutomobile::ProcessSuspension();
}

void CQuadBike::ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim)
{
    if (!m_nFlags.bOffscreen)
    {
        CBike::ProcessRiderAnims(pPed, this, &RideAnimData, pBikeHandling, 0);
    }
}

float QUAD_HBSTEER_ANIM_MULT = -0.4f;

void CQuadBike::PreRender()
{
    CAutomobile::PreRender();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    float fDiffWheelZ;
    float fAngY;
    CMatrix matrix;
    CVector wheelPosn, posn;

    pModelInfo->GetWheelPosn(REAR_LEFT_WHEEL, wheelPosn, false);
    SetTransmissionRotation(m_aCarNodes[QUAD_REAR_AXLE], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL],
                            m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], wheelPosn, false);

    pModelInfo->GetWheelPosn(FRONT_LEFT_WHEEL, wheelPosn, false);

    if (m_aCarNodes[QUAD_SUSPENSION_LF])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[QUAD_SUSPENSION_LF]), false);
        posn = matrix.GetTranslate();

        fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] - wheelPosn.z;

        fAngY = CMaths::ATan2(fDiffWheelZ, CMaths::Abs(wheelPosn.x));

        matrix.SetRotateY(fAngY);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[QUAD_SUSPENSION_RF])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[QUAD_SUSPENSION_RF]), false);
        posn = matrix.GetTranslate();

        // the left wheel's position, mirrored
        fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL] - wheelPosn.z;

        fAngY = CMaths::ATan2(fDiffWheelZ, CMaths::Abs(wheelPosn.x));

        matrix.SetRotateY(-fAngY);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[QUAD_HANDLEBARS])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[QUAD_HANDLEBARS]), false);
        posn = matrix.GetTranslate();

        matrix.SetRotateZ(QUAD_HBSTEER_ANIM_MULT * RideAnimData.m_fAnimLeanLeft);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
}

void CQuadBike::Fix()
{
    Damage.ResetDamageStatus();

    Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
    Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);

    m_nVehicleFlags.bIsDamaged = false;

    RpClumpForAllAtomics((RpClump *)m_pRwObject, CVehicleModelInfo::HideAllComponentsAtomicCB,
                         (void *)VEHICLE_ATOMIC_DAMAGED);

    Damage.SetWheelStatus(FRONT_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_RIGHT_WHEEL, DT_WHEEL_INTACT);
}

void CQuadBike::SetupDamageAfterLoad()
{
    if (m_aCarNodes[QUAD_BODY_F])
    {
        SetBumperDamage(FRONT_BUMPER, false);
    }

    if (m_aCarNodes[QUAD_BODY_R])
    {
        SetDoorDamage(BONNET, false);
    }
}
