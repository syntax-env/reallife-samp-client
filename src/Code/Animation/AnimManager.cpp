#include "AnimManager.h"
#include "AnimBlendAssocGroup.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendSequence.h"
#include "RpAnimBlend.h"
#include "../Core/KeyGen.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/MemoryMgr.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include <stdio.h>
#include <string.h>

CAnimBlendHierarchy CAnimManager::ms_aAnimations[MAX_ANIM_HIERARCHIES];
CAnimBlock CAnimManager::ms_aAnimBlocks[MAX_ANIM_BLOCKS];
int32 CAnimManager::ms_numAnimations;
int32 CAnimManager::ms_numAnimBlocks;
#ifdef SAMP_BUILD
CAnimBlock *CAnimManager::ms_pLastLoadedAnimBlock = NULL;
#endif
CAnimBlendAssocGroup *CAnimManager::ms_aAnimAssocGroups;
CLinkList<CAnimBlendHierarchy *> CAnimManager::ms_animCache;
int32 CAnimManager::ms_numAnimAssocDefinitions;

void CAnimManager::Shutdown()
{
    int32 i;
    for (i = 0; i < MAX_ANIM_BLOCKS; i++)
        CStreaming::RemoveAnimations(i);

    for (i = 0; i < ms_numAnimations; i++)
    {
        ms_aAnimations[i].Shutdown();
    }

    ms_animCache.Shutdown();

    delete[] ms_aAnimAssocGroups;
}

void CAnimManager::UncompressAnimation(CAnimBlendHierarchy *pAnim)
{
    CLink<CAnimBlendHierarchy *> *pLink;

    if (pAnim->IsRunningCompressed())
    {
        if (pAnim->GetTotalTime() == 0.0f)
            pAnim->CalcTotalTimeCompressed();
        return;
    }

    if (pAnim->IsUncompressed())
    {
        pLink = pAnim->GetLinkPtr();
        if (pLink)
        {
            pLink->Remove();
            ms_animCache.GetFirst()->Insert(pLink);
        }
    }
    else
    {
        pLink = ms_animCache.Insert(pAnim);
        if (pLink == NULL)
        {
            CLink<CAnimBlendHierarchy *> *pOldLink = ms_animCache.GetLast()->GetPrevious();
            pOldLink->item->RemoveUncompressedData();
            ms_animCache.Remove(pOldLink);
            pOldLink->item->SetLinkPtr(NULL);
            pLink = ms_animCache.Insert(pAnim);
        }
        pAnim->SetLinkPtr(pLink);
        pAnim->Uncompress();
    }
}

void CAnimManager::RemoveFromUncompressedCache(CAnimBlendHierarchy *pAnim)
{
    CLink<CAnimBlendHierarchy *> *pLink = pAnim->GetLinkPtr();
    if (pLink)
    {
        ms_animCache.Remove(pLink);
        pAnim->SetLinkPtr(NULL);
    }
}

CAnimBlock *CAnimManager::GetAnimationBlock(const char *pName)
{
    for (int32 i = 0; i < ms_numAnimBlocks; i++)
    {
        if (strcasecmp(ms_aAnimBlocks[i].m_name, pName) == 0)
            return &ms_aAnimBlocks[i];
    }
    return NULL;
}

int32 CAnimManager::GetAnimationBlockIndex(const char *pName)
{
    CAnimBlock *pAnimBlock = GetAnimationBlock(pName);
    if (pAnimBlock == NULL)
        return -1;

    return pAnimBlock - ms_aAnimBlocks;
}

AssocGroupId CAnimManager::GetFirstAssocGroup(const char *pName)
{
    for (int32 i = 0; i < ANIM_NUM_ASSOCGROUPS; i++)
    {
        if (strcasecmp(ms_aAnimAssocDefinitions[i].pBlockName, pName) == 0)
            return (AssocGroupId)i;
    }
    return ANIM_NUM_ASSOCGROUPS;  // none of the groups is in that block
}

CAnimBlendHierarchy *CAnimManager::GetAnimation(const char *pName, const CAnimBlock *pAnimBlock)
{
    return GetAnimation(CKeyGen::GetUppercaseKey(pName), pAnimBlock);
}

CAnimBlendHierarchy *CAnimManager::GetAnimation(uint32 hashKey, const CAnimBlock *pAnimBlock)
{
    CAnimBlendHierarchy *pAnim = &ms_aAnimations[pAnimBlock->m_animIndex];
    for (int32 i = 0; i < pAnimBlock->m_numAnims; i++)
    {
        if (pAnim->GetHashKey() == hashKey)
            return pAnim;
        pAnim++;
    }
    return NULL;
}

const char *CAnimManager::GetAnimGroupName(AssocGroupId groupId)
{
    return ms_aAnimAssocDefinitions[groupId].pName;
}

const char *CAnimManager::GetAnimBlockName(AssocGroupId groupId)
{
    return ms_aAnimAssocDefinitions[groupId].pBlockName;
}

