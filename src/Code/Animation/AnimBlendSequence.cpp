#include "AnimBlendSequence.h"
#include "../Core/KeyGen.h"
#include "../Maths/Quaternion.h"
#include "../RwStuff/MemoryMgr.h"

CAnimBlendSequence::CAnimBlendSequence()
{
    m_bitsFlag = 0;
    m_iNumKeyFrames = 0;
    m_pKeyFrames = NULL;
    m_boneTag = -1;
}

CAnimBlendSequence::~CAnimBlendSequence()
{
    if (!IsFlagSet(SEQ_KEYFRAMES_IN_BLOCK))
    {
        if (m_pKeyFrames)
            CMemoryMgr::Free(m_pKeyFrames);
    }
}

void CAnimBlendSequence::SetName(const char *pName)
{
    m_nameHashKey = CKeyGen::GetUppercaseKey(pName);
}

void CAnimBlendSequence::SetBoneTag(int32 tag)
{
    if (tag != -1)
    {
        m_boneTag = tag;
        SetFlag(SEQ_HAS_BONETAG);
    }
}

uint32 CAnimBlendSequence::GetDataSize(bool bAsCompressed)
{
    if (bAsCompressed)
    {
        if (IsFlagSet(SEQ_KEYFRAMES_HAVE_TRANSLATION))
            return m_iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrame);
        else
            return m_iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrameNoTrans);
    }
    else
    {
        if (IsFlagSet(SEQ_KEYFRAMES_HAVE_TRANSLATION))
            return m_iNumKeyFrames * sizeof(CAnimBlendKeyFrame);
        else
            return m_iNumKeyFrames * sizeof(CAnimBlendKeyFrameNoTrans);
    }
}

void CAnimBlendSequence::SetNumFrames(int32 iNumKeyFrames, bool bHasTranslation, bool bCompressed, uint8 *pKeyMem)
{
    if (bHasTranslation)
    {
        SetFlag(SEQ_KEYFRAMES_HAVE_ROTATION | SEQ_KEYFRAMES_HAVE_TRANSLATION);

        if (pKeyMem == NULL)
            pKeyMem = (uint8 *)CMemoryMgr::Malloc(
                iNumKeyFrames * (bCompressed ? sizeof(CCompressedAnimBlendKeyFrame) : sizeof(CAnimBlendKeyFrame)));
    }
    else
    {
        SetFlag(SEQ_KEYFRAMES_HAVE_ROTATION);

        if (pKeyMem == NULL)
            pKeyMem =
                (uint8 *)CMemoryMgr::Malloc(iNumKeyFrames * (bCompressed ? sizeof(CCompressedAnimBlendKeyFrameNoTrans)
                                                                         : sizeof(CAnimBlendKeyFrameNoTrans)));
    }

    m_pKeyFrames = pKeyMem;
    m_iNumKeyFrames = iNumKeyFrames;
    if (bCompressed)
        SetFlag(SEQ_KEYFRAMES_COMPRESSED);
}

void CAnimBlendSequence::RemoveQuaternionFlips()
{
    if (m_iNumKeyFrames < 2)
        return;

    QuaternionData q = GetKeyFrame(0).m_quatRotation;

    for (int32 i = 1; i < m_iNumKeyFrames; i++)
    {
        CAnimBlendKeyFrame &key2 = GetKeyFrame(i);

        float fCosT = DotProduct(q, key2.m_quatRotation);
        if (fCosT < 0.0f)
        {
            key2.m_quatRotation.v[0] = -key2.m_quatRotation.v[0];
            key2.m_quatRotation.v[1] = -key2.m_quatRotation.v[1];
            key2.m_quatRotation.v[2] = -key2.m_quatRotation.v[2];
            key2.m_quatRotation.v[3] = -key2.m_quatRotation.v[3];
        }
        q = key2.m_quatRotation;
    }
}

