#include "record.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/MemoryMgr.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/train.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include <stdio.h>

CVehicle *CVehicleRecording::pVehicleForPlayback[MAX_PLAYBACKS];
UInt8 *CVehicleRecording::pPlaybackBuffer[MAX_PLAYBACKS];
Int32 CVehicleRecording::PlaybackIndex[MAX_PLAYBACKS];
Int32 CVehicleRecording::PlaybackBufferSize[MAX_PLAYBACKS];
float CVehicleRecording::PlaybackRunningTime[MAX_PLAYBACKS];
float CVehicleRecording::PlaybackSpeed[MAX_PLAYBACKS];
bool CVehicleRecording::bPlaybackGoingOn[MAX_PLAYBACKS];
bool CVehicleRecording::bPlaybackLooped[MAX_PLAYBACKS];
bool CVehicleRecording::bPlaybackPaused[MAX_PLAYBACKS];
bool CVehicleRecording::bUseCarAI[MAX_PLAYBACKS];
UInt8 CVehicleRecording::DisplayMode[MAX_PLAYBACKS];
Int32 CVehicleRecording::PlayBackStreamingIndex[MAX_PLAYBACKS];
CVehicleRecordingStreaming CVehicleRecording::StreamingArray[MAX_RECORDINGS];
Int32 CVehicleRecording::NumPlayBackFiles;

void CVehicleRecording::InitAtStartOfGame()
{
    for (Int32 C = 0; C < MAX_RECORDINGS; C++)
    {
        StreamingArray[C].pRecordingData = NULL;
    }

    Init();
}

void CVehicleRecording::Init()
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        pVehicleForPlayback[C] = NULL;
        pPlaybackBuffer[C] = NULL;
        bPlaybackGoingOn[C] = false;
        bPlaybackPaused[C] = false;
    }

    for (C = 0; C < MAX_RECORDINGS; C++)
    {
        StreamingArray[C].pRecordingData = NULL;
        StreamingArray[C].NumTimesUsed = 0;
    }
}

void CVehicleRecording::ShutDown()
{
    for (Int32 C = 0; C < MAX_RECORDINGS; C++)
    {
        if (StreamingArray[C].pRecordingData)
        {
            CMemoryMgr::Free(StreamingArray[C].pRecordingData);
            StreamingArray[C].pRecordingData = NULL;
            CStreaming::RemoveModel(C + RESOURCE_ID_RRR);
        }
    }
}

void CVehicleRecording::StartPlaybackRecordedCar(CVehicle *pCar, UInt32 FileNum, bool bArgUseCarAI, bool bLooped)
{
    Int32 C;
    Int32 StreamingIndex = FindIndexWithFileNameNumber(FileNum);

    C = 0;
    while (C < MAX_PLAYBACKS && bPlaybackGoingOn[C])
        C++;

    if (StreamingArray[StreamingIndex].pRecordingData == NULL)
    {
        RequestRecordingFile(FileNum);
        CStreaming::LoadAllRequestedModels(false);
    }

    pVehicleForPlayback[C] = pCar;
    REGREF(pCar, (CEntity **)&pVehicleForPlayback[C]);
    PlaybackIndex[C] = 0;
    PlaybackRunningTime[C] = 0.0f;
    PlaybackSpeed[C] = 1.0f;
    bPlaybackLooped[C] = bLooped;

    PlayBackStreamingIndex[C] = StreamingIndex;

    pPlaybackBuffer[C] = StreamingArray[StreamingIndex].pRecordingData;

    PlaybackBufferSize[C] = StreamingArray[StreamingIndex].RecordingDataSize;

    StreamingArray[StreamingIndex].NumTimesUsed++;

    bPlaybackGoingOn[C] = true;
    bPlaybackPaused[C] = false;
    bUseCarAI[C] = bArgUseCarAI;

    if (bArgUseCarAI == true)
    {
        pVehicleForPlayback[C]->AutoPilot.Mission = CAutoPilot::MISSION_FOLLOW_RECORDED_PATH;
        SetRecordingToPointClosestToCoors(C, pCar->GetPosition());
    }
    else
    {
        pVehicleForPlayback[C]->m_nPhysicalFlags.bInfiniteMass = true;
        pVehicleForPlayback[C]->m_nPhysicalFlags.bInfiniteMassFixed = false;
    }

    pVehicleForPlayback[C]->AutoPilot.RecordingNumber = C;
}

