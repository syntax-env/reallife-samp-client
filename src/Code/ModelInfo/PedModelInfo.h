#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "ClumpModelInfo.h"
#include "../Peds/PedType.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../Collision/ColModel.h"

class CColModel;

enum ePedPieceTypes
{
    PED_COL_SPHERE_LEG,
    PED_COL_SPHERE_MID,
    PED_COL_SPHERE_HEAD,
    PED_SPHERE_CHEST,
    PED_SPHERE_MIDSECTION,
    PED_SPHERE_UPPERARM_L,
    PED_SPHERE_UPPERARM_R,
    PED_SPHERE_LEG_L,
    PED_SPHERE_LEG_R,
    PED_SPHERE_HEAD,
};

enum ePedModelInfoFlags
{
    PED_MINFO_FLAG_BUYSDRUGS,
};

typedef struct
{
    char *pName;
    uint32 boneId;
    int32 nPieceType;
    float xOffset;
    float yOffset;
    float zOffset;
    float fRadius;
} colModelNodeInfo;

// m_pColNodeInfos' entries; name ours, not the original's (unconfirmed); a define, as PedModelInfo.cpp's DWARF has no
// enum for it
#define NUM_PED_COL_SPHERES 12

class CPedModelInfo : public CClumpModelInfo
{
protected:
    static RwObjectNameIdAssocation m_pPedIds[];
    static colModelNodeInfo m_pColNodeInfos[];
    AssocGroupId m_motionAnimGroup;
    ePedType m_defaultPedType;
    ePedStats m_defaultPedStats;
    uint16 m_drivesWhichCars;
    uint16 m_flags;
    CColModel *m_pHitColModel;
    int8 m_radio1;
    int8 m_radio2;
    UInt8 m_Race;
    Int16 m_AudioPedType;
    Int16 m_FirstVoice;
    Int16 m_LastVoice;
    Int16 m_NextVoice;
public:
    CPedModelInfo() { m_pHitColModel = NULL; }
    virtual ~CPedModelInfo() { delete m_pHitColModel; }  // vtable 0
    virtual uint8 GetModelType() { return MI_TYPE_PED; }  // vtable 5
    virtual void SetClump(RpClump *pClump);  // vtable 17
    void SetLowDetailClump(RpClump *);
    virtual void DeleteRwObject();  // vtable 9
    void SetMotionAnimGroup(AssocGroupId grp) { m_motionAnimGroup = grp; }
    AssocGroupId GetMotionAnimGroup() { return m_motionAnimGroup; }
    void SetDefaultPedType(ePedType type) { m_defaultPedType = type; }
    ePedType GetDefaultPedType() { return m_defaultPedType; }
    void SetDefaultPedStats(ePedStats nType) { m_defaultPedStats = nType; }
    ePedStats GetDefaultPedStats() { return m_defaultPedStats; }
    void AddXtraAtomics(RpClump *pClump);
    void SetCanDriveCars(uint32 drives) { m_drivesWhichCars = drives; }
    bool CanPedDriveCars(uint32 type) { return (m_drivesWhichCars & (1 << type)) != 0; }
    void SetRace(UInt8 Race) { m_Race = Race; }
    UInt8 GetRace() { return m_Race; }
    void SetFlags(uint32 flags) { m_flags = flags; }
    bool GetFlag(uint32 type) { return (m_flags & (1 << type)) != 0; }
    static RwTexture *GetLastFaceTexture();
    void SetFaceTexture(RwTexture *pTexture);
    CColModel *GetHitColModel() { return m_pHitColModel; }
    void SetRadioStations(int32 radio1, int32 radio2)
    {
        m_radio1 = radio1;
        m_radio2 = radio2;
    }
    int32 GetFirstRadioStation() { return m_radio1; }
    int32 GetSecondRadioStation() { return m_radio2; }
    void CreateHitColModelSkinned(RpClump *pClump);
    CColModel *AnimatePedColModelSkinned(RpClump *pClump);
    CColModel *AnimatePedColModelSkinnedWorld(RpClump *pClump);
    void SetAudioPedType(Int16 apt) { m_AudioPedType = apt; }
    Int16 GetAudioPedType() { return m_AudioPedType; }
    void SetFirstVoice(Int16 fv) { m_FirstVoice = fv; }
    Int16 GetFirstVoice() { return m_FirstVoice; }
    void SetLastVoice(Int16 lv) { m_LastVoice = lv; }
    Int16 GetLastVoice() { return m_LastVoice; }
    void SetNextVoice(Int16 nv) { m_NextVoice = nv; }
    Int16 GetNextVoice() { return m_NextVoice; }
    void IncrementVoice();
};