void CAnimBlendSequence::Uncompress(uint8 *pDataBlock)
{
    int32 i;

    if (m_iNumKeyFrames == 0)
        return;

    if (IsFlagSet(SEQ_KEYFRAMES_HAVE_TRANSLATION))
    {
        CAnimBlendKeyFrame *pKeys;
        if (pDataBlock)
            pKeys = (CAnimBlendKeyFrame *)pDataBlock;
        else
            pKeys = (CAnimBlendKeyFrame *)CMemoryMgr::Malloc(m_iNumKeyFrames * sizeof(CAnimBlendKeyFrame));

        CCompressedAnimBlendKeyFrame *pCompKeys = (CCompressedAnimBlendKeyFrame *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            DecompressQuaternion(pKeys[i].m_quatRotation, pCompKeys[i].m_quatRotation);
            pKeys[i].m_fDeltaTime = DecompressKeyframeTimeFloat(pCompKeys[i].m_fDeltaTime);
            DecompressAnimTranslationVector(pKeys[i].m_vecTranslation, pCompKeys[i].m_vecTranslation);
        }

        if (!IsFlagSet(SEQ_KEYFRAMES_IN_BLOCK))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pKeys;
    }
    else
    {
        CAnimBlendKeyFrameNoTrans *pKeys;
        if (pDataBlock)
            pKeys = (CAnimBlendKeyFrameNoTrans *)pDataBlock;
        else
            pKeys =
                (CAnimBlendKeyFrameNoTrans *)CMemoryMgr::Malloc(m_iNumKeyFrames * sizeof(CAnimBlendKeyFrameNoTrans));

        CCompressedAnimBlendKeyFrameNoTrans *pCompKeys = (CCompressedAnimBlendKeyFrameNoTrans *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            DecompressQuaternion(pKeys[i].m_quatRotation, pCompKeys[i].m_quatRotation);
            pKeys[i].m_fDeltaTime = DecompressKeyframeTimeFloat(pCompKeys[i].m_fDeltaTime);
        }

        if (!IsFlagSet(SEQ_KEYFRAMES_IN_BLOCK))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pKeys;
    }

    if (pDataBlock)
        SetFlag(SEQ_KEYFRAMES_IN_BLOCK);
    else
        ClearFlag(SEQ_KEYFRAMES_IN_BLOCK);
    ClearFlag(SEQ_KEYFRAMES_COMPRESSED);
}

void CAnimBlendSequence::RemoveUncompressedData(uint8 *pDataBlock)
{
    if (m_iNumKeyFrames == 0)
        return;

    CompressKeyframes(pDataBlock);
}

void CAnimBlendSequence::CompressKeyframes(uint8 *pDataBlock)
{
    int32 i;

    if (m_iNumKeyFrames == 0)
        return;

    if (IsFlagSet(SEQ_KEYFRAMES_HAVE_TRANSLATION))
    {
        CCompressedAnimBlendKeyFrame *pCompKeys;
        if (pDataBlock)
            pCompKeys = (CCompressedAnimBlendKeyFrame *)pDataBlock;
        else
            pCompKeys = (CCompressedAnimBlendKeyFrame *)CMemoryMgr::Malloc(m_iNumKeyFrames *
                                                                           sizeof(CCompressedAnimBlendKeyFrame));

        CAnimBlendKeyFrame *pKeys = (CAnimBlendKeyFrame *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            CompressQuaternion(pCompKeys[i].m_quatRotation, pKeys[i].m_quatRotation);
            pCompKeys[i].m_fDeltaTime = CompressKeyframeTimeFloat(pKeys[i].m_fDeltaTime);
            CompressAnimTranslationVector(pCompKeys[i].m_vecTranslation, pKeys[i].m_vecTranslation);
        }

        if (!IsFlagSet(SEQ_KEYFRAMES_IN_BLOCK))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pCompKeys;
    }
    else
    {
        CCompressedAnimBlendKeyFrameNoTrans *pCompKeys;
        if (pDataBlock)
            pCompKeys = (CCompressedAnimBlendKeyFrameNoTrans *)pDataBlock;
        else
            pCompKeys = (CCompressedAnimBlendKeyFrameNoTrans *)CMemoryMgr::Malloc(
                m_iNumKeyFrames * sizeof(CCompressedAnimBlendKeyFrameNoTrans));

        CAnimBlendKeyFrameNoTrans *pKeys = (CAnimBlendKeyFrameNoTrans *)m_pKeyFrames;
        for (i = 0; i < m_iNumKeyFrames; i++)
        {
            CompressQuaternion(pCompKeys[i].m_quatRotation, pKeys[i].m_quatRotation);
            pCompKeys[i].m_fDeltaTime = CompressKeyframeTimeFloat(pKeys[i].m_fDeltaTime);
        }

        if (!IsFlagSet(SEQ_KEYFRAMES_IN_BLOCK))
            CMemoryMgr::Free(m_pKeyFrames);
        m_pKeyFrames = (uint8 *)pCompKeys;
    }

    if (pDataBlock)
        SetFlag(SEQ_KEYFRAMES_IN_BLOCK);
    else
        ClearFlag(SEQ_KEYFRAMES_IN_BLOCK);
    SetFlag(SEQ_KEYFRAMES_COMPRESSED);
}

bool CAnimBlendSequence::MoveMemory()
{
    void *pData;

    if (!IsFlagSet(SEQ_KEYFRAMES_IN_BLOCK))
    {
        if (m_pKeyFrames)
        {
            pData = CMemoryMgr::MoveMemory(m_pKeyFrames);
            if (pData != m_pKeyFrames)
            {
                m_pKeyFrames = (uint8 *)pData;
                return true;
            }
        }
    }

    return false;
}

void CAnimBlendSequence::Print()
{
}