void CVehicleRecording::SetRecordingToPointClosestToCoors(Int32 C, CVector Coors)
{
    Int32 IndexInRecording;
    float NearestDist = 999999.9f;

    for (IndexInRecording = 0; IndexInRecording < PlaybackBufferSize[C];
         IndexInRecording += sizeof(CVehicleStateEachFrame))
    {
        CVehicleStateEachFrame *pVehState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][IndexInRecording];
        float Distance = (Coors - CVector(pVehState->CoorsX, pVehState->CoorsY, pVehState->CoorsZ)).Magnitude();
        if (Distance < NearestDist)
        {
            PlaybackIndex[C] = IndexInRecording;
            NearestDist = Distance;
        }
    }
}

void CVehicleRecording::StopPlaybackRecordedCar(CVehicle *pCar)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
        {
            StopPlaybackWithIndex(C);
            return;
        }
    }
}

void CVehicleRecording::StopPlaybackWithIndex(Int32 C)
{
    Int32 StreamingIndex;

    if (pVehicleForPlayback[C])
    {
        pVehicleForPlayback[C]->AutoPilot.RecordingNumber = -1;
        pVehicleForPlayback[C]->m_nPhysicalFlags.bInfiniteMass = false;
    }

    pVehicleForPlayback[C] = NULL;

    pPlaybackBuffer[C] = NULL;
    PlaybackBufferSize[C] = 0;
    bPlaybackGoingOn[C] = false;
    StreamingIndex = PlayBackStreamingIndex[C];
    StreamingArray[StreamingIndex].NumTimesUsed--;

    if (StreamingArray[StreamingIndex].NumTimesUsed == 0)
    {
        CMemoryMgr::Free(StreamingArray[StreamingIndex].pRecordingData);
        StreamingArray[StreamingIndex].pRecordingData = NULL;
        CStreaming::RemoveModel(StreamingIndex + RESOURCE_ID_RRR);
    }
}

bool CVehicleRecording::IsPlaybackGoingOnForCar(CVehicle *pCar)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
        {
            return true;
        }
    }
    return false;
}

// original bug: finds the car's playback but never reads bPlaybackPaused, so it always returns false
bool CVehicleRecording::IsPlaybackPausedForCar(CVehicle *pCar)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
        {
            break;
        }
    }
    return false;
}

void CVehicleRecording::SetPlaybackSpeed(CVehicle *pCar, float Speed)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
        {
            PlaybackSpeed[C] = Speed;
            return;
        }
    }
}

void CVehicleRecording::PausePlaybackRecordedCar(CVehicle *pCar)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
            break;
    }

    bPlaybackPaused[C] = true;  // original bug: writes past the arrays (C is 16) when the car has no playback
}

void CVehicleRecording::UnpausePlaybackRecordedCar(CVehicle *pCar)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
            break;
    }

    bPlaybackPaused[C] = false;
}

void CVehicleRecording::ChangeCarPlaybackToUseAI(CVehicle *pVeh)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pVeh)
            break;
    }

    bUseCarAI[C] = true;
    pVeh->AutoPilot.Mission = CAutoPilot::MISSION_FOLLOW_RECORDED_PATH;
    SetRecordingToPointClosestToCoors(C, pVeh->GetPosition());
    pVeh->m_nPhysicalFlags.bInfiniteMass = false;
    pVeh->ProcessControlCollisionCheck(false);
    pVeh->SetStatus(STATUS_PHYSICS);
}