CAnimBlendAssociation *CAnimManager::CreateAnimAssociation(AssocGroupId groupId, AnimationId animId)
{
    return ms_aAnimAssocGroups[groupId].CopyAnimation(animId);
}

CAnimBlendStaticAssociation *CAnimManager::GetAnimAssociation(AssocGroupId groupId, AnimationId animId)
{
    return ms_aAnimAssocGroups[groupId].GetAnimation(animId);
}

CAnimBlendStaticAssociation *CAnimManager::GetAnimAssociation(AssocGroupId groupId, const char *pName)
{
    return ms_aAnimAssocGroups[groupId].GetAnimation(pName);
}

CAnimBlendAssociation *CAnimManager::AddAnimation(RpClump *pClump, AssocGroupId groupId, AnimationId animId)
{
    CAnimBlendAssociation *pAssociation = CreateAnimAssociation(groupId, animId);
    CAnimBlendAssociation *pSyncAnim;

    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);

    if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
    {
        ListLink *pList = pAnimBlendClump->GetList();
        while ((pList = pList->pNext) != NULL)
        {
            pSyncAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            if (pSyncAnim->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
                break;
        }

        if (pList)
        {
            pAssociation->SyncAnimation(pSyncAnim);
            pAssociation->SetFlag(ABA_FLAG_ISPLAYING);
        }
        else
        {
            pAssociation->Start(0.0f);
        }
    }
    else
    {
        pAssociation->Start(0.0f);
    }

    AddListLink(pAnimBlendClump->GetList(), pAssociation->GetList());
    return pAssociation;
}

CAnimBlendAssociation *CAnimManager::AddAnimation(RpClump *pClump, CAnimBlendHierarchy *pHier, int32 flags)
{
    CAnimBlendAssociation *pAssociation = new CAnimBlendAssociation(pClump, pHier);
    CAnimBlendAssociation *pSyncAnim;

    pAssociation->SetFlags(flags);
    pAssociation->ReferenceAnimBlock();
    UncompressAnimation(pHier);

    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);

    if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
    {
        ListLink *pList = pAnimBlendClump->GetList();
        while ((pList = pList->pNext) != NULL)
        {
            pSyncAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            if (pSyncAnim->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
                break;
        }

        if (pList)
        {
            pAssociation->SyncAnimation(pSyncAnim);
            pAssociation->SetFlag(ABA_FLAG_ISPLAYING);
        }
        else
        {
            pAssociation->Start(0.0f);
        }
    }
    else
    {
        pAssociation->Start(0.0f);
    }

    AddListLink(pAnimBlendClump->GetList(), pAssociation->GetList());
    return pAssociation;
}

CAnimBlendAssociation *CAnimManager::AddAnimationAndSync(RpClump *pClump, CAnimBlendAssociation *pSyncAnim,
                                                         AssocGroupId groupId, AnimationId animId)
{
    CAnimBlendAssociation *pAssociation = CreateAnimAssociation(groupId, animId);
    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);

    if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED) && pSyncAnim)
    {
        pAssociation->SyncAnimation(pSyncAnim);
        pAssociation->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else
    {
        pAssociation->Start(0.0f);
    }

    AddListLink(pAnimBlendClump->GetList(), pAssociation->GetList());
    return pAssociation;
}

CAnimBlendAssociation *CAnimManager::BlendAnimation(RpClump *pClump, CAnimBlendHierarchy *pHier, int32 flags,
                                                    float delta)
{
    int32 numAnims = 0;
    CAnimBlendAssociation *pAnim;
    CAnimBlendAssociation *pNewAnim = NULL;
    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);
    bool isPartial = (flags & ABA_FLAG_ISPARTIAL) != 0;

    ListLink *pList = pAnimBlendClump->GetList();
    while ((pList = pList->pNext) != NULL)
    {
        pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (pAnim->GetAnimHierarchy() && pAnim->GetAnimHierarchy() == pHier)
        {
            pNewAnim = pAnim;
        }
        else if (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL) == isPartial)
        {
            if (pAnim->GetBlendAmount() > 0.0f)
            {
                if (-delta * pAnim->GetBlendAmount() < pAnim->GetBlendDelta() || !isPartial ||
                    (pAnim->GetAnimHierarchy()->GetAnimBlock() &&
                     pAnim->GetAnimHierarchy()->GetAnimBlock() == pHier->GetAnimBlock()))
                {
                    pAnim->SetBlendDelta(CMaths::Min(-0.05f, -delta * pAnim->GetBlendAmount()));
                }
            }
            else
            {
                pAnim->SetBlendDelta(-1.0f);
            }
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            numAnims = 1;
        }
    }

    if (pNewAnim == NULL)
    {
        pNewAnim = new CAnimBlendAssociation(pClump, pHier);
        pNewAnim->SetFlags(flags);
        pNewAnim->ReferenceAnimBlock();
        UncompressAnimation(pHier);
        AddListLink(pAnimBlendClump->GetList(), pNewAnim->GetList());
        pNewAnim->Start(0.0f);

        if (numAnims == 0 && !isPartial)
        {
            pNewAnim->SetBlendAmount(1.0f);
            return pNewAnim;
        }
        pNewAnim->SetBlendAmount(0.0f);
        pNewAnim->SetBlendDelta(delta);
    }
    else
    {
        pNewAnim->SetBlendDelta((1.0f - pNewAnim->GetBlendAmount()) * delta);
        if (pNewAnim->GetCurrentTime() == pNewAnim->GetTotalTime())
            pNewAnim->Start(0.0f);
    }

    UncompressAnimation(pNewAnim->GetAnimHierarchy());
    return pNewAnim;
}

