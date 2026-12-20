#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"

// Names ours, not the original's (unconfirmed): divisors for the packed recording's signed-byte fields.
#define VEHICLE_RECORDING_MATRIX_SCALE 127.0f
#define VEHICLE_RECORDING_STEER_SCALE 20.0f
#define VEHICLE_RECORDING_PEDAL_SCALE 100.0f

class CMatrix;
class CVector;
class CVehicle;
class CVehicleRecordingStreaming;
class CVehicleStateEachFrame;

class CVehicleStateEachFrame
{
public:
    UInt32 TimeInRecording;
    Int16 SpeedX;
    Int16 SpeedY;
    Int16 SpeedZ;
    Int8 Matrix_xx;
    Int8 Matrix_yx;
    Int8 Matrix_zx;
    Int8 Matrix_xy;
    Int8 Matrix_yy;
    Int8 Matrix_zy;
    Int8 SteerAngle;
    Int8 Gas;
    Int8 Brake;
    Int8 HandBrake;
    float CoorsX;
    float CoorsY;
    float CoorsZ;
    float GetSpeedX() { return SpeedX / 16383.5f; }
    float GetSpeedY() { return SpeedY / 16383.5f; }
    float GetSpeedZ() { return SpeedZ / 16383.5f; }
    void SetSpeedX(float);
    void SetSpeedY(float);
    void SetSpeedZ(float);
};

class CVehicleRecordingStreaming
{
public:
    Int32 FileNameNumber;
    UInt8 *pRecordingData;
    Int32 RecordingDataSize;
    UInt8 NumTimesUsed;
};

// CVehicleRecording's capacities. Names ours, not the original's (unconfirmed).
#define MAX_PLAYBACKS 16
#define MAX_RECORDINGS 475

class CVehicleRecording
{
public:
    static CVehicle *pVehicleForPlayback[MAX_PLAYBACKS];
    static UInt8 *pPlaybackBuffer[MAX_PLAYBACKS];
    static Int32 PlaybackIndex[MAX_PLAYBACKS];
    static Int32 PlaybackBufferSize[MAX_PLAYBACKS];
    static float PlaybackRunningTime[MAX_PLAYBACKS];
    static float PlaybackSpeed[MAX_PLAYBACKS];
    static bool bPlaybackGoingOn[MAX_PLAYBACKS];
    static bool bPlaybackLooped[MAX_PLAYBACKS];
    static bool bPlaybackPaused[MAX_PLAYBACKS];
    static bool bUseCarAI[MAX_PLAYBACKS];
    static UInt8 DisplayMode[MAX_PLAYBACKS];
    static Int32 PlayBackStreamingIndex[MAX_PLAYBACKS];
    static CVehicleRecordingStreaming StreamingArray[MAX_RECORDINGS];
    static Int32 NumPlayBackFiles;
    static void InitAtStartOfGame();
    static void Init();
    static void ShutDown();
    static void SaveOrRetrieveDataForThisFrame();
    static void StoreInfoForMatrix(CMatrix *, CVehicleStateEachFrame *);
    static void StoreInfoForCar(CVehicle *, CVehicleStateEachFrame *);
    static void RestoreInfoForMatrix(CMatrix &mat, CVehicleStateEachFrame *pCarState);
    static void RestoreInfoForCar(CVehicle *pCar, CVehicleStateEachFrame *pCarState, bool bAnimEnd);
    static void InterpolateInfoForCar(CVehicle *pCar, CVehicleStateEachFrame *pCarState, float Interp);
    static void StartPlaybackRecordedCar(CVehicle *pCar, UInt32 FileNum, bool bArgUseCarAI, bool bLooped);
    static void SetRecordingToPointClosestToCoors(Int32 C, CVector Coors);
    static void StopPlaybackRecordedCar(CVehicle *pCar);
    static void StopPlaybackWithIndex(Int32 C);
    static bool IsPlaybackGoingOnForCar(CVehicle *pCar);
    static bool IsPlaybackPausedForCar(CVehicle *pCar);
    static void SetPlaybackSpeed(CVehicle *pCar, float Speed);
    static void ChangeCarPlaybackToUseAI(CVehicle *pVeh);
    static void PausePlaybackRecordedCar(CVehicle *pCar);
    static void UnpausePlaybackRecordedCar(CVehicle *pCar);
    static void SkipToEndAndStopPlaybackRecordedCar(CVehicle *pCar);
    static void SkipForwardInRecording(CVehicle *pCar, float Dist);
    static void RenderLineSegment(Int32 &PointsStored);
    static void Render();
    static Int32 RegisterRecordingFile(const char *pFilename);
    static Int32 FindIndexWithFileNameNumber(Int32 ArgFileNameNumber);
    static Int32 GetRecordingNumber(int32);
    static void RequestRecordingFile(Int32 FileNameNo);
    static bool HasRecordingFileBeenLoaded(Int32 FileNameNo);
    static void RemoveRecordingFile(Int32 FileNameNo);
    static void Load(RwStream *pStream, Int32 Index, Int32 FileSize);
    static void SmoothRecording(Int32 Index);
    static void RemoveAllRecordingsThatArentUsed();
};
