#pragma once

#include "../Core/Endianness.h"

class CPed;
class CPtrList;
class CVector;

class CMoveStateStrings
{
    const char *m_sMoveStateNone;
    const char *m_sMoveStateStill;
    const char *m_sMoveStateTurnL;
    const char *m_sMoveStateTurnR;
    const char *m_sMoveStateWalk;
    const char *m_sMoveStateRun;
    const char *m_sMoveStateSprint;
public:
    static CMoveStateStrings *GetMoveStateStrings();
    ~CMoveStateStrings();
    const char *GetMoveStateString(const int iMoveState);
private:
    CMoveStateStrings();
};

class CPedDebugVisualiser
{
public:
    static uint8 nDisplayDebugInfo;
    class CTextDisplayFlags
    {
    public:
        bool m_bDisplayAnimList;
        bool m_bDisplayTasks;
        bool m_bDisplayPersonality;
        bool m_bDisplayMoveState;
        CTextDisplayFlags();
        ~CTextDisplayFlags() {}
    };
private:
    static CPedDebugVisualiser::CTextDisplayFlags m_textDisplayFlags;
public:
    CPedDebugVisualiser();
    ~CPedDebugVisualiser();
    void VisualiseAll();
    void VisualisePedsNearPlayer();
    void VisualisePlayer();
    static void SwitchDebugDisplay();
    static uint8 GetDebugDisplay();
private:
    void SetRenderStates();
    void VisualiseText(const CPed &ped) const;
    void VisualiseBoundingVolumes(CPed &ped) const;
    void VisualiseHitSidesToPlayer(CPed &ped) const;
    void VisualiseEvents(const CPed &ped) const;
    void VisualiseTasks(const CPed &ped) const;
    void VisualisePosition(const CPed &ped) const;
    void VisualiseFOV(const CPed &ped) const;
    void VisualisePed(const CPed &) const;
    void VisualiseNearbyAttractors(const CPed &ped) const;
    void VisualiseAttractorsInPtrList(CPtrList &ptrList, const CPed &ped) const;
    void VisualiseOneAttractor(const CVector &vPos, const CVector &vQueueDir, const CVector &vUseDir,
                               const CVector &vForwardDir) const;
    void VisualiseTextViaMenu(const CPed &ped) const;
};
