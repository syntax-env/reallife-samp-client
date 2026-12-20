// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/handy.h"
#include "../Core/Endianness.h"

enum e2dEffectType
{
    ET_LIGHT,
    ET_PARTICLE,
    ET_PEDQUEUE = 3,
    ET_SUNGLARE,
    ET_INTERIOR,
    ET_ENTRYEXIT,
    ET_ROADSIGN,
    ET_TRIGGERPOINT,
    ET_COVERPOINT,
    ET_ESCALATOR,
};

enum eFlashiness
{
    FL_CONSTANT,
    FL_RANDOM,
    FL_RANDOM_OVERRIDE_IF_WET,
    FL_ONCE_SECOND,
    FL_TWICE_SECOND,
    FL_FIVE_SECOND,
    FL_RANDOM_FLASHINESS,
    FL_OFF,
    FL_RED_LIGHTS_FOR_BRIDGE,
    FL_ALARM,
    FL_ON_WHEN_RAINING,
    FL_CYCLE_1,
    FL_CYCLE_2,
    FL_CYCLE_3,
};

enum ePedQueueType
{
    QT_ATM,
    QT_SEAT,
    QT_BUS_STOP,
    QT_PIZZA,
    QT_SHELTER,
    QT_TRIGGER_SCRIPT,
    QT_LOOK_AT,
    QT_SCRIPTED,
    QT_PARK,
    QT_STEP,
    MAX_NUM_QUEUE_TYPES,
};

// CInteriorAttr::m_type; also the furniture group FurnitureManager_c reads (GetGroupId)
enum eInteriorType
{
    IT_SHOP,
    IT_OFFICE,
    IT_LOUNGE,
    IT_BEDROOM,
    IT_KITCHEN,
    IT_BATHROOM,
    IT_OFFLICENSE,
    IT_HOTELROOM,
    IT_MISC,
    MAX_NUM_INTERIOR_TYPES,
    IT_TESTROOM = 99,
};

struct CLightAttr
{
    RwRGBA_Base m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint16 m_flags;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_shadowDepth;
    int8 m_lightDirX;
    int8 m_lightDirY;
    int8 m_lightDirZ;
    RwTexture *m_pCoronaTex;
    RwTexture *m_pShadowTex;
};

struct CParticleAttr
{
    char m_name[24];
};

struct CPedQueueAttr
{
    RwV3d m_queueDir;
    RwV3d m_useDir;
    RwV3d m_forwardDir;
    uint8 m_type;
    uint8 m_interest;
    uint8 m_lookAt;
    uint8 m_flags;
    char m_scriptName[8];
};

struct CInteriorAttr
{
    uint8 m_type;
    int8 m_group;
    uint8 m_width;
    uint8 m_depth;
    uint8 m_height;
    int8 m_door;
    int8 m_lDoorStart;
    int8 m_lDoorEnd;
    int8 m_rDoorStart;
    int8 m_rDoorEnd;
    int8 m_tDoorStart;
    int8 m_tDoorEnd;
    int8 m_lWindowStart;
    int8 m_lWindowEnd;
    int8 m_rWindowStart;
    int8 m_rWindowEnd;
    int8 m_tWindowStart;
    int8 m_tWindowEnd;
    int8 m_noGoLeft[3];
    int8 m_noGoBottom[3];
    int8 m_noGoWidth[3];
    int8 m_noGoDepth[3];
    uint8 m_seed;
    uint8 m_status;
    float m_rot;
};

struct CEntryExitAttr
{
    float prot;
    float wx;
    float wy;
    float spawnx;
    float spawny;
    float spawnz;
    float spawnrot;
    int16 areacode;
    uint8 flags;
    uint8 extracol;
    char cTitle[8];
    uint8 openTime;
    uint8 shutTime;
    uint8 extraFlags;
};

