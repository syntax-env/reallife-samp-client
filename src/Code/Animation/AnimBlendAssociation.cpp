#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendNode.h"
#include "AnimBlendSequence.h"
#include "AnimManager.h"
#include "RpAnimBlend.h"
#include "../RwStuff/MemoryMgr.h"

bool gbInAnimCallback;

CAnimBlendStaticAssociation::CAnimBlendStaticAssociation()
    : m_bitsFlag(0),
      m_animId(-1),
      m_animGrp(-1),
      m_pAnimBlendSequences(NULL),
      m_pAnimBlendHierarchy(NULL)
{
}

CAnimBlendStaticAssociation::CAnimBlendStaticAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
    : m_bitsFlag(0),
      m_animId(-1),
      m_animGrp(-1),
      m_pAnimBlendSequences(NULL)
{
    Init(pClump, pAnimBlendHierarchy);
}

CAnimBlendStaticAssociation::~CAnimBlendStaticAssociation()
{
    FreeSequenceArray();
}

void CAnimBlendStaticAssociation::Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
{
    int32 i;

    if (pClump == NULL)
    {
        m_pAnimBlendHierarchy = pAnimBlendHierarchy;
        return;
    }

    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);

    m_iNumAnimBlendNodes = pAnimBlendClump->GetNumberOfBones();

    AllocateSequenceArray(m_iNumAnimBlendNodes);

    m_pAnimBlendHierarchy = pAnimBlendHierarchy;

    for (i = 0; i < pAnimBlendHierarchy->GetNumSequences(); i++)
    {
        CAnimBlendSequence *pSeq = pAnimBlendHierarchy->GetAnimSequence(i);
        AnimBlendFrameData *pFrameData;

        if (pSeq->HasBoneTag())
            pFrameData = RpAnimBlendClumpFindBone(pClump, pSeq->GetBoneTag());
        else
            pFrameData = RpAnimBlendClumpFindFrameFromHashKey(pClump, pSeq->GetNameHashKey());

        if (pFrameData)
        {
            int32 index = pFrameData - pAnimBlendClump->GetFrameDataArray();
            if (pSeq->GetNumKeyFrames() > 0)
                m_pAnimBlendSequences[index] = pSeq;
        }
    }
}

void CAnimBlendStaticAssociation::AllocateSequenceArray(int32 num)
{
    m_pAnimBlendSequences = (CAnimBlendSequence **)CMemoryMgr::Malloc(num * sizeof(CAnimBlendSequence *));
    for (int32 i = 0; i < num; i++)
        m_pAnimBlendSequences[i] = NULL;
}

void CAnimBlendStaticAssociation::FreeSequenceArray()
{
    if (m_pAnimBlendSequences)
        CMemoryMgr::Free(m_pAnimBlendSequences);
}

CAnimBlendAssociation::CAnimBlendAssociation()
    : m_bitsFlag(0),
      m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_animId(-1),
      m_animGrp(-1),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL),
      m_pAnimBlendHierarchy(NULL)
{
    ClearListLink(&m_list);
}

CAnimBlendAssociation::CAnimBlendAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
    : m_bitsFlag(0),
      m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_animId(-1),
      m_animGrp(-1),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL)
{
    ClearListLink(&m_list);

    Init(pClump, pAnimBlendHierarchy);
}

CAnimBlendAssociation::CAnimBlendAssociation(CAnimBlendAssociation &assoc)
    : m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL)
{
    ClearListLink(&m_list);

    Init(assoc);

    ReferenceAnimBlock();
}

CAnimBlendAssociation::CAnimBlendAssociation(CAnimBlendStaticAssociation &assoc)
    : m_fTimeStep(0.0f),
      m_fBlendAmount(1.0f),
      m_fBlendDelta(0.0f),
      m_fCurrentTime(0.0f),
      m_fSpeed(1.0f),
      m_cbType(ABCB_NONE),
      m_pAnimBlendNodes(NULL)
{
    ClearListLink(&m_list);

    Init(assoc);

    ReferenceAnimBlock();
}

CAnimBlendAssociation::~CAnimBlendAssociation()
{
    FreeAnimBlendNodeArray();

    RemoveListLink(&m_list);

    if (IsFlagSet(ABA_FLAG_REFERENCE_BLOCK))
        CAnimManager::RemoveAnimBlockRef(m_pAnimBlendHierarchy->GetAnimBlock());
}

void CAnimBlendAssociation::Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy)
{
    int32 i;

    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);

    m_iNumAnimBlendNodes = pAnimBlendClump->GetNumberOfBones();

    AllocateAnimBlendNodeArray(m_iNumAnimBlendNodes);

    for (i = 0; i < m_iNumAnimBlendNodes; i++)
        m_pAnimBlendNodes[i].SetAssociation(this);

    m_pAnimBlendHierarchy = pAnimBlendHierarchy;

    for (i = 0; i < pAnimBlendHierarchy->GetNumSequences(); i++)
    {
        CAnimBlendSequence *pSeq = pAnimBlendHierarchy->GetAnimSequence(i);
        AnimBlendFrameData *pFrameData;

        if (pSeq->HasBoneTag())
            pFrameData = RpAnimBlendClumpFindBone(pClump, pSeq->GetBoneTag());
        else
            pFrameData = RpAnimBlendClumpFindFrameFromHashKey(pClump, pSeq->GetNameHashKey());

        if (pFrameData)
        {
            int32 index = pFrameData - pAnimBlendClump->GetFrameDataArray();
            if (pSeq->GetNumKeyFrames() > 0)
            {
                CAnimBlendNode *pNode = &m_pAnimBlendNodes[index];
                pNode->SetSequence(pSeq);
            }
        }
    }
}

