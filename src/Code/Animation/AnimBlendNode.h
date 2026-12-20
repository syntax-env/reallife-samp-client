// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"

class CAnimBlendAssociation;
class CAnimBlendSequence;
class CQuaternion;
class CVector;

class CAnimBlendNode
{
    float m_fTheta;
    float m_fOOSinTheta;
    int16 m_iCurrentFrame;
    int16 m_iPreviousFrame;
    float m_fTimeRemaining;
    CAnimBlendSequence *m_pSequence;
    CAnimBlendAssociation *m_pAssociation;

public:
    void Init();
    void SetSequence(CAnimBlendSequence *pSequence) { m_pSequence = pSequence; }
    CAnimBlendSequence *GetSequence() const { return m_pSequence; }
    void SetAssociation(CAnimBlendAssociation *pAssociation) { m_pAssociation = pAssociation; }
    CAnimBlendAssociation *GetAssociation() const { return m_pAssociation; }
    bool FindKeyFrame(float fCurrentTime);
    void GetEndTranslation(CVector &translation, float partialScale);
    void GetCurrentTranslation(CVector &translation, float partialScale);
    bool Update(CVector &translation, CQuaternion &rotation, float partialScale);
    bool UpdateTime();
    void CalcDeltas();
    bool UpdateCompressed(CVector &translation, CQuaternion &rotation, float partialScale);
    void CalcDeltasCompressed();
    void GetEndTranslationCompressed(CVector &translation, float partialScale);
    void GetCurrentTranslationCompressed(CVector &translation, float partialScale);
    bool SetupKeyFrameCompressed();

private:
    bool NextKeyFrame();
    bool NextKeyFrameNoCalc();
    bool NextKeyFrameCompressed();
};
