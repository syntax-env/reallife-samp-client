#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Templates/Pool.h"

class CBoundBox
{
public:
    CVector m_vecMin;
    CVector m_vecMax;
    CBoundBox();
    CBoundBox(CVector vecMin, CVector vecMax)
    {
        m_vecMin = vecMin;
        m_vecMax = vecMax;
    }
    bool IsPointWithin(const CVector &vecTest);
};

class CStuntJump
{
public:
    CBoundBox m_bbStart;
    CBoundBox m_bbEnd;
    CVector m_vecCamera;
    int32 m_iScore;
    bool m_bPassed;
    bool m_bFound;
};

typedef class CPool<CStuntJump, CStuntJump> CStuntJumpPool;

#define NUM_STUNT_JUMPS (256)

class CStuntJumpManager
{
public:
    static CStuntJumpPool *mp_poolStuntJumps;
private:
    static CStuntJump *mp_Active;
    static bool m_bActive;
    static bool m_bHitReward;
    static int32 m_iTimer;
    static int32 m_iNumCompleted;
    static int32 m_iNumJumps;
public:
    enum JumpState
    {
        JUMP_INACTIVE,
        JUMP_JUMPING,
        JUMP_LANDED,
    };
private:
    static CStuntJumpManager::JumpState m_jumpState;
public:
    static void Init();
    static void Shutdown();
    static void ShutdownForRestart();
    static void Update();
    static void Render();
    static int32 AddOne(const CBoundBox &r_bbStart, const CBoundBox &r_bbEnd, const CVector &r_vecCamera, int32 iScore);
    static void SetActive(bool bNewState);
    static int32 GetNumStuntJumps() { return m_iNumJumps; }
    static bool Save();
    static bool Load();
};