void CVehicleRecording::SkipToEndAndStopPlaybackRecordedCar(CVehicle *pCar)
{
    Int32 C;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
            break;
    }

    if (C < MAX_PLAYBACKS)
    {
        pVehicleForPlayback[C]->m_nPhysicalFlags.bInfiniteMass = false;
        CVehicleStateEachFrame *pLastVehState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackBufferSize[C]];
        pLastVehState--;
        RestoreInfoForCar(pVehicleForPlayback[C], pLastVehState, false);

        pVehicleForPlayback[C]->ProcessControlCollisionCheck(false);

        pVehicleForPlayback[C] = NULL;
        pPlaybackBuffer[C] = NULL;
        PlaybackBufferSize[C] = 0;
        bPlaybackGoingOn[C] = false;
        pCar->AutoPilot.RecordingNumber = -1;
        Int32 StreamingIndex = PlayBackStreamingIndex[C];
        StreamingArray[StreamingIndex].NumTimesUsed--;

        if (StreamingArray[StreamingIndex].NumTimesUsed == 0)
        {
            CMemoryMgr::Free(StreamingArray[StreamingIndex].pRecordingData);
            StreamingArray[StreamingIndex].pRecordingData = NULL;
            CStreaming::RemoveModel(StreamingIndex + RESOURCE_ID_RRR);
        }
    }
}

void CVehicleRecording::SaveOrRetrieveDataForThisFrame()
{
    for (Int32 C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C])
        {
            if (pVehicleForPlayback[C] == NULL || pVehicleForPlayback[C]->m_nPhysicalFlags.bRenderScorched)
            {
                StopPlaybackWithIndex(C);
            }
            else if (!bUseCarAI[C])
            {
                if (!bPlaybackPaused[C])
                {
                    PlaybackRunningTime[C] +=
                        PlaybackSpeed[C] *
                        (CTimer::GetTimeInMilliseconds() - CTimer::GetPPPPreviousTimeInMilliseconds()) * 0.25f;
                }

                CVehicleStateEachFrame *pVehState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackIndex[C]];
                CVehicleStateEachFrame *pVehNextState = pVehState + 1;

                while (PlaybackRunningTime[C] > pVehNextState->TimeInRecording &&
                       pVehNextState < (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackBufferSize[C]])
                {
                    PlaybackIndex[C] += sizeof(CVehicleStateEachFrame);
                    pVehState++;
                    pVehNextState++;
                }

                while (PlaybackRunningTime[C] < pVehState->TimeInRecording &&
                       pVehState > (CVehicleStateEachFrame *)pPlaybackBuffer[C])
                {
                    PlaybackIndex[C] -= sizeof(CVehicleStateEachFrame);
                    pVehState--;
                    pVehNextState--;
                }

                if (pVehNextState < (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackBufferSize[C]])
                {
                    RestoreInfoForCar(pVehicleForPlayback[C], pVehState, false);
                    float Interpolation = (PlaybackRunningTime[C] - pVehState->TimeInRecording) /
                                          (pVehNextState->TimeInRecording - pVehState->TimeInRecording);
                    InterpolateInfoForCar(pVehicleForPlayback[C], pVehNextState, Interpolation);

                    if (pVehicleForPlayback[C]->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                    {
                        ((CTrain *)pVehicleForPlayback[C])->FindPositionOnTrackFromCoors();
                    }

                    pVehicleForPlayback[C]->ProcessControlCollisionCheck(false);
                    pVehicleForPlayback[C]->RemoveAndAdd();
                    pVehicleForPlayback[C]->UpdateRwMatrix();
                    pVehicleForPlayback[C]->UpdateRwFrame();

                    MarkSurroundingEntitiesForCollisionWithTrain(pVehicleForPlayback[C]->GetPosition(), 5.0f,
                                                                 pVehicleForPlayback[C], true);
                }
                else if (bPlaybackLooped[C])
                {
                    PlaybackRunningTime[C] = 0.0f;
                    PlaybackIndex[C] = 0;
                }
                else
                {
                    StopPlaybackRecordedCar(pVehicleForPlayback[C]);
                }
            }
        }
    }
}