CAnimBlendAssociation *CAnimManager::BlendAnimation(RpClump *pClump, AssocGroupId groupId, AnimationId animId,
                                                    float delta)
{
    int32 numAnims = 0;
    CAnimBlendAssociation *pAnim;
    CAnimBlendAssociation *pNewAnim = NULL;
    CAnimBlendAssociation *pSyncAnim = NULL;
    CAnimBlendClumpData *pAnimBlendClump = *RPANIMBLENDCLUMPDATA(pClump);
    bool isSync = GetAnimAssociation(groupId, animId)->IsFlagSet(ABA_FLAG_ISSYNCRONISED);
    bool isPartial = GetAnimAssociation(groupId, animId)->IsFlagSet(ABA_FLAG_ISPARTIAL);
    bool isFacial = GetAnimAssociation(groupId, animId)->IsFlagSet(ABA_FLAG_FACIAL);

    // A for loop, not the other BlendAnimation's while: its for.inc block (never empty before SimplifyCFG's second
    // run) keeps the loop's backedges in the order that puts the latch after the facial test; a while gives the
    // partial test an eor+lsls and builds 20 bytes short. The pNext loads then come out on line 0 as the original's
    // do, and pList's location list matches. The facial test's nested ifs leave the original's compare of the facial
    // bit with !isFacial; blendOut's location list (=1, then =0 from the teq) and lexical block match too.
    ListLink *pList;
    for (pList = pAnimBlendClump->GetList()->pNext; pList != NULL; pList = pList->pNext)
    {
        pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (isSync && pAnim->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
            pSyncAnim = pAnim;

        if (pAnim->GetAnimId() == animId && pAnim->GetAnimGrp() == groupId)
        {
            pNewAnim = pAnim;
        }
        else if (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL) == isPartial)
        {
            bool8 blendOut = TRUE;
            if (isFacial)
            {
                if (!pAnim->IsFlagSet(ABA_FLAG_FACIAL))
                    blendOut = FALSE;
            }
            else
            {
                if (pAnim->IsFlagSet(ABA_FLAG_FACIAL))
                    blendOut = FALSE;
            }
            if (blendOut)
            {
                if (pAnim->GetBlendAmount() > 0.0f)
                {
                    if (-delta * pAnim->GetBlendAmount() < pAnim->GetBlendDelta() || !isPartial)
                        pAnim->SetBlendDelta(CMaths::Min(-0.05f, -delta * pAnim->GetBlendAmount()));
                }
                else
                {
                    pAnim->SetBlendDelta(-1.0f);
                }
                pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                numAnims = 1;
            }
        }
    }

    if (pNewAnim == NULL)
    {
        pNewAnim = AddAnimationAndSync(pClump, pSyncAnim, groupId, animId);

        if (numAnims == 0 && !isPartial)
        {
            pNewAnim->SetBlendAmount(1.0f);
            return pNewAnim;
        }
        pNewAnim->SetBlendAmount(0.0f);
        pNewAnim->SetBlendDelta(delta);
    }
    else
    {
        pNewAnim->SetBlendDelta((1.0f - pNewAnim->GetBlendAmount()) * delta);
        if (pNewAnim->GetCurrentTime() == pNewAnim->GetTotalTime())
            pNewAnim->Start(0.0f);
    }

    UncompressAnimation(pNewAnim->GetAnimHierarchy());
    return pNewAnim;
}

void CAnimManager::LoadAnimFiles()
{
    LoadAnimFile("ANIM\\PED.IFP");

    ms_aAnimAssocGroups = new CAnimBlendAssocGroup[ms_numAnimAssocDefinitions];

    CreateAnimAssocGroups();
}

CAnimManager::AnimAssocDefinition *CAnimManager::AddAnimAssocDefinition(const char *pName, const char *pFile,
                                                                        uint32 modelId, uint32 numAnims,
                                                                        CAnimManager::AnimDescriptor *pAnimDescs)
{
    while (ms_aAnimAssocDefinitions[ms_numAnimAssocDefinitions].pName[0] != '\0')
        ms_numAnimAssocDefinitions++;

    AnimAssocDefinition *pDef = &ms_aAnimAssocDefinitions[ms_numAnimAssocDefinitions];

    strcpy(pDef->pName, pName);
    strcpy(pDef->pBlockName, pFile);
    pDef->associatedClumpId = modelId;
    pDef->numReqAnims = numAnims;
    pDef->aAnimDesc = pAnimDescs;

    pDef->aReqAnims = new const char *[numAnims];
    char *pAnimNames = new char[numAnims * ANIM_NAME_LENGTH];
    for (int32 i = 0; i < numAnims; i++)
    {
        pDef->aReqAnims[i] = &pAnimNames[i * ANIM_NAME_LENGTH];
        ((char *)pDef->aReqAnims[i])[0] = '\0';
    }

    ms_numAnimAssocDefinitions++;
    if (ms_numAnimAssocDefinitions < MAX_ANIM_ASSOC_DEFINITIONS)
        ms_aAnimAssocDefinitions[ms_numAnimAssocDefinitions].pName[0] = '\0';

    return pDef;
}

