#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/Crime.h"
#include "../Core/dma.h"

// name ours, not the original's (unconfirmed)
#define NUM_SCANNER_SLOTS 5  // the sounds in each of a dialogue's two sections

class CAEPoliceScannerAudioEntity;
class CAESound;
class CVector;

typedef struct
{
    short BankID;
    short SoundID;
} tScannerSlot;

class CAEPoliceScannerAudioEntity : public CAEAudioEntity
{
    static uint32 s_NextNewScannerDialogueTime;
    static Bool8 s_bScannerDisabled;
    static Int16 s_nScannerPlaybackState;
    static CAEPoliceScannerAudioEntity *s_pPSControlling;
    static tScannerSlot s_ScannerSlotFirst[NUM_SCANNER_SLOTS];
    static tScannerSlot s_ScannerSlotSecond[NUM_SCANNER_SLOTS];
    static Int16 s_SlotState[NUM_SCANNER_SLOTS];
    static tScannerSlot *s_pCurrentSlots;
    static uint32 s_nPlaybackStartTime;
    static uint32 s_nAbortPlaybackTime;
    static Bool8 s_bStoppingScanner;
    static Int16 s_nSectionPlaying;
    static CAESound *s_pSound;
    static float s_fVolumeOffset;
public:
    CAEPoliceScannerAudioEntity() {}
    ~CAEPoliceScannerAudioEntity();
    static void StaticInitialise();
    static void Service();
    static void Reset();
    static void DisableScanner(Bool8 bCurtail, Bool8 bInstantCurtail);
    static void EnableScanner();
    static void StopScanner(Bool8 bInstantStop);
    void AddAudioEvent(tAudioEvent AudioEvent, eCrimeType CrimeType, const CVector &vPosition);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
private:
    static void PopulateScannerDialogueLists(tScannerSlot *pScannerSlotFirst, tScannerSlot *pScannerSlotSecond);
    static Bool8 CanWePlayNewScannerDialogue();
    static void LoadSlots();
    static void FinishedPlayingScannerDialogue();
    void PlayPoliceScannerDialogue(tScannerSlot *pCrimeSlots, tScannerSlot *pLastSeenSlots);
    void PlayLoadedDialogue();
    void PrepSlots();
};