// the recording keeps the right and forward vectors as bytes scaled by 127, the up vector is their cross product
void CVehicleRecording::RestoreInfoForMatrix(CMatrix &mat, CVehicleStateEachFrame *pCarState)
{
    CVector ThirdVec;

    mat.xx = pCarState->Matrix_xx / VEHICLE_RECORDING_MATRIX_SCALE;
    mat.yx = pCarState->Matrix_yx / VEHICLE_RECORDING_MATRIX_SCALE;
    mat.zx = pCarState->Matrix_zx / VEHICLE_RECORDING_MATRIX_SCALE;
    mat.xy = pCarState->Matrix_xy / VEHICLE_RECORDING_MATRIX_SCALE;
    mat.yy = pCarState->Matrix_yy / VEHICLE_RECORDING_MATRIX_SCALE;
    mat.zy = pCarState->Matrix_zy / VEHICLE_RECORDING_MATRIX_SCALE;

    ThirdVec = CrossProduct(mat.GetRight(), mat.GetForward());
    mat.xz = ThirdVec.x;
    mat.yz = ThirdVec.y;
    mat.zz = ThirdVec.z;

    mat.tx = pCarState->CoorsX;
    mat.ty = pCarState->CoorsY;
    mat.tz = pCarState->CoorsZ;
}

void CVehicleRecording::RestoreInfoForCar(CVehicle *pCar, CVehicleStateEachFrame *pCarState, bool bAnimEnd)
{
    RestoreInfoForMatrix(pCar->GetMatrix(), pCarState);

    pCar->m_vecMoveSpeed.x = pCarState->GetSpeedX();
    pCar->m_vecMoveSpeed.y = pCarState->GetSpeedY();
    pCar->m_vecMoveSpeed.z = pCarState->GetSpeedZ();

    pCar->m_vecTurnSpeed.x = 0.0f;
    pCar->m_vecTurnSpeed.y = 0.0f;
    pCar->m_vecTurnSpeed.z = 0.0f;

    pCar->m_fSteerAngle = pCarState->SteerAngle / VEHICLE_RECORDING_STEER_SCALE;
    pCar->m_fGasPedal = pCarState->Gas / VEHICLE_RECORDING_PEDAL_SCALE;
    pCar->m_fBrakePedal = pCarState->Brake / VEHICLE_RECORDING_PEDAL_SCALE;
    if (pCarState->HandBrake)
        pCar->m_nVehicleFlags.bIsHandbrakeOn = true;
    else
        pCar->m_nVehicleFlags.bIsHandbrakeOn = false;

    if (bAnimEnd)
    {
        pCar->m_fGasPedal = 0.0f;
        pCar->m_fBrakePedal = 0.0f;
        pCar->m_vecMoveSpeed.x = 0.0f;
        pCar->m_vecMoveSpeed.y = 0.0f;
        pCar->m_vecMoveSpeed.z = 0.0f;
        pCar->m_nVehicleFlags.bIsHandbrakeOn = false;
    }

    if (pCar->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)pCar)->m_nBikeFlags.bGettingPickedUp = false;
        ((CBike *)pCar)->m_nBikeFlags.bOnSideStand = false;
    }
}

void CVehicleRecording::InterpolateInfoForCar(CVehicle *pCar, CVehicleStateEachFrame *pCarState, float Interp)
{
    CMatrix TempMatr;
    CMatrix TempMatr2(pCar->GetMatrix());

    RestoreInfoForMatrix(TempMatr, pCarState);
    TempMatr.Scale(Interp);
    TempMatr.tx *= Interp;
    TempMatr.ty *= Interp;
    TempMatr.tz *= Interp;

    TempMatr2.Scale(1.0f - Interp);
    TempMatr2.tx *= 1.0f - Interp;
    TempMatr2.ty *= 1.0f - Interp;
    TempMatr2.tz *= 1.0f - Interp;

    pCar->GetMatrix() = TempMatr + TempMatr2;

    pCar->m_vecMoveSpeed.x = (1.0f - Interp) * pCar->m_vecMoveSpeed.x + pCarState->GetSpeedX() * Interp;
    pCar->m_vecMoveSpeed.y = (1.0f - Interp) * pCar->m_vecMoveSpeed.y + pCarState->GetSpeedY() * Interp;
    pCar->m_vecMoveSpeed.z = (1.0f - Interp) * pCar->m_vecMoveSpeed.z + pCarState->GetSpeedZ() * Interp;
}