void CAnimManager::AddAnimToAssocDefinition(CAnimManager::AnimAssocDefinition *pDef, const char *pName)
{
    int32 i = 0;
    while (pDef->aReqAnims[i][0] != '\0')
        i++;

    strcpy((char *)pDef->aReqAnims[i], pName);
}

void CAnimManager::CreateAnimAssocGroups()
{
    for (int32 i = 0; i < ms_numAnimAssocDefinitions; i++)
    {
        CAnimBlock *pAnimBlock = GetAnimationBlock(ms_aAnimAssocDefinitions[i].pBlockName);
        if (pAnimBlock == NULL || !pAnimBlock->m_loaded)
            continue;

        if (ms_aAnimAssocGroups[i].IsCreated())
            continue;

        CBaseModelInfo *pModelInfo;
        RpClump *pClump;
        int32 modelId = ms_aAnimAssocDefinitions[i].associatedClumpId;
        if (modelId != -1)
        {
            pModelInfo = CModelInfo::GetModelInfo(modelId);
            RwObject *pObj;  // unused here (no location in the DWARF)
            pClump = (RpClump *)pModelInfo->CreateInstance();
            RpAnimBlendClumpInit(pClump);
        }
        else
        {
            pClump = NULL;
        }

        ms_aAnimAssocGroups[i].SetGroupId(i);
        ms_aAnimAssocGroups[i].SetIdOffset(ms_aAnimAssocDefinitions[i].aAnimDesc[0].id);
        ms_aAnimAssocGroups[i].CreateAssociations(ms_aAnimAssocDefinitions[i].pBlockName, pClump,
                                                  ms_aAnimAssocDefinitions[i].aReqAnims,
                                                  ms_aAnimAssocDefinitions[i].numReqAnims);

        for (uint32 j = 0; j < ms_aAnimAssocGroups[i].GetNumAnimations(); j++)
        {
            CAnimManager::AnimDescriptor &animDesc = ms_aAnimAssocDefinitions[i].aAnimDesc[j];
            CAnimBlendStaticAssociation *pAssoc = ms_aAnimAssocGroups[i].GetAnimation(animDesc.id);
            pAssoc->SetFlag(animDesc.defaultFlags);
        }

        if (pClump)
        {
            if (IsClumpSkinned(pClump))
                RpClumpForAllAtomics(pClump, AtomicRemoveAnimFromSkinCB, NULL);
            RpClumpDestroy(pClump);
        }
    }
}

int32 CAnimManager::RegisterAnimBlock(const char *pName)
{
    CAnimBlock *pAnimBlock = GetAnimationBlock(pName);
    if (pAnimBlock == NULL)
    {
        pAnimBlock = &ms_aAnimBlocks[ms_numAnimBlocks++];
        pAnimBlock->SetName(pName);
        pAnimBlock->m_numAnims = 0;
        pAnimBlock->m_firstAssocGroup = GetFirstAssocGroup(pAnimBlock->m_name);
    }
    return pAnimBlock - ms_aAnimBlocks;
}

template <typename T>
void SwapEndianness(T *pData);

template <>
void SwapEndianness(CompressedQuat *pData)
{
}

template <>
void SwapEndianness(CompressedVector *pData)
{
}

template <>
void SwapEndianness(QuaternionData *pData)
{
}

template <>
void SwapEndianness(CCompressedAnimBlendKeyFrame *pData)
{
}

template <>
void SwapEndianness(CCompressedAnimBlendKeyFrameNoTrans *pData)
{
}

template <>
void SwapEndianness(CAnimBlendKeyFrame *pData)
{
}

template <>
void SwapEndianness(CAnimBlendKeyFrameNoTrans *pData)
{
}

template <>
void SwapEndianness(CAnimManager::CIFFAnimData *pData)
{
}

template <>
void SwapEndianness(CAnimManager::CIFFRTKey *pData)
{
}

template <>
void SwapEndianness(CAnimManager::CIFFRKey *pData)
{
}

template <>
void SwapEndianness(CAnimManager::CIFFRTSKey *pData)
{
}

typedef struct
{
    char tag[4];
    int32 size;
} IFFBlockHeader;

#define ROUNDSIZE(size) \
    if ((size) & 3) \
    (size) += 4 - ((size) & 3)

void CheckForPump();

