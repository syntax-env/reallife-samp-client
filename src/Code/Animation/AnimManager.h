// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AnimBlendAssocGroup.h"
#include "AnimBlendHierarchy.h"
#include "AnimManagerData.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Quaternion.h"
#include "../Maths/Vector.h"
#include "../Templates/LinkList.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include <string.h>

class CAnimBlendAssocGroup;
class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlendStaticAssociation;

class CAnimBlock
{
public:
    char m_name[16];
    bool m_loaded;
    int16 m_numRefs;
    int32 m_animIndex;
    int32 m_numAnims;
    AssocGroupId m_firstAssocGroup;
    // inline (AnimManager.h:40): the static initialiser of CAnimManager::ms_aAnimBlocks clears these two
    CAnimBlock()
    {
        m_name[0] = '\0';
        m_numRefs = 0;
    }
    // inline (AnimManager.h:54), from its inlined copies (CAnimManager::RegisterAnimBlock)
    void SetName(const char *pName) { strncpy(m_name, pName, 16); }
};

// the animation block and association definition pools, and the length of an animation's (and its sequences')
// names in the IFP files and the definitions' required animations
// names ours, not the original's (unconfirmed)
#ifdef SAMP_BUILD
#define MAX_ANIM_BLOCKS 256
#define MAX_ANIM_HIERARCHIES 4096
#else
#define MAX_ANIM_BLOCKS 180
#define MAX_ANIM_HIERARCHIES 2500
#endif
#define MAX_ANIM_ASSOC_DEFINITIONS 145
#define ANIM_NAME_LENGTH 24

class CAnimManager
{
public:
    typedef struct
    {
        char NodeName[24];
        int32 AnimFlags;
        int32 NFrames;
        int32 LoopStart;
        int32 LoopEnd;
        int32 BoneTag;
    } CIFFAnimData;
    typedef struct
    {
        QuaternionData quatRotation;
        float time;
    } CIFFRKey;
    typedef struct
    {
        QuaternionData quatRotation;
        CVector vecTranslation;
        float time;
    } CIFFRTKey;
    typedef struct
    {
        QuaternionData quatRotation;
        CVector vecTranslation;
        CVector vecScale;
        float time;
    } CIFFRTSKey;
    typedef struct
    {
        AnimationId id;
        uint32 defaultFlags;
    } AnimDescriptor;
    typedef struct
    {
        char pName[16];
        char pBlockName[16];
        int32 associatedClumpId;
        int32 numReqAnims;
        const char **aReqAnims;
        CAnimManager::AnimDescriptor *aAnimDesc;
    } AnimAssocDefinition;
    static void Initialise();
    static void Shutdown();
    static void LoadAnimFiles();
    static int32 RegisterAnimBlock(const char *pName);
    static void LoadAnimFile(const char *pShortName);
    static void LoadAnimFile(RwStream *pStream, bool bLoadCompressed, const char (*pLoadUncompressed)[32]);
    static void RemoveLastAnimFile();
    static void RemoveAnimBlock(int32 index);
    static CAnimManager::AnimAssocDefinition *AddAnimAssocDefinition(const char *pName, const char *pFile,
                                                                     uint32 modelId, uint32 numAnims,
                                                                     CAnimManager::AnimDescriptor *pAnimDescs);
    static void AddAnimToAssocDefinition(CAnimManager::AnimAssocDefinition *pDef, const char *pName);
    static void ReadAnimAssociationDefinitions();
    static int32 GetNumAnimAssocDefinitions() { return ms_numAnimAssocDefinitions; }
    static void CreateAnimAssocGroups();
    static CAnimBlendAssociation *CreateAnimAssociation(AssocGroupId groupId, AnimationId animId);
    static CAnimBlendStaticAssociation *GetAnimAssociation(AssocGroupId groupId, AnimationId animId);
    static CAnimBlendStaticAssociation *GetAnimAssociation(AssocGroupId groupId, const char *pName);
    static CAnimBlendAssociation *AddAnimation(RpClump *pClump, AssocGroupId groupId, AnimationId animId);
    static CAnimBlendAssociation *AddAnimation(RpClump *pClump, CAnimBlendHierarchy *pHier, int32 flags);
    static CAnimBlendAssociation *BlendAnimation(RpClump *pClump, AssocGroupId groupId, AnimationId animId,
                                                 float delta);
    static CAnimBlendAssociation *BlendAnimation(RpClump *pClump, CAnimBlendHierarchy *pHier, int32 flags, float delta);
    static const char *GetAnimGroupName(AssocGroupId groupId);
    static const char *GetAnimBlockName(AssocGroupId groupId);
    static CAnimBlendAssocGroup *GetAnimBlendAssoc(AssocGroupId groupId);
    static void UncompressAnimation(CAnimBlendHierarchy *pAnim);
    static void RemoveFromUncompressedCache(CAnimBlendHierarchy *pAnim);
    static CAnimBlendHierarchy *GetAnimation(int32 iAnimationNum) { return &ms_aAnimations[iAnimationNum]; }
    static CAnimBlock *GetAnimationBlock(int32 index) { return &ms_aAnimBlocks[index]; }
#ifdef SAMP_BUILD
    static int32 GetNumAnimBlocks() { return ms_numAnimBlocks; }
    static CAnimBlock *GetLastLoadedAnimBlock() { return ms_pLastLoadedAnimBlock; }
    static void ClearLastLoadedAnimBlock() { ms_pLastLoadedAnimBlock = NULL; }
    static CAnimBlock *ms_pLastLoadedAnimBlock;
#endif
    static CAnimBlock *GetAnimationBlock(const char *pName);
    static int32 GetAnimationBlockIndex(const char *pName);
    static AssocGroupId GetFirstAssocGroup(const char *pName);
    static CAnimBlendHierarchy *GetAnimation(const char *pName, const CAnimBlock *pAnimBlock);
    static CAnimBlendHierarchy *GetAnimation(uint32 hashKey, const CAnimBlock *pAnimBlock);
    static void AddAnimBlockRef(int32 index);
    static void RemoveAnimBlockRef(int32 index);
    static void RemoveAnimBlockRefWithoutDelete(int32 index);
    static int32 GetNumRefsToAnimBlock(int32 index);
    static CAnimBlock ms_aAnimBlocks[MAX_ANIM_BLOCKS];
    static CAnimManager::AnimAssocDefinition ms_aAnimAssocDefinitions[MAX_ANIM_ASSOC_DEFINITIONS];
    static CAnimBlendHierarchy ms_aAnimations[MAX_ANIM_HIERARCHIES];
protected:
    static CAnimBlendAssociation *AddAnimationAndSync(RpClump *pClump, CAnimBlendAssociation *pSyncAnim,
                                                      AssocGroupId groupId, AnimationId animId);
    static int32 ms_numAnimations;
    static int32 ms_numAnimBlocks;
    static CAnimBlendAssocGroup *ms_aAnimAssocGroups;
    static int32 ms_numAnimAssocDefinitions;
    static CLinkList<CAnimBlendHierarchy *> ms_animCache;
};

inline CAnimBlendAssocGroup *CAnimManager::GetAnimBlendAssoc(AssocGroupId groupId)
{
    return &ms_aAnimAssocGroups[groupId];
}