void CVehicleRecording::SkipForwardInRecording(CVehicle *pCar, float Dist)
{
    Int32 C;
    CVehicleStateEachFrame *pOldState, *pNewState;
    bool bDone;

    for (C = 0; C < MAX_PLAYBACKS; C++)
    {
        if (bPlaybackGoingOn[C] && pVehicleForPlayback[C] == pCar)
            break;
    }

    bDone = false;
    pNewState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackIndex[C]];

    while (!bDone)
    {
        if (Dist > 0.0f)
        {
            if (PlaybackIndex[C] < PlaybackBufferSize[C] - sizeof(CVehicleStateEachFrame))
            {
                pOldState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackIndex[C]];
                PlaybackIndex[C] += sizeof(CVehicleStateEachFrame);
                pNewState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackIndex[C]];
                Dist -= CMaths::Sqrt((pOldState->CoorsX - pNewState->CoorsX) * (pOldState->CoorsX - pNewState->CoorsX) +
                                     (pOldState->CoorsY - pNewState->CoorsY) * (pOldState->CoorsY - pNewState->CoorsY));

                if (Dist <= 0.0f)
                    bDone = true;
            }
            else
            {
                bDone = true;
            }
        }
        else
        {
            if (PlaybackIndex[C] > sizeof(CVehicleStateEachFrame))
            {
                pOldState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackIndex[C]];
                PlaybackIndex[C] -= sizeof(CVehicleStateEachFrame);
                pNewState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackIndex[C]];
                Dist += CMaths::Sqrt((pOldState->CoorsX - pNewState->CoorsX) * (pOldState->CoorsX - pNewState->CoorsX) +
                                     (pOldState->CoorsY - pNewState->CoorsY) * (pOldState->CoorsY - pNewState->CoorsY));

                if (Dist >= 0.0f)
                    bDone = true;
            }
            else
            {
                bDone = true;
            }
        }
    }

    PlaybackRunningTime[C] = pNewState->TimeInRecording;

    if (bUseCarAI[C])
    {
        pNewState = (CVehicleStateEachFrame *)&pPlaybackBuffer[C][PlaybackIndex[C]];

        RestoreInfoForCar(pVehicleForPlayback[C], pNewState, false);
        pVehicleForPlayback[C]->ProcessControlCollisionCheck(false);
    }
}

void CVehicleRecording::RenderLineSegment(Int32 &PointsStored)
{
    if (PointsStored >= 2)
    {
        for (Int32 C = 0; C < PointsStored - 1; C++)
        {
            TempBufferRenderIndexList[C * 2] = C;
            TempBufferRenderIndexList[C * 2 + 1] = C + 1;
        }

        if (RwIm3DTransform(TempVertexBuffer.m_3d, PointsStored, NULL, 0))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPELINELIST, TempBufferRenderIndexList, PointsStored * 2 - 2);
            RwIm3DEnd();
        }
    }

    PointsStored = 0;
}

void CVehicleRecording::Render()
{
}

Int32 CVehicleRecording::RegisterRecordingFile(const char *pFilename)
{
    Int32 FileNameNo = 850;

    if (sscanf(pFilename, "carrec%d", &FileNameNo) == 0)
    {
        sscanf(pFilename, "CARREC%d", &FileNameNo);
    }

    StreamingArray[NumPlayBackFiles].FileNameNumber = FileNameNo;
    StreamingArray[NumPlayBackFiles].pRecordingData = NULL;
    return NumPlayBackFiles++;
}