void CAnimManager::LoadAnimFile(RwStream *pStream, bool bLoadCompressed, const char (*pLoadUncompressed)[32])
{
    IFFBlockHeader anpkblock;
    IFFBlockHeader dganblock;
    IFFBlockHeader block;
    char blockData[256];
    // size and animSize only add up RwStreamRead's results and are never read (DW_AT_const_value 0 in the DWARF;
    // the columns of the reads, 10/11/15/16/17/19, are their 'size += ' and 'animSize += ' prefixes at each depth)
    int32 size, animSize;
    int32 animIndex;
    bool bLoadThisAnimCompressed;

    RwStreamRead(pStream, &anpkblock, sizeof(IFFBlockHeader));

    if (!strncmp(anpkblock.tag, "ANP2", 4) || !strncmp(anpkblock.tag, "ANP3", 4))
    {
        bool bBlockAllocInfo = false;

        // both function-local enums are in the DWARF (AnimKeyType at line 1026, the CANIMBLEN flags at 1096)
        enum AnimKeyType
        {
            TYPE_UNKNOWN,
            TYPE_ROT,
            TYPE_ROT_TRANS,
            TYPE_ROT_COMPRESSED,
            TYPE_ROT_TRANS_COMPRESSED
        };

        if (!strncmp(anpkblock.tag, "ANP3", 4))
            bBlockAllocInfo = true;

        char cNameBuffer[ANIM_NAME_LENGTH];
        int32 iNumAnims;
        int32 i, j;
        CAnimBlock *pAnimBlock;

        RwStreamRead(pStream, cNameBuffer, ANIM_NAME_LENGTH);
        RwStreamReadInt32(pStream, &iNumAnims, sizeof(int32));

        pAnimBlock = GetAnimationBlock(cNameBuffer);
        if (pAnimBlock)
        {
            if (pAnimBlock->m_numAnims == 0)
            {
                pAnimBlock->m_numAnims = iNumAnims;
                pAnimBlock->m_animIndex = ms_numAnimations;
            }
        }
        else
        {
            pAnimBlock = &ms_aAnimBlocks[ms_numAnimBlocks++];
            pAnimBlock->SetName(cNameBuffer);
            pAnimBlock->m_numAnims = iNumAnims;
            pAnimBlock->m_animIndex = ms_numAnimations;
            pAnimBlock->m_firstAssocGroup = GetFirstAssocGroup(pAnimBlock->m_name);
        }

        pAnimBlock->m_loaded = true;
#ifdef SAMP_BUILD
        ms_pLastLoadedAnimBlock = pAnimBlock;
#endif

        animIndex = pAnimBlock->m_animIndex;

        for (i = 0; i < iNumAnims; i++)
        {
            int32 iNumNodes;
            int32 iAllocSize;
            int32 iFlags;
            // the NULL is an initialiser, not an else arm: a dbg.value of a null pointer dangles until the phi's constant
            // is materialised, so its DBG_VALUE sinks with the 'mov r8, #0' into the split edge. That gives pPreAlloc's
            // two-byte range at +0x21e, and keeps pAnim's location alive through the join into its spill slot
            uint8 *pPreAlloc = NULL;

            enum
            {
                CANIMBLEN_FLAG_NONE,
                CANIMBLEN_FLAG_COMPRESSED
            };

            CAnimBlendHierarchy *pAnim = &ms_aAnimations[animIndex++];

            RwStreamRead(pStream, cNameBuffer, ANIM_NAME_LENGTH);
            RwStreamReadInt32(pStream, &iNumNodes, sizeof(int32));

            if (bBlockAllocInfo)
            {
                RwStreamReadInt32(pStream, &iAllocSize, sizeof(int32));
                RwStreamReadInt32(pStream, &iFlags, sizeof(int32));

                if (iFlags & CANIMBLEN_FLAG_COMPRESSED)
                {
                    pAnim->SetCompressed(true);
                }
                else
                {
                    pAnim->SetCompressed(false);
                }

                pPreAlloc = (uint8 *)CMemoryMgr::Malloc(iAllocSize);
            }

            pAnim->SetName(cNameBuffer);
            pAnim->SetAnimBlock(pAnimBlock - ms_aAnimBlocks);
            pAnim->SetRunCompressed(false);
            pAnim->SetNumSequences(iNumNodes);
            pAnim->SetAnimSequences(new CAnimBlendSequence[iNumNodes]);

            bool bFirstNode = true;

            for (j = 0; j < iNumNodes; j++)
            {
                // both declared on line 1134 (the DWARF lists locals out of declaration order, §4.11); this order gives the original stack slots
                int32 iNumKeys, iType, iBoneTag;

                RwStreamRead(pStream, cNameBuffer, ANIM_NAME_LENGTH);
                RwStreamReadInt32(pStream, &iType, sizeof(int32));
                RwStreamReadInt32(pStream, &iNumKeys, sizeof(int32));
                RwStreamReadInt32(pStream, &iBoneTag, sizeof(int32));

                CAnimBlendSequence *pAnimSeq = pAnim->GetAnimSequence(j);

                pAnimSeq->SetName(cNameBuffer);
                pAnimSeq->SetBoneTag(iBoneTag);

                if (bFirstNode)
                {
                    bFirstNode = false;
                    // an if/else (lines 1152-1155): the DWARF keeps one inlined SetCompressed (line 1153) whose
                    // parameter is DW_OP_constu 0 (a 1-bit piece), as this gives; the columns (iType at 1152:11, the
                    // merged compare at the '||', 1152:30) fit the parenthesised compares
                    if ((iType == TYPE_ROT) || (iType == TYPE_ROT_TRANS))
                        pAnim->SetCompressed(false);
                    else
                        pAnim->SetCompressed(true);
                }

                // The key frames are read through &GetKeyFrame(0) / &GetCompressedKeyFrame(0) (the columns: the
                // size's iNumKeys at 1187:55 and 1205:65, ten characters apart, 'Compressed'). Both arms of the
                // inline load m_pKeyFrames; SimplifyCFG hoists the two loads with a merged (empty) location, which
                // gives the original's line-0 rows there, and the inline leaves no DWARF. Its folded-away 'flag' and
                // 'i' dbg.values land between the 'cmp r0, #0' and the 'bne' of the first-node copy of case 4, so
                // ARMConstantIslands doesn't make it a 'cbnz' (#1085)
                switch (iType)
                {
                case TYPE_ROT:
                    pAnimSeq->SetNumFrames(iNumKeys, false, false, pPreAlloc);
                    RwStreamRead(pStream, &pAnimSeq->GetKeyFrame(0), iNumKeys * sizeof(CAnimBlendKeyFrameNoTrans));
                    if (bBlockAllocInfo)
                        pPreAlloc += iNumKeys * sizeof(CAnimBlendKeyFrameNoTrans);
                    break;
                case TYPE_ROT_TRANS:
                    pAnimSeq->SetNumFrames(iNumKeys, true, false, pPreAlloc);
                    RwStreamRead(pStream, &pAnimSeq->GetKeyFrame(0), iNumKeys * sizeof(CAnimBlendKeyFrame));
                    if (bBlockAllocInfo)
                        pPreAlloc += iNumKeys * sizeof(CAnimBlendKeyFrame);
                    break;
                case TYPE_ROT_COMPRESSED:
                    pAnimSeq->SetNumFrames(iNumKeys, false, true, pPreAlloc);
                    RwStreamRead(pStream, &pAnimSeq->GetCompressedKeyFrame(0),
                                 iNumKeys * sizeof(CCompressedAnimBlendKeyFrameNoTrans));
                    if (bBlockAllocInfo)
                        pPreAlloc += iNumKeys * sizeof(CCompressedAnimBlendKeyFrameNoTrans);
                    break;
                case TYPE_ROT_TRANS_COMPRESSED:
                    pAnimSeq->SetNumFrames(iNumKeys, true, true, pPreAlloc);
                    RwStreamRead(pStream, &pAnimSeq->GetCompressedKeyFrame(0),
                                 iNumKeys * sizeof(CCompressedAnimBlendKeyFrame));
                    if (bBlockAllocInfo)
                        pPreAlloc += iNumKeys * sizeof(CCompressedAnimBlendKeyFrame);
                    break;
                }

                if (bBlockAllocInfo)
                    pAnimSeq->SetFlag(ABS_FLAG_DOESNT_OWN_KEYMEM);
            }

            if (pAnim->IsUncompressed())
            {
                pAnim->RemoveQuaternionFlips();
                pAnim->CalcTotalTime();
            }
        }

        if (animIndex > ms_numAnimations)
            ms_numAnimations = animIndex;
        return;
    }

    ROUNDSIZE(anpkblock.size);

    size = 0;
    size += RwStreamRead(pStream, &block, sizeof(IFFBlockHeader));

    ROUNDSIZE(block.size);

    size += RwStreamRead(pStream, blockData, block.size);

    CAnimBlock *pAnimBlock = GetAnimationBlock(blockData + 4);
    if (pAnimBlock)
    {
        if (pAnimBlock->m_numAnims == 0)
        {
            pAnimBlock->m_numAnims = *(int32 *)blockData;
            pAnimBlock->m_animIndex = ms_numAnimations;
        }
    }
    else
    {
        pAnimBlock = &ms_aAnimBlocks[ms_numAnimBlocks++];
        pAnimBlock->SetName(blockData + 4);
        pAnimBlock->m_numAnims = *(int32 *)blockData;
        pAnimBlock->m_animIndex = ms_numAnimations;
        pAnimBlock->m_firstAssocGroup = GetFirstAssocGroup(pAnimBlock->m_name);
    }

    pAnimBlock->m_loaded = true;
#ifdef SAMP_BUILD
    ms_pLastLoadedAnimBlock = pAnimBlock;
#endif

    animIndex = pAnimBlock->m_animIndex;

    for (int32 anim = 0; anim < pAnimBlock->m_numAnims; anim++)
    {
        size += RwStreamRead(pStream, &block, sizeof(IFFBlockHeader));

        ROUNDSIZE(block.size);

        size += RwStreamRead(pStream, blockData, block.size);

        CAnimBlendHierarchy *pAnim = &ms_aAnimations[animIndex++];

        pAnim->SetName(blockData);
        pAnim->SetAnimBlock(pAnimBlock - ms_aAnimBlocks);

        bLoadThisAnimCompressed = bLoadCompressed;
        if (pLoadUncompressed)
        {
            // 'int32 i = 0;' on its own line (1313, i is const 0 in the DWARF) and a while loop (its condition at
            // column 10, 'while(' at depth 3): a for loop keeps the list pointer in registers instead of reloading
            // both spilled arguments in the loop's preheader
            int32 i = 0;
            while (pLoadUncompressed[i][0] != '\0')
            {
                if (CKeyGen::GetUppercaseKey(pLoadUncompressed[i]) == pAnim->GetHashKey())
                    bLoadThisAnimCompressed = false;
                i++;
            }
        }

        pAnim->SetCompressed(bLoadThisAnimCompressed);
        pAnim->SetRunCompressed(false);

        animSize = 0;
        size += RwStreamRead(pStream, &dganblock, sizeof(IFFBlockHeader));

        ROUNDSIZE(dganblock.size);

        animSize += RwStreamRead(pStream, &block, sizeof(IFFBlockHeader));

        ROUNDSIZE(block.size);

        animSize += RwStreamRead(pStream, blockData, block.size);

        int32 iNumNodes = *(int32 *)blockData;

        pAnim->SetNumSequences(iNumNodes);
        pAnim->SetAnimSequences(new CAnimBlendSequence[iNumNodes]);

        for (int32 node = 0; node < iNumNodes; node++)
        {
            CheckForPump();

            animSize += RwStreamRead(pStream, &block, sizeof(IFFBlockHeader));

            ROUNDSIZE(block.size);

            animSize += RwStreamRead(pStream, &block, sizeof(IFFBlockHeader));

            ROUNDSIZE(block.size);

            animSize += RwStreamRead(pStream, blockData, block.size);

            CIFFAnimData *pIFFAnimData = (CIFFAnimData *)blockData;
            CAnimBlendSequence *pAnimSeq = pAnim->GetAnimSequence(node);

            pAnimSeq->SetName(pIFFAnimData->NodeName);

            if (block.size == sizeof(CIFFAnimData))
                pAnimSeq->SetBoneTag(pIFFAnimData->BoneTag);

            if (pIFFAnimData->NFrames)
            {
                bool hasScaleAndTranslation = false, hasTranslation = false;

                animSize += RwStreamRead(pStream, &block, sizeof(IFFBlockHeader));

                if (!strncmp(block.tag, "KRTS", 4))
                {
                    hasScaleAndTranslation = true;
                    pAnimSeq->SetNumFrames(pIFFAnimData->NFrames, true, bLoadThisAnimCompressed, NULL);
                }
                else if (!strncmp(block.tag, "KRT0", 4))
                {
                    hasTranslation = true;
                    pAnimSeq->SetNumFrames(pIFFAnimData->NFrames, true, bLoadThisAnimCompressed, NULL);
                }
                else if (!strncmp(block.tag, "KR00", 4))
                {
                    pAnimSeq->SetNumFrames(pIFFAnimData->NFrames, false, bLoadThisAnimCompressed, NULL);
                }

                for (int32 keyframe = 0; keyframe < pAnimSeq->GetNumKeyFrames(); keyframe++)
                {
                    if (hasScaleAndTranslation)
                    {
                        CIFFRTSKey key;
                        CQuaternion q;

                        animSize += RwStreamRead(pStream, &key, sizeof(CIFFRTSKey));

                        q = CQuaternion(key.quatRotation);
                        q.Invert();

                        if (bLoadThisAnimCompressed)
                        {
                            CCompressedAnimBlendKeyFrame &compKey = pAnimSeq->GetCompressedKeyFrame(keyframe);

                            CompressQuaternion(compKey.m_quatRotation, (QuaternionData &)q);
                            CompressAnimTranslationVector(compKey.m_vecTranslation, key.vecTranslation);
                            compKey.m_fDeltaTime = CompressKeyframeTimeFloat(key.time);
                        }
                        else
                        {
                            CAnimBlendKeyFrame &key2 = pAnimSeq->GetKeyFrame(keyframe);

                            key2.m_quatRotation = (QuaternionData &)q;
                            key2.m_vecTranslation = key.vecTranslation;
                            key2.m_fDeltaTime = key.time;
                        }
                    }
                    else if (hasTranslation)
                    {
                        CIFFRTKey key;
                        CQuaternion q;

                        animSize += RwStreamRead(pStream, &key, sizeof(CIFFRTKey));

                        q = CQuaternion(key.quatRotation);
                        q.Invert();

                        if (bLoadThisAnimCompressed)
                        {
                            CCompressedAnimBlendKeyFrame &compKey = pAnimSeq->GetCompressedKeyFrame(keyframe);

                            // the quaternion clamps come first: lines 1503-1508 left no code (the selects take
                            // CompressNormalFloat's lines), the translation clamps are at 1510-1515
                            if (CMaths::Abs(q.x) > 8.0f)
                                q.x = 0.0f;
                            if (CMaths::Abs(q.y) > 8.0f)
                                q.y = 0.0f;
                            if (CMaths::Abs(q.z) > 8.0f)
                                q.z = 0.0f;

                            if (CMaths::Abs(key.vecTranslation.x) > 32.0f)
                                key.vecTranslation.x = 0.0f;
                            if (CMaths::Abs(key.vecTranslation.y) > 32.0f)
                                key.vecTranslation.y = 0.0f;
                            if (CMaths::Abs(key.vecTranslation.z) > 32.0f)
                                key.vecTranslation.z = 0.0f;

                            CompressQuaternion(compKey.m_quatRotation, (QuaternionData &)q);

                            CompressAnimTranslationVector(compKey.m_vecTranslation, key.vecTranslation);
                            compKey.m_fDeltaTime = CompressKeyframeTimeFloat(key.time);
                        }
                        else
                        {
                            CAnimBlendKeyFrame &key2 = pAnimSeq->GetKeyFrame(keyframe);

                            key2.m_quatRotation = (QuaternionData &)q;
                            key2.m_vecTranslation = key.vecTranslation;
                            key2.m_fDeltaTime = key.time;
                        }
                    }
                    else
                    {
                        CIFFRKey key;
                        CQuaternion q;

                        animSize += RwStreamRead(pStream, &key, sizeof(CIFFRKey));

                        q = CQuaternion(key.quatRotation);
                        q.Invert();

                        if (bLoadThisAnimCompressed)
                        {
                            CCompressedAnimBlendKeyFrame &compKey = pAnimSeq->GetCompressedKeyFrame(keyframe);

                            CompressQuaternion(compKey.m_quatRotation, (QuaternionData &)q);
                            compKey.m_fDeltaTime = CompressKeyframeTimeFloat(key.time);
                        }
                        else
                        {
                            CAnimBlendKeyFrame &key2 = pAnimSeq->GetKeyFrame(keyframe);

                            key2.m_quatRotation = (QuaternionData &)q;
                            key2.m_fDeltaTime = key.time;
                        }
                    }
                }
            }
        }

        if (!bLoadThisAnimCompressed)
        {
            pAnim->RemoveQuaternionFlips();
            pAnim->CalcTotalTime();
        }
    }

    if (animIndex > ms_numAnimations)
        ms_numAnimations = animIndex;
}

