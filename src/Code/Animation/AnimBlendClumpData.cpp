#include "AnimBlendClumpData.h"
#include "../RwStuff/MemoryMgr.h"

CAnimBlendClumpData::CAnimBlendClumpData()
{
    ClearListLink(&m_list);
    m_numFrames = 0;
    m_pExtractedVelocity = NULL;
    m_pFrameDataArray = NULL;
}

CAnimBlendClumpData::~CAnimBlendClumpData()
{
    RemoveListLink(&m_list);

    if (m_pFrameDataArray)
        CMemoryMgr::FreeAlign(m_pFrameDataArray);
}

void CAnimBlendClumpData::SetNumberOfBones(int32 num)
{
    if (m_pFrameDataArray)
        CMemoryMgr::FreeAlign(m_pFrameDataArray);

    m_pFrameDataArray =
        (AnimBlendFrameData *)CMemoryMgr::MallocAlign((num * sizeof(AnimBlendFrameData) + 63) & ~63, 64);
    m_numBones = num;
}

void CAnimBlendClumpData::ForAllFrames(AnimBlendFrameCallback cb, void *pData)
{
    for (int32 i = 0; i < m_numFrames; i++)
        cb(&m_pFrameDataArray[i], pData);
}

void CAnimBlendClumpData::LoadFramesIntoSPR()
{
}

void CAnimBlendClumpData::ForAllFramesInSPR(AnimBlendFrameCallback cb, void *pData, uint32 addr)
{
}