struct CRoadsignAttrFlags
{
    uint16 nNumLines : 2;
    uint16 nNumLetters : 2;
    uint16 nPaletteID : 2;
    // Unnamed, so not in the DWARF (its width is unconfirmed): it makes the bit-fields' storage an i16, and arm64's
    // calls that take the struct by value then load it as one zero-extended halfword (CEntity::CreateEffects)
    // rather than through a coercion temporary.
    uint16 : 10;
};

struct CRoadsignAttr
{
    float width;
    float height;
    float rotX;
    float rotY;
    float rotZ;
    union
    {
        uint16 flags;
        CRoadsignAttrFlags rsFlags;
    };
    char *textTabPtr;
    RpAtomic *m_rsAtomic;
};

struct CTriggerPointAttr
{
    Int32 Index;
};

struct CCoverPointAttr
{
    float DirOfCoverX;
    float DirOfCoverY;
    Int8 Usage;
};

struct CEscalatorAttr
{
    float Coors1X;
    float Coors1Y;
    float Coors1Z;
    float Coors2X;
    float Coors2Y;
    float Coors2Z;
    float Coors3X;
    float Coors3Y;
    float Coors3Z;
    bool bGoingUp;
};

class C2dEffect
{
public:
    CVector m_posn;
    uint8 m_type;
    union
    {
        CLightAttr l;
        CParticleAttr p;
        CPedQueueAttr q;
        CInteriorAttr i;
        CEntryExitAttr e;
        CRoadsignAttr rs;
        CTriggerPointAttr t;
        CCoverPointAttr c;
        CEscalatorAttr es;
    } attr;
    void Shutdown();
    static bool PluginAttach();
    static uint16 Roadsign_GetNumLinesFromFlags(CRoadsignAttrFlags rsFlags);
    static uint16 Roadsign_GetNumLettersFromFlags(CRoadsignAttrFlags rsFlags);
    static uint16 Roadsign_GetPaletteIDFromFlags(CRoadsignAttrFlags rsFlags);
};

class CEffectUserList
{
public:
    // the DWARF's anonymous enums (2DEffect.h:540 and 545)
    enum
    {
        MAX_NUM_USER_TYPES = 4,
    };
    // m_userTypes' special values (else a model index)
    enum
    {
        EMPTY_SLOT = -1,
        SLOT_IS_PEDTYPE = -2,  // m_userTypesByPedType has the ped type
    };
    int m_userTypes[MAX_NUM_USER_TYPES];
    int m_userTypesByPedType[MAX_NUM_USER_TYPES];
    bool m_bUseList;
    CEffectUserList() { Flush(); }
    ~CEffectUserList() {}
    void Flush();
    bool IsUserModel(const int iModelIndex)
    {
        bool b;  // in the DWARF with no location: what it held left no trace
        if (!m_bUseList)
            return true;
        for (int i = 0; i < MAX_NUM_USER_TYPES; i++)
        {
            if (m_userTypes[i] == iModelIndex)
                return true;
        }
        return false;
    }
    bool AddUserByType(const int iPedTypeID)
    {
        m_bUseList = true;
        int i = 0;
        bool bFoundSlot = false;
        while (i < MAX_NUM_USER_TYPES && !bFoundSlot)
        {
            if (m_userTypes[i] == EMPTY_SLOT)
            {
                m_userTypes[i] = SLOT_IS_PEDTYPE;
                m_userTypesByPedType[i] = iPedTypeID;
                bFoundSlot = true;
            }
            i++;
        }
        return bFoundSlot;
    }
    bool IsUserType(const int iPedType)
    {
        bool b;  // as in IsUserModel
        for (int i = 0; i < MAX_NUM_USER_TYPES; i++)
        {
            if (m_userTypes[i] == SLOT_IS_PEDTYPE && m_userTypesByPedType[i] == iPedType)
                return true;
        }
        return false;
    }
};