void CAnimManager::LoadAnimFile(const char *pShortName)
{
    char pFilename[256];
    RwStream *pStream;

    memcpy(pFilename, pShortName, strlen(pShortName) + 1);

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    LoadAnimFile(pStream, true, NULL);

    RwStreamClose(pStream, NULL);
}

void CAnimManager::RemoveLastAnimFile()
{
    ms_numAnimBlocks--;
    ms_numAnimations = ms_aAnimBlocks[ms_numAnimBlocks].m_animIndex;
    for (int32 i = 0; i < ms_aAnimBlocks[ms_numAnimBlocks].m_numAnims; i++)
    {
        CAnimBlendHierarchy *pAnim = &ms_aAnimations[ms_aAnimBlocks[ms_numAnimBlocks].m_animIndex + i];
        pAnim->Shutdown();
    }
    ms_aAnimBlocks[ms_numAnimBlocks].m_loaded = false;
}

void CAnimManager::RemoveAnimBlock(int32 index)
{
    CAnimBlock *pAnimBlock = &ms_aAnimBlocks[index];
    int32 i;

    for (i = 0; i < ms_numAnimAssocDefinitions; i++)
    {
        if (ms_aAnimAssocGroups[i].GetAnimBlock() == pAnimBlock)
            ms_aAnimAssocGroups[i].DestroyAssociations();
    }

    for (i = 0; i < pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy *pAnim = &ms_aAnimations[pAnimBlock->m_animIndex + i];
        pAnim->Shutdown();
    }

    pAnimBlock->m_loaded = false;
    pAnimBlock->m_numRefs = 0;
}

void CAnimManager::AddAnimBlockRef(int32 index)
{
    CAnimBlock *pAnimBlock = &ms_aAnimBlocks[index];
    pAnimBlock->m_numRefs++;
}

void CAnimManager::RemoveAnimBlockRef(int32 index)
{
    CAnimBlock *pAnimBlock = &ms_aAnimBlocks[index];
    pAnimBlock->m_numRefs--;
}

void CAnimManager::RemoveAnimBlockRefWithoutDelete(int32 index)
{
    CAnimBlock *pAnimBlock = &ms_aAnimBlocks[index];
    pAnimBlock->m_numRefs--;
}

int32 CAnimManager::GetNumRefsToAnimBlock(int32 index)
{
    CAnimBlock *pAnimBlock = &ms_aAnimBlocks[index];
    return pAnimBlock->m_numRefs;
}
