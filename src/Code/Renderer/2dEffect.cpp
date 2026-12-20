#include "2DEffect.h"
#include "../Peds/PedAttractor.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../../RWMBR/SDK/src/plcore/babinary.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"

#include <string.h>

RwInt32 g2dEffectPluginOffset;

// the plugin's RenderWare ID: Rockstar's vendor ID (0x253F2) and plugin 0xF8; name ours, not the original's
// (unconfirmed)
#define rwID_2DEFFECTPLUGIN 0x253F2F8

bool CScripted2dEffects::ms_activated[MAX_NUM_SCRIPTED_EFFECTS];
UInt16 CScripted2dEffects::ScriptReferenceIndex[MAX_NUM_SCRIPTED_EFFECTS];
int CScripted2dEffects::ms_effectSequenceTaskIDs[MAX_NUM_SCRIPTED_EFFECTS];
CEffectUserList CScripted2dEffects::ms_userLists[MAX_NUM_SCRIPTED_EFFECTS];
C2dEffect CScripted2dEffects::ms_effects[MAX_NUM_SCRIPTED_EFFECTS];
CScriptedEffectPairs CScripted2dEffects::ms_effectPairs[MAX_NUM_SCRIPTED_EFFECTS];
bool CScripted2dEffects::ms_useAgainFlags[MAX_NUM_SCRIPTED_EFFECTS];
float CScripted2dEffects::ms_radii[MAX_NUM_SCRIPTED_EFFECTS];

void CScripted2dEffects::Init()
{
    int i;

    for (i = 0; i < MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        ms_activated[i] = false;
        ScriptReferenceIndex[i] = 1;
        ms_userLists[i].Flush();
        ms_effectSequenceTaskIDs[i] = -1;
        ms_effectPairs[i].Flush();
        ms_useAgainFlags[i] = false;
        ms_radii[i] = -1.0f;
    }
}

CScriptedEffectPair::CScriptedEffectPair()
{
    Flush();
}

CScriptedEffectPair::~CScriptedEffectPair()
{
}

void CScriptedEffectPair::Flush()
{
    m_iEffect1 = -1;
    m_iWaitingTask1 = -1;
    m_iPartnerTask1 = -1;
    m_iPartnerUseMode1 = -1;
    m_iEffect2 = -1;
    m_iWaitingTask2 = -1;
    m_iPartnerUseMode2 = -1;
    // original bug: m_iPartnerTask2 is never reset (the first half resets all four)
    m_bUsePartnerImmediately = false;
}

CScriptedEffectPairs::CScriptedEffectPairs()
{
    Flush();
}

CScriptedEffectPairs::~CScriptedEffectPairs()
{
}

int32 CScripted2dEffects::AddScripted2DEffect(const float fRadius)
{
    int32 i2dEffectID;
    int32 i;

    for (i = 0; i < MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        if (!ms_activated[i])
        {
            i2dEffectID = i;
            ms_activated[i2dEffectID] = true;
            ms_effectSequenceTaskIDs[i2dEffectID] = -1;
            ms_userLists[i2dEffectID].Flush();
            ms_effectPairs[i2dEffectID].Flush();
            ms_useAgainFlags[i2dEffectID] = false;
            ms_radii[i2dEffectID] = fRadius;
            return i2dEffectID;
        }
    }

    return -1;
}

void CScripted2dEffects::ReturnScripted2DEffect(int32 id)
{
    ms_activated[id] = false;
    GetPedAttractorManager()->RemoveEffect(&ms_effects[id]);
}

void CScriptedEffectPairs::Flush()
{
    int i;

    for (i = 0; i < MAX_NUM_EFFECT_PAIRS; i++)
        m_pairs[i].Flush();

    m_iNoOfPairs = 0;
}

void CScriptedEffectPairs::AddPair(const CScriptedEffectPair &a)
{
    if (m_iNoOfPairs < MAX_NUM_EFFECT_PAIRS)
    {
        m_pairs[m_iNoOfPairs] = a;
        m_iNoOfPairs++;
    }
}

const CScriptedEffectPairs &CScripted2dEffects::GetEffectPairs(const C2dEffect *pEffect)
{
    const int index = GetIndex(pEffect);

    const CScriptedEffectPairs &effectPairs = ms_effectPairs[index];
    return effectPairs;
}