class CScriptedEffectPair
{
public:
    // m_iPartnerUseMode1/2 (the DWARF's anonymous enum, 2DEffect.h:678): after the pair's tasks, whether the ped
    // waits for another partner
    enum
    {
        MODE_USE_PARTNER_ONCE,
        MODE_LOOK_FOR_ANOTHER_PARTNER,
    };
    int m_iEffect1;
    int m_iWaitingTask1;
    int m_iPartnerTask1;
    int m_iPartnerUseMode1;
    int m_iEffect2;
    int m_iWaitingTask2;
    int m_iPartnerTask2;
    int m_iPartnerUseMode2;
    bool m_bUsePartnerImmediately;
    CScriptedEffectPair();
    ~CScriptedEffectPair();
    void Flush();
};

class CScriptedEffectPairs
{
public:
    // the DWARF's anonymous enum (2DEffect.h:730)
    enum
    {
        MAX_NUM_EFFECT_PAIRS = 4,
    };
    int m_iNoOfPairs;
    CScriptedEffectPair m_pairs[MAX_NUM_EFFECT_PAIRS];
    CScriptedEffectPairs();
    ~CScriptedEffectPairs();
    void AddPair(const CScriptedEffectPair &a);
    void Flush();
};

class CScripted2dEffects
{
public:
    // the DWARF's anonymous enum (2dEffect.h:764)
    enum
    {
        MAX_NUM_SCRIPTED_EFFECTS = 64,
    };
    static bool ms_activated[64];
    static UInt16 ScriptReferenceIndex[64];
    static int ms_effectSequenceTaskIDs[64];
    static CEffectUserList ms_userLists[64];
    static C2dEffect ms_effects[64];
    static CScriptedEffectPairs ms_effectPairs[64];
    static bool ms_useAgainFlags[64];
    static float ms_radii[64];
    static const CScriptedEffectPairs &GetEffectPairs(const C2dEffect *pEffect);
    static int32 AddScripted2DEffect(const float fRadius);
    static void ReturnScripted2DEffect(int32 id);
    static int GetIndex(const C2dEffect *pEffect);
    static void Init();
    static void Save();
    static void Load();
};

inline void C2dEffect::Shutdown()
{
    if (m_type == ET_LIGHT)
    {
        if (attr.l.m_pCoronaTex)
        {
            RwTextureDestroy(attr.l.m_pCoronaTex);
            attr.l.m_pCoronaTex = NULL;
        }

        if (attr.l.m_pShadowTex)
        {
            RwTextureDestroy(attr.l.m_pShadowTex);
            attr.l.m_pShadowTex = NULL;
        }
    }
    else if (m_type == ET_ROADSIGN)
    {
        if (attr.rs.textTabPtr)
        {
            CMemoryMgr::Free(attr.rs.textTabPtr);
            attr.rs.textTabPtr = NULL;
        }

        if (attr.rs.m_rsAtomic)
        {
            DESTROYATOMIC(attr.rs.m_rsAtomic);
            attr.rs.m_rsAtomic = NULL;
        }
    }
}

inline void CEffectUserList::Flush()
{
    for (int i = 0; i < MAX_NUM_USER_TYPES; i++)
    {
        m_userTypes[i] = EMPTY_SLOT;
        m_userTypesByPedType[i] = EMPTY_SLOT;
    }
    m_bUseList = false;
}

extern RwInt32 g2dEffectPluginOffset;

inline uint32 RpGeometryGetNum2dEffects(RpGeometry *pGeom)
{
    if (*RWPLUGINOFFSET(uint32 *, pGeom, g2dEffectPluginOffset))
        return **RWPLUGINOFFSET(uint32 *, pGeom, g2dEffectPluginOffset);
    return 0;
}

inline C2dEffect *RpGeometryGet2dEffect(RpGeometry *pGeom, uint32 index)
{
    // the plugin's data is the effect count (a uint32) followed by the effects
    C2dEffect *pEffects = (C2dEffect *)(*RWPLUGINOFFSET(uint8 *, pGeom, g2dEffectPluginOffset) + 4);
    return &pEffects[index];
}
