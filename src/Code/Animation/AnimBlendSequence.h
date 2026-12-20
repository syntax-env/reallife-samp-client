// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AnimBlendKeyFrame.h"
#include "../Collision/CompressedFloat.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"

#define SEQ_KEYFRAMES_HAVE_ROTATION 1
#define SEQ_KEYFRAMES_HAVE_TRANSLATION 2
#define SEQ_KEYFRAMES_COMPRESSED 4
#define SEQ_KEYFRAMES_IN_BLOCK 8
#define SEQ_HAS_BONETAG 0x10

// the same bits as the DWARF names them: an anonymous enum (AnimBlendSequence.h:13). The SEQ_* macros above came
// first; the units that use them haven't all been moved to these names yet
enum
{
    ABS_FLAG_HASROTATION = 1,
    ABS_FLAG_HASTRANSLATION,
    ABS_FLAG_ISCOMPRESSED = 4,
    ABS_FLAG_DOESNT_OWN_KEYMEM = 8,
    ABS_FLAG_USE_BONE_TAG = 16,
};

class CAnimBlendSequence
{
    friend class CAnimBlendHierarchy;
    friend class CAnimBlendNode;
    friend class CAnimManager;
    // CPed::GetWalkAnimSpeed reads the first key frame through m_pKeyFrames
    friend class CPed;

protected:
    union
    {
        uint32 m_nameHashKey;
        int16 m_boneTag;
    };
    uint16 m_bitsFlag;
    int16 m_iNumKeyFrames;
    uint8 *m_pKeyFrames;

public:
    CAnimBlendSequence();
    ~CAnimBlendSequence();
    uint32 GetDataSize(bool bAsCompressed);
    void SetFlag(uint32 flag) { m_bitsFlag |= flag; }
    void ClearFlag(uint32 flag) { m_bitsFlag &= ~flag; }
    bool IsFlagSet(uint32 flag) { return (m_bitsFlag & flag) != 0; }
    void SetName(const char *pName);
    void SetNumFrames(int32 iNumKeyFrames, bool bHasTranslation, bool bCompressed, uint8 *pKeyMem);
    uint32 GetNameHashKey() { return m_nameHashKey; }
    bool HasBoneTag() { return IsFlagSet(SEQ_HAS_BONETAG); }
    void SetBoneTag(int32 tag);
    int32 GetBoneTag() { return m_boneTag; }
    int32 GetNumKeyFrames() const { return m_iNumKeyFrames; }
    CAnimBlendKeyFrame &GetKeyFrame(int32 i);
    CCompressedAnimBlendKeyFrame &GetCompressedKeyFrame(int32 i);
    void RemoveQuaternionFlips();
    void Uncompress(uint8 *pDataBlock);
    void RemoveUncompressedData(uint8 *pDataBlock);
    void CompressKeyframes(uint8 *pDataBlock);
    void Print();
    bool MoveMemory();
};

inline CAnimBlendKeyFrame &CAnimBlendSequence::GetKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrame));
    else
        return *(CAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrameNoTrans));
}

inline CCompressedAnimBlendKeyFrame &CAnimBlendSequence::GetCompressedKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CCompressedAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrame));
    else
        return *(CCompressedAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrameNoTrans));
}

inline CompressedFloat CompressKeyframeTimeFloat(const float f)
{
    return f * 60.0f + 0.5f;
}

inline float DecompressKeyframeTimeFloat(const CompressedFloat i)
{
    return i * (1.0f / 60.0f);
}

inline CompressedFloat CompressAnimTranslationFloat(const float f)
{
    return f * 1024.0f;
}

inline float DecompressAnimTranslationFloat(const CompressedFloat i)
{
    return i / 1024.0f;
}

inline void CompressAnimTranslationVector(CompressedVector &cv, const CVector &v)
{
    cv.x = CompressAnimTranslationFloat(v.x);
    cv.y = CompressAnimTranslationFloat(v.y);
    cv.z = CompressAnimTranslationFloat(v.z);
}

inline void DecompressAnimTranslationVector(CVector &v, const CompressedVector &cv)
{
    v.x = DecompressAnimTranslationFloat(cv.x);
    v.y = DecompressAnimTranslationFloat(cv.y);
    v.z = DecompressAnimTranslationFloat(cv.z);
}