// ms_effects' index of pEffect, or -1 if it isn't a scripted effect
// index is a constant -1 in the DWARF: the found arm's "index = i" folds into the select that merges the two exits
int CScripted2dEffects::GetIndex(const C2dEffect *pEffect)
{
    int index = -1;
    int i;
    for (i = 0; i < MAX_NUM_SCRIPTED_EFFECTS; i++)
    {
        const C2dEffect *p = &ms_effects[i];
        if (p == pEffect)
        {
            index = i;
            break;
        }
    }

    return index;
}

typedef struct
{
    RwRGBA_Base m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_flags;
    char m_coronaTex[24];
    char m_shadowTex[24];
    uint8 m_shadowDepth;
    uint8 m_extraFlags;
} OldLightAttrFileStructure;

typedef struct
{
    RwRGBA_Base m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_flags;
    char m_coronaTex[24];
    char m_shadowTex[24];
    uint8 m_shadowDepth;
    uint8 m_extraFlags;
    int8 m_lightDirX;
    int8 m_lightDirY;
    int8 m_lightDirZ;
} LightAttrFileStructure;

typedef struct
{
    char m_name[24];
} ParticleAttrFileStructure;

typedef struct
{
    int32 type;
    float dx;
    float dy;
    float dz;
    float dx2;
    float dy2;
    float dz2;
    float dx3;
    float dy3;
    float dz3;
    char cScriptName[8];
    int32 interest;
    int16 lookAt;
    int16 flags;
} PedQueueAttrFileStructure;

struct RoadsignAttrFileStructure
{
    float width;
    float height;
    float rotX;
    float rotY;
    float rotZ;
    uint16 flags;
    char textTabPtr[64];
};

template <class T>
void SwapEndianness(T *object);

template <>
void SwapEndianness<LightAttrFileStructure>(LightAttrFileStructure *object)
{
}

template <>
void SwapEndianness<OldLightAttrFileStructure>(OldLightAttrFileStructure *object)
{
}

template <>
void SwapEndianness<ParticleAttrFileStructure>(ParticleAttrFileStructure *object)
{
}

template <>
void SwapEndianness<RoadsignAttrFileStructure>(RoadsignAttrFileStructure *object)
{
}

template <>
void SwapEndianness<PedQueueAttrFileStructure>(PedQueueAttrFileStructure *object)
{
}

static void *RpGeometry2dEffectConstructor(void *pGeometry, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset) = NULL;
    return pGeometry;
}

static void *RpGeometry2dEffectDestructor(void *pGeometry, RwInt32 offset, RwInt32 size)
{
    for (int32 i = 0; i < RpGeometryGetNum2dEffects((RpGeometry *)pGeometry); i++)
        RpGeometryGet2dEffect((RpGeometry *)pGeometry, i)->Shutdown();

    if (*RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset))
        CMemoryMgr::Free(*RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset));

    return pGeometry;
}

static void *RpGeometry2dEffectCopy(void *pGeometry, const void *pOtherGeometry, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(void *, pGeometry, g2dEffectPluginOffset) = NULL;
    return pGeometry;
}