Int32 CVehicleRecording::FindIndexWithFileNameNumber(Int32 ArgFileNameNumber)
{
    for (Int32 C = 0; C < NumPlayBackFiles; C++)
    {
        if (StreamingArray[C].FileNameNumber == ArgFileNameNumber)
        {
            return C;
        }
    }

    return 0;
}

void CVehicleRecording::RequestRecordingFile(Int32 FileNameNo)
{
    Int32 Index = FindIndexWithFileNameNumber(FileNameNo);
    CStreaming::RequestModel(Index + RESOURCE_ID_RRR, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
}

bool CVehicleRecording::HasRecordingFileBeenLoaded(Int32 FileNameNo)
{
    Int32 Index = FindIndexWithFileNameNumber(FileNameNo);
    return StreamingArray[Index].pRecordingData != NULL;
}

void CVehicleRecording::RemoveRecordingFile(Int32 FileNameNo)
{
    for (Int32 C = 0; C < MAX_RECORDINGS; C++)
    {
        if (StreamingArray[C].FileNameNumber == FileNameNo && StreamingArray[C].pRecordingData &&
            StreamingArray[C].NumTimesUsed == 0)
        {
            CMemoryMgr::Free(StreamingArray[C].pRecordingData);
            StreamingArray[C].pRecordingData = NULL;
            CStreaming::RemoveModel(C + RESOURCE_ID_RRR);
        }
    }
}

void CVehicleRecording::Load(RwStream *pStream, Int32 Index, Int32 FileSize)
{
    StreamingArray[Index].pRecordingData = (UInt8 *)CMemoryMgr::Malloc(FileSize);
    StreamingArray[Index].RecordingDataSize = RwStreamRead(pStream, StreamingArray[Index].pRecordingData, 9999999);
    RwStreamClose(pStream, NULL);

    Int32 IndexInFile = 0;
    while (IndexInFile < StreamingArray[Index].RecordingDataSize)
    {
        CVehicleStateEachFrame *pVehState = &((CVehicleStateEachFrame *)StreamingArray[Index]
                                                  .pRecordingData)[IndexInFile / sizeof(CVehicleStateEachFrame)];

        if (pVehState->TimeInRecording == 0 && IndexInFile != 0)
        {
            StreamingArray[Index].RecordingDataSize = IndexInFile;
        }

        IndexInFile += sizeof(CVehicleStateEachFrame);
    }

    SmoothRecording(Index);
}

void CVehicleRecording::SmoothRecording(Int32 Index)
{
    UInt8 *pRecording = StreamingArray[Index].pRecordingData;

    Int32 IndexInArray = sizeof(CVehicleStateEachFrame);
    while (IndexInArray < StreamingArray[Index].RecordingDataSize - sizeof(CVehicleStateEachFrame))
    {
        CVehicleStateEachFrame *pOldState =
            (CVehicleStateEachFrame *)&pRecording[IndexInArray - sizeof(CVehicleStateEachFrame)];
        CVehicleStateEachFrame *pCurrentState = (CVehicleStateEachFrame *)&pRecording[IndexInArray];
        CVehicleStateEachFrame *pNewState =
            (CVehicleStateEachFrame *)&pRecording[IndexInArray + sizeof(CVehicleStateEachFrame)];

        pCurrentState->TimeInRecording = (pOldState->TimeInRecording + pNewState->TimeInRecording) * 0.5f;
        IndexInArray += sizeof(CVehicleStateEachFrame);
    }
}

void CVehicleRecording::RemoveAllRecordingsThatArentUsed()
{
    for (Int32 C = 0; C < MAX_RECORDINGS; C++)
    {
        if (StreamingArray[C].pRecordingData && StreamingArray[C].NumTimesUsed == 0)
        {
            CMemoryMgr::Free(StreamingArray[C].pRecordingData);
            StreamingArray[C].pRecordingData = NULL;
            CStreaming::RemoveModel(C + RESOURCE_ID_RRR);
        }
    }
}