void CAnimBlendAssociation::Init(CAnimBlendAssociation &assoc)
{
    m_pAnimBlendHierarchy = assoc.m_pAnimBlendHierarchy;
    m_iNumAnimBlendNodes = assoc.m_iNumAnimBlendNodes;
    m_bitsFlag = assoc.m_bitsFlag;
    m_animId = assoc.m_animId;
    m_animGrp = assoc.m_animGrp;

    AllocateAnimBlendNodeArray(m_iNumAnimBlendNodes);

    for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
    {
        m_pAnimBlendNodes[i] = assoc.m_pAnimBlendNodes[i];
        m_pAnimBlendNodes[i].SetAssociation(this);
    }
}

void CAnimBlendAssociation::Init(CAnimBlendStaticAssociation &assoc)
{
    m_pAnimBlendHierarchy = assoc.m_pAnimBlendHierarchy;
    m_iNumAnimBlendNodes = assoc.m_iNumAnimBlendNodes;
    m_bitsFlag = assoc.m_bitsFlag;
    m_animId = assoc.m_animId;
    m_animGrp = assoc.m_animGrp;

    AllocateAnimBlendNodeArray(m_iNumAnimBlendNodes);

    for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
    {
        m_pAnimBlendNodes[i].SetSequence(assoc.m_pAnimBlendSequences[i]);
        m_pAnimBlendNodes[i].SetAssociation(this);
    }
}

void CAnimBlendAssociation::AllocateAnimBlendNodeArray(int32 num)
{
    m_pAnimBlendNodes = (CAnimBlendNode *)CMemoryMgr::MallocAlign((num * sizeof(CAnimBlendNode) + 63) & ~63, 64);

    for (int32 i = 0; i < num; i++)
        m_pAnimBlendNodes[i].Init();
}

void CAnimBlendAssociation::FreeAnimBlendNodeArray()
{
    if (m_pAnimBlendNodes)
        CMemoryMgr::FreeAlign(m_pAnimBlendNodes);
}

void CAnimBlendAssociation::ReferenceAnimBlock()
{
    if (IsFlagSet(ABA_FLAG_REFERENCE_BLOCK))
        return;

    CAnimManager::AddAnimBlockRef(m_pAnimBlendHierarchy->GetAnimBlock());
    SetFlag(ABA_FLAG_REFERENCE_BLOCK);
}

void CAnimBlendAssociation::SetCurrentTime(float fCurrentTime)
{
    m_fCurrentTime = fCurrentTime;

    while (m_fCurrentTime >= m_pAnimBlendHierarchy->GetTotalTime())
    {
        if (!IsFlagSet(ABA_FLAG_ISLOOPED))
        {
            m_fCurrentTime = m_pAnimBlendHierarchy->GetTotalTime();
            break;
        }

        m_fCurrentTime -= m_pAnimBlendHierarchy->GetTotalTime();
    }

    CAnimManager::UncompressAnimation(m_pAnimBlendHierarchy);

    if (m_pAnimBlendHierarchy->IsRunningCompressed())
    {
        for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
        {
            if (m_pAnimBlendNodes[i].GetSequence())
                m_pAnimBlendNodes[i].SetupKeyFrameCompressed();
        }
    }
    else
    {
        for (int32 i = 0; i < m_iNumAnimBlendNodes; i++)
        {
            if (m_pAnimBlendNodes[i].GetSequence())
                m_pAnimBlendNodes[i].FindKeyFrame(m_fCurrentTime);
        }
    }
}

void CAnimBlendAssociation::SyncAnimation(CAnimBlendAssociation *pAssociation)
{
    float timeRatio = pAssociation->GetCurrentTime() / pAssociation->GetTotalTime();
    SetCurrentTime(timeRatio * GetTotalTime());
}

CAnimBlendNode *CAnimBlendAssociation::GetNode(int32 iNodeNum)
{
    return &m_pAnimBlendNodes[iNodeNum];
}

void CAnimBlendAssociation::Start(float fStartTime)
{
    SetFlag(ABA_FLAG_ISPLAYING);
    SetCurrentTime(fStartTime);
}

void CAnimBlendAssociation::SetBlendTo(float fBlendToAmount, float fBlendDelta)
{
    float fNewBlendDelta = (fBlendToAmount - m_fBlendAmount) * fBlendDelta;
    SetBlendDelta(fNewBlendDelta);
}

void CAnimBlendAssociation::SetBlend(float fBlendAmount, float fBlendDelta)
{
    SetBlendAmount(fBlendAmount);
    SetBlendDelta(fBlendDelta);
}

void CAnimBlendAssociation::SetDeleteCallback(CAnimBlendAssocationCallback cb, void *pData)
{
    m_cbType = ABCB_DELETE;
    m_cb = cb;
    m_pCBData = pData;
}

void CAnimBlendAssociation::SetFinishCallback(CAnimBlendAssocationCallback cb, void *pData)
{
    m_cbType = ABCB_FINISH;
    m_cb = cb;
    m_pCBData = pData;
}