static RwStream *RpGeometry2dEffectStreamRead(RwStream *pStream, RwInt32 len, void *pData, RwInt32 offset, RwInt32 size)
{
    uint32 num;
    uint32 effectFileSize;
    uint32 type;
    static int32 particleTxdSlot = -1;

    if (particleTxdSlot == -1)
        particleTxdSlot = CTxdStore::FindTxdSlot("particle");

    RwStreamReadUInt32(pStream, &num, sizeof(num));

    if (num)
    {
        // the geometry's effects: their count, then the effects themselves (RpGeometryGet2dEffect)
        void *pBuffer = CMemoryMgr::Malloc(num * sizeof(C2dEffect) + sizeof(uint32));
        C2dEffect *pEffects = (C2dEffect *)((uint8 *)pBuffer + sizeof(uint32));

        for (int32 i = 0; i < num; i++)
        {
            bool bFail = false;

            RwStreamReadReal(pStream, (RwReal *)&pEffects[i].m_posn, sizeof(CVector));
            RwStreamReadUInt32(pStream, &type, sizeof(type));
            pEffects[i].m_type = type;
            RwStreamReadUInt32(pStream, &effectFileSize, sizeof(effectFileSize));

            switch (pEffects[i].m_type)
            {
            case ET_LIGHT:
            {
                LightAttrFileStructure light;

                if (effectFileSize == sizeof(LightAttrFileStructure))
                {
                    RwStreamRead(pStream, &light, sizeof(LightAttrFileStructure));
                    SwapEndianness(&light);
                    pEffects[i].attr.l.m_colour = light.m_colour;
                    pEffects[i].attr.l.m_lodDistance = light.m_lodDistance;
                    pEffects[i].attr.l.m_size = light.m_size;
                    pEffects[i].attr.l.m_coronaSize = light.m_coronaSize;
                    pEffects[i].attr.l.m_shadowSize = light.m_shadowSize;
                    pEffects[i].attr.l.m_flashiness = light.m_flashiness;
                    pEffects[i].attr.l.m_reflectionType = light.m_reflectionType;
                    pEffects[i].attr.l.m_lensFlareType = light.m_lensFlareType;
                    pEffects[i].attr.l.m_shadowAlpha = light.m_shadowAlpha;
                    pEffects[i].attr.l.m_flags = light.m_flags | (light.m_extraFlags << 8);
                    pEffects[i].attr.l.m_shadowDepth = light.m_shadowDepth;
                    pEffects[i].attr.l.m_lightDirX = light.m_lightDirX;
                    pEffects[i].attr.l.m_lightDirY = light.m_lightDirY;
                    pEffects[i].attr.l.m_lightDirZ = light.m_lightDirZ;

                    CTxdStore::PushCurrentTxd();
                    CTxdStore::SetCurrentTxd(particleTxdSlot, NULL);
                    pEffects[i].attr.l.m_pCoronaTex = RwTextureRead(light.m_coronaTex, NULL);
                    pEffects[i].attr.l.m_pShadowTex = RwTextureRead(light.m_shadowTex, NULL);
                    CTxdStore::PopCurrentTxd();
                }
                else if (effectFileSize == sizeof(OldLightAttrFileStructure))
                {
                    // the old format has no light direction: it defaults to (0, 0, 100)
                    RwStreamRead(pStream, &light, sizeof(OldLightAttrFileStructure));
                    SwapEndianness((OldLightAttrFileStructure *)&light);
                    pEffects[i].attr.l.m_colour = light.m_colour;
                    pEffects[i].attr.l.m_lodDistance = light.m_lodDistance;
                    pEffects[i].attr.l.m_size = light.m_size;
                    pEffects[i].attr.l.m_coronaSize = light.m_coronaSize;
                    pEffects[i].attr.l.m_shadowSize = light.m_shadowSize;
                    pEffects[i].attr.l.m_flashiness = light.m_flashiness;
                    pEffects[i].attr.l.m_reflectionType = light.m_reflectionType;
                    pEffects[i].attr.l.m_lensFlareType = light.m_lensFlareType;
                    pEffects[i].attr.l.m_shadowAlpha = light.m_shadowAlpha;
                    pEffects[i].attr.l.m_flags = light.m_flags | (light.m_extraFlags << 8);
                    pEffects[i].attr.l.m_shadowDepth = light.m_shadowDepth;
                    pEffects[i].attr.l.m_lightDirX = 0;
                    pEffects[i].attr.l.m_lightDirY = 0;
                    pEffects[i].attr.l.m_lightDirZ = 100;

                    CTxdStore::PushCurrentTxd();
                    CTxdStore::SetCurrentTxd(particleTxdSlot, NULL);
                    pEffects[i].attr.l.m_pCoronaTex = RwTextureRead(light.m_coronaTex, NULL);
                    pEffects[i].attr.l.m_pShadowTex = RwTextureRead(light.m_shadowTex, NULL);
                    CTxdStore::PopCurrentTxd();
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            case ET_PARTICLE:
            {
                ParticleAttrFileStructure particle;

                if (effectFileSize == sizeof(ParticleAttrFileStructure))
                {
                    RwStreamRead(pStream, &particle, sizeof(ParticleAttrFileStructure));
                    SwapEndianness(&particle);
                    strcpy(pEffects[i].attr.p.m_name, particle.m_name);
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            case ET_ROADSIGN:
            {
                RoadsignAttrFileStructure fsRoadsign;

                if (effectFileSize == sizeof(RoadsignAttrFileStructure))
                {
                    RwStreamRead(pStream, &fsRoadsign, sizeof(RoadsignAttrFileStructure));
                    SwapEndianness(&fsRoadsign);

                    CRoadsignAttr *attrRoadsign = &pEffects[i].attr.rs;
                    attrRoadsign->width = fsRoadsign.width;
                    attrRoadsign->height = fsRoadsign.height;
                    attrRoadsign->rotX = fsRoadsign.rotX;
                    attrRoadsign->rotY = fsRoadsign.rotY;
                    attrRoadsign->rotZ = fsRoadsign.rotZ;
                    attrRoadsign->flags = fsRoadsign.flags;
                    attrRoadsign->m_rsAtomic = NULL;

                    char *dstTextTabPtr = (char *)CMemoryMgr::Malloc(sizeof(fsRoadsign.textTabPtr));
                    attrRoadsign->textTabPtr = dstTextTabPtr;

                    char *srcText = fsRoadsign.textTabPtr;
                    char *dstText = dstTextTabPtr;
                    memcpy(dstText, srcText, sizeof(fsRoadsign.textTabPtr));
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            case ET_ENTRYEXIT:
            {
                // the shorter, older format stops after cTitle: open all day, no extra flags
                CEntryExitAttr entryexit;
                entryexit.openTime = 0;
                entryexit.shutTime = 24;

                if (effectFileSize == sizeof(CEntryExitAttr) || effectFileSize == sizeof(CEntryExitAttr) - 4)
                {
                    RwStreamRead(pStream, &entryexit, effectFileSize);

                    CEntryExitAttr *attrEntryExit = &pEffects[i].attr.e;
                    attrEntryExit->prot = entryexit.prot;
                    attrEntryExit->wx = entryexit.wx;
                    attrEntryExit->wy = entryexit.wy;
                    attrEntryExit->spawnx = entryexit.spawnx;
                    attrEntryExit->spawny = entryexit.spawny;
                    attrEntryExit->spawnz = entryexit.spawnz;
                    attrEntryExit->spawnrot = entryexit.spawnrot;
                    attrEntryExit->areacode = entryexit.areacode;
                    attrEntryExit->flags = entryexit.flags;
                    attrEntryExit->extracol = entryexit.extracol;
                    strncpy(attrEntryExit->cTitle, entryexit.cTitle, 8);
                    attrEntryExit->openTime = entryexit.openTime;
                    attrEntryExit->shutTime = entryexit.shutTime;
                    attrEntryExit->extraFlags = entryexit.extraFlags;
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            case ET_COVERPOINT:
            {
                CCoverPointAttr coverpoint;

                if (effectFileSize == sizeof(CCoverPointAttr))
                {
                    RwStreamRead(pStream, &coverpoint, sizeof(CCoverPointAttr));

                    CCoverPointAttr *attrCoverPoint = &pEffects[i].attr.c;
                    attrCoverPoint->DirOfCoverX = coverpoint.DirOfCoverX;
                    attrCoverPoint->DirOfCoverY = coverpoint.DirOfCoverY;
                    attrCoverPoint->Usage = coverpoint.Usage;
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            // an empty case (the line table has four more lines here than the cases need): SimplifyCFG drops it and
            // moves the last case (ET_PEDQUEUE) into its slot, which sets the order LICM hoists the two buffer
            // addresses in; unconfirmed which value it was
            case ET_SUNGLARE:
                break;
            case ET_TRIGGERPOINT:
            {
                CTriggerPointAttr trigger;

                if (effectFileSize == sizeof(CTriggerPointAttr))
                {
                    RwStreamRead(pStream, &trigger, sizeof(CTriggerPointAttr));

                    CTriggerPointAttr *attrTriggerPoint = &pEffects[i].attr.t;
                    attrTriggerPoint->Index = trigger.Index;
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            case ET_ESCALATOR:
            {
                CEscalatorAttr escalator;

                if (effectFileSize == sizeof(CEscalatorAttr))
                {
                    RwStreamRead(pStream, &escalator, sizeof(CEscalatorAttr));

                    CEscalatorAttr *attrEscalator = &pEffects[i].attr.es;
                    attrEscalator->bGoingUp = escalator.bGoingUp;
                    attrEscalator->Coors1X = escalator.Coors1X;
                    attrEscalator->Coors1Y = escalator.Coors1Y;
                    attrEscalator->Coors1Z = escalator.Coors1Z;
                    attrEscalator->Coors2X = escalator.Coors2X;
                    attrEscalator->Coors2Y = escalator.Coors2Y;
                    attrEscalator->Coors2Z = escalator.Coors2Z;
                    attrEscalator->Coors3X = escalator.Coors3X;
                    attrEscalator->Coors3Y = escalator.Coors3Y;
                    attrEscalator->Coors3Z = escalator.Coors3Z;
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            case ET_PEDQUEUE:
            {
                PedQueueAttrFileStructure pedqueue;

                if (effectFileSize == sizeof(PedQueueAttrFileStructure))
                {
                    RwStreamRead(pStream, &pedqueue, sizeof(PedQueueAttrFileStructure));
                    SwapEndianness(&pedqueue);

                    CPedQueueAttr *attrPedQueue = &pEffects[i].attr.q;
                    attrPedQueue->m_queueDir.x = pedqueue.dx;
                    attrPedQueue->m_queueDir.y = pedqueue.dy;
                    attrPedQueue->m_queueDir.z = pedqueue.dz;
                    attrPedQueue->m_useDir.x = pedqueue.dx2;
                    attrPedQueue->m_useDir.y = pedqueue.dy2;
                    attrPedQueue->m_useDir.z = pedqueue.dz2;
                    attrPedQueue->m_forwardDir.x = pedqueue.dx3;
                    attrPedQueue->m_forwardDir.y = pedqueue.dy3;
                    attrPedQueue->m_forwardDir.z = pedqueue.dz3;
                    attrPedQueue->m_type = pedqueue.type;
                    attrPedQueue->m_interest = pedqueue.interest;
                    attrPedQueue->m_lookAt = pedqueue.lookAt;
                    attrPedQueue->m_flags = pedqueue.flags;
                    strncpy(attrPedQueue->m_scriptName, pedqueue.cScriptName, 8);
                }
                else
                {
                    bFail = true;
                }
                break;
            }
            }

            // an effect of an unknown size is skipped and dropped from the count
            if (bFail)
            {
                RwStreamSkip(pStream, effectFileSize);
                i--;
                num--;
            }
        }

        *(uint32 *)pBuffer = num;
        *RWPLUGINOFFSET(void *, pData, g2dEffectPluginOffset) = pBuffer;
    }

    return pStream;
}

static RwStream *RpGeometry2dEffectStreamWrite(RwStream *pStream, RwInt32 len, const void *pData, RwInt32 offset,
                                               RwInt32 size)
{
    return pStream;
}

static RwInt32 RpGeometry2dEffectStreamGetSize(const void *pData, RwInt32 offset, RwInt32 size)
{
    return -1;
}

bool C2dEffect::PluginAttach()
{
    int plugInSize = sizeof(void *);

    g2dEffectPluginOffset = RpGeometryRegisterPlugin(plugInSize, rwID_2DEFFECTPLUGIN, RpGeometry2dEffectConstructor,
                                                     RpGeometry2dEffectDestructor, RpGeometry2dEffectCopy);

    RpGeometryRegisterPluginStream(rwID_2DEFFECTPLUGIN, RpGeometry2dEffectStreamRead, RpGeometry2dEffectStreamWrite,
                                   RpGeometry2dEffectStreamGetSize);

    return g2dEffectPluginOffset != -1;
}

// The roadsign flags' 2-bit fields: lines 1-4 (0 means 4), letters per line 2, 4, 8 or 16 (0 means 16), and the
// palette
uint16 C2dEffect::Roadsign_GetNumLinesFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 numLines;

    switch (rsFlags.nNumLines)
    {
    case 1:
        numLines = 1;
        break;
    case 2:
        numLines = 2;
        break;
    case 3:
        numLines = 3;
        break;
    case 0:
    default:
        numLines = 4;
        break;
    }

    return numLines;
}

uint16 C2dEffect::Roadsign_GetNumLettersFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 numLetters;

    switch (rsFlags.nNumLetters)
    {
    case 1:
        numLetters = 2;
        break;
    case 2:
        numLetters = 4;
        break;
    case 3:
        numLetters = 8;
        break;
    case 0:
    default:
        numLetters = 16;
        break;
    }

    return numLetters;
}

uint16 C2dEffect::Roadsign_GetPaletteIDFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 palID;

    switch (rsFlags.nPaletteID)
    {
    case 1:
        palID = 1;
        break;
    case 2:
        palID = 2;
        break;
    case 3:
        palID = 3;
        break;
    case 0:
    default:
        palID = 0;
        break;
    }

    return palID;
}
