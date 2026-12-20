#pragma once

#include <stddef.h>
#include <string.h>
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Quaternion.h"
#include "../Maths/Vector.h"
#include "ClumpModelInfo.h"
#include "../Templates/Pool.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/src/plcore/batype.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bamateri.h"

class CVector;
class CVehicle;
class CVehicleModelInfo;
struct UpgradePosnDesc;
struct VehicleDesc;

enum VehicleType
{
    VEHICLE_TYPE_NONE = -1,
    VEHICLE_TYPE_CAR,
    VEHICLE_TYPE_MONSTERTRUCK,
    VEHICLE_TYPE_QUADBIKE,
    VEHICLE_TYPE_HELI,
    VEHICLE_TYPE_PLANE,
    VEHICLE_TYPE_BOAT,
    VEHICLE_TYPE_TRAIN,
    VEHICLE_TYPE_NOT_USED,
    VEHICLE_TYPE_FAKE_PLANE,
    VEHICLE_TYPE_BIKE,
    VEHICLE_TYPE_BMX,
    VEHICLE_TYPE_TRAILER,
};

enum VehicleAtomicType
{
    VEHICLE_ATOMIC_NONE,
    VEHICLE_ATOMIC_OK,
    VEHICLE_ATOMIC_DAMAGED,
    VEHICLE_ATOMIC_MASK,
    VEHICLE_ATOMIC_LEFT,
    VEHICLE_ATOMIC_RIGHT = 8,
    VEHICLE_ATOMIC_FRONT = 16,
    VEHICLE_ATOMIC_REAR = 32,
    VEHICLE_ATOMIC_ALPHA = 64,
    VEHICLE_ATOMIC_FLAT = 128,
    VEHICLE_ATOMIC_REARDOOR = 256,
    VEHICLE_ATOMIC_FRONTDOOR = 512,
    VEHICLE_ATOMIC_DONTCULL = 1024,
    VEHICLE_ATOMIC_UPGRADE = 2048,
    VEHICLE_ATOMIC_DONTRENDERALPHA = 4096,
    VEHICLE_ATOMIC_UNIQUE_MATERIALS = 8192,
    VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD = 8192,
    VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES = 16384,
    VEHICLE_ATOMIC_TOP = 32768,
};

enum VehiclePartPosn
{
    VEHICLE_HEADLIGHTS_POSN,
    VEHICLE_TAILLIGHTS_POSN,
    VEHICLE_HEADLIGHTS2_POSN,
    VEHICLE_TAILLIGHTS2_POSN,
    VEHICLE_FRONTSEAT_POSN,
    VEHICLE_BACKSEAT_POSN,
    VEHICLE_EXHAUST_POSN,
    VEHICLE_ENGINE_POSN,
    VEHICLE_PETROLCAP_POSN,
    VEHICLE_HOOKUP_POSN,
    VEHICLE_PEDARM_POSN,
    VEHICLE_MISC_C_POSN,
    VEHICLE_MISC_D_POSN,
    VEHICLE_MISC_A_POSN,
    VEHICLE_MISC_B_POSN,
    VEHICLE_MAX_POSNS,
    TRAIN_FRONT_POS = 9,
    TRAIN_MID_POS,
    TRAIN_REAR_POS,
    TRAIN_MAX_POSNS,
    PLANE_AILERON_POSN = 9,
    PLANE_ELEVATOR_POSN,
    PLANE_RUDDER_POSN,
    PLANE_WINGTIP_POSN,
    PLANE_MAX_POSNS,
    FAKE_PLANE_TAILLIGHT_POSN = 0,
    FAKE_PLANE_LEFTLIGHT_POSN,
    FAKE_PLANE_RIGHTLIGHT_POSN,
    BOAT_FRONTSEAT_POSN = 0,
    BOAT_MAX_POSNS,
    BIKE_BARGRIP_POSN = 10,
    BIKE_MISC_A_POSN,
    BIKE_MISC_B_POSN,
    BIKE_MAX_POSNS,
};

// CVehicleModelInfo::m_flags' bits (GetFlag/SetFlag)
enum
{
    VEHICLE_MODINFO_FLAGS_STREAM_OUT_QUICKLY,  // streamed out again soon after a car of it is created
};

// CVehicleModelInfo::m_compRules: two rules, one per 16 bits, each with up to three extras' numbers in its low
// nibbles (15: none) and its kind in the top nibble (0: no rule). Names ours, not the original's (unconfirmed);
// defines, as VehicleModelInfo.cpp's DWARF has no enum for them
#define COMPRULE_ONE_OF 1  // one of the listed extras
#define COMPRULE_ONE_OF_IF_RAIN 2  // the same, only while it rains (IsValidCompRule)
#define COMPRULE_ONE_OF_OR_NONE 3  // one of the listed extras or none
#define COMPRULE_ANY 4  // any of the first five extras

enum VehicleUpgradePosn
{
    VEH_UPGRADE_BONNET,
    VEH_UPGRADE_BONNET_LEFT,
    VEH_UPGRADE_BONNET_RIGHT,
    VEH_UPGRADE_BONNET_DAMAGED,
    VEH_UPGRADE_BONNET_LEFT_DAMAGED,
    VEH_UPGRADE_BONNET_RIGHT_DAMAGED,
    VEH_UPGRADE_SPOILER,
    VEH_UPGRADE_SPOILER_DAMAGED,
    VEH_UPGRADE_WING_LEFT,
    VEH_UPGRADE_WING_RIGHT,
    VEH_UPGRADE_FRONTBULLBAR,
    VEH_UPGRADE_BACKBULLBAR,
    VEH_UPGRADE_FRONTLIGHTS,
    VEH_UPGRADE_FRONTLIGHTS_DAMAGED,
    VEH_UPGRADE_ROOF,
    VEH_UPGRADE_NITRO,
    VEH_UPGRADE_HYDRAULICS,
    VEH_UPGRADE_STEREO,
    VEH_UPGRADE_MAX,
};

struct VehicleDesc
{
    RwObjectNameIdAssocation *pAssocArray;
};

struct UpgradePosnDesc
{
    CVector posn;
    CQuaternion quat;
    int32 parentCompId;
};

class CVehicleModelInfo : public CClumpModelInfo
{
    RpMaterial *pCustomPlateMaterial;
    char tabCustomPlateText[9];
    uint8 nCarplateDesign;
    char m_gameName[8];
    VehicleType m_vehicleType;

public:
    float m_wheelScale;
    float m_wheelScaleRear;
    int16 m_wheelId;
    int16 m_handlingId;
    int8 m_numDoors;
    int8 m_inList;
    int8 m_flags;
    int8 m_wheelUpgradeClass;
    int8 m_NumTimesUsed;
    int16 m_freq;
    uint32 m_compRules;
    float m_steerAngle;
public:
    class CVehicleStructure
    {
    public:
        CVector m_positions[15];
        UpgradePosnDesc m_upgrades[18];
        RpAtomic *m_pXtraAtomic[6];
        RpAtomic *m_pXtraAtomicLOD[6];
        int8 m_numXtraAtomics;
        uint32 m_nFlagDamageModelsAvailable;
        static CPool<CVehicleModelInfo::CVehicleStructure, CVehicleModelInfo::CVehicleStructure> *m_pInfoPool;
        CVehicleStructure();
        ~CVehicleStructure();
        static void *operator new(size_t nSize) { return m_pInfoPool->New(); }
        static void operator delete(void *pVoid) { m_pInfoPool->Delete((CVehicleModelInfo::CVehicleStructure *)pVoid); }
    };
private:
    CVehicleModelInfo::CVehicleStructure *m_pStructure;
    RpMaterial *m_firstColour[49];
    RpMaterial *m_secondColour[33];
    RpMaterial *m_thirdColour[17];
    RpMaterial *m_fourthColour[17];
    RpMaterial *m_aDirtMaterials[64];
    uint8 m_possibleColours[4][8];
    uint8 m_numPossibleColours;
    uint8 m_lastColUsed;
    uint8 m_lastCol[4];
    int16 m_upgradeModels[18];
    const char *m_remaps[4];
    u_native m_animFileIndex;
    static RwTexture *ms_pEnvironmentMaps[1];
    static VehicleDesc ms_vehicleDescs[];
    // private in the DWARF, yet CWidgetListShop::Draw, CMenuSystem's grid menus and CGarage::Update read it directly
    // (no GetVehicleColour inline there); the DWARF has no friend entries, so how the original allowed it is
    // unconfirmed
    friend class CWidgetListShop;
    friend class CMenuSystem;
    friend class CGarage;
    static RwRGBA ms_vehicleColourTable[128];
    static RwTexture *ms_pLightsTexture;
    static RwTexture *ms_pLightsOnTexture;
    static int16 ms_numWheelUpgrades[4];
    static int16 ms_upgradeWheels[4][15];
    static uint8 ms_currentCol[4];
    static RwTexture *ms_pRemapTexture;
    static int8 ms_compsUsed[2];
    static int8 ms_compsToUse[2];
    static bool ms_lightsOn[4];
public:
    class CLinkedUpgradeList
    {
    public:
        int16 m_model1[30];
        int16 m_model2[30];
        int32 m_number;
        CLinkedUpgradeList() { m_number = 0; }
        void AddUpgradeLink(int16 m1, int16 m2);
        int16 FindOtherUpgrade(int16 modelId) const;
    };
private:
    // private in the DWARF, yet CStreaming's upgrade functions read it directly (a friend, unconfirmed as above)
    friend class CStreaming;
    friend class CVehicle;
    friend class CRunningScript;  // script9.cpp's 1771 reads it directly (no accessor in the DWARF)
    static CVehicleModelInfo::CLinkedUpgradeList ms_linkedUpgrades;
public:
    CVehicleModelInfo();
    static void SetupCommonData();
    static void ShutdownLightTexture();
    virtual void Init()  // vtable 7
    {
        CClumpModelInfo::Init();
        m_vehicleType = VEHICLE_TYPE_NONE;
        m_wheelId = -1;
        m_steerAngle = 999.99f;
    }
    virtual uint8 GetModelType() { return MI_TYPE_VEHICLE; }  // vtable 5
    virtual void SetClump(RpClump *pClump);  // vtable 17
    virtual void DeleteRwObject();  // vtable 9
    virtual RwObject *CreateInstance();  // vtable 11
    void SetGameName(const char *pName) { strncpy(m_gameName, pName, 8); }
    const char *GetGameName() { return m_gameName; }
    virtual void SetAnimFile(const char *pName);  // vtable 13
    virtual void ConvertAnimFileIndex();  // vtable 14
    virtual u_native GetAnimFileIndex() { return m_animFileIndex; }  // vtable 15
    void SetVehicleClass(VehicleType type) { m_vehicleType = type; }
    VehicleType GetVehicleClass() { return m_vehicleType; }
    void SetWheels(int32 id, float scale, float scaleRear)
    {
        m_wheelId = id;
        m_wheelScale = scale;
        m_wheelScaleRear = scaleRear;
    }
    void GetWheelPosn(int32 num, CVector &posn, bool bSkipTransforms);
    float GetWheelScale(bool bFrontWheel) { return bFrontWheel ? m_wheelScale : m_wheelScaleRear; }
    int32 GetWheelModelId() { return m_wheelId; }
    bool GetOriginalCompPosition(CVector &posn, int32 nId);
    void SetBikeVars(int32 nAngle, float scale, float scaleRear)
    {
        m_steerAngle = nAngle;
        m_wheelScale = scale;
        m_wheelScaleRear = scaleRear;
    }
    float GetSteerAngle() { return m_steerAngle; }
    int32 GetNumberOfDoors() { return m_numDoors; }
    void SetNumberOfDoors(const int32 numDoors) { m_numDoors = numDoors; }
    const CVector &GetPosnOnVehicle(VehiclePartPosn posn) { return m_pStructure->m_positions[posn]; }
    const CVector &GetFrontSeatPosn()
    {
        // a boat's front seat is in its first position slot. An if with two returns, on one line in the original: its
        // copies' rows are at column 41, where `{ if(m_vehicleType` puts the member (a `return` would put it at 45;
        // GetBackSeatPosn's `{ return m_pStructure` on the next line is at 44), as the PC 1.0 build has it (#2424)
        if (m_vehicleType == VEHICLE_TYPE_BOAT)
            return m_pStructure->m_positions[VEHICLE_HEADLIGHTS_POSN];
        return m_pStructure->m_positions[VEHICLE_FRONTSEAT_POSN];
    }
    // reads the slot itself: its copies record no GetPosnOnVehicle (GetMaximumNumberOfPassengersFromNumberOfDoors)
    const CVector &GetBackSeatPosn() { return m_pStructure->m_positions[VEHICLE_BACKSEAT_POSN]; }
    void SetHandlingId(int32 id) { m_handlingId = id; }
    int32 GetHandlingId() { return m_handlingId; }
    void SetVehicleList(int32 id) { m_inList = id; }
    int32 GetVehicleList() { return m_inList; }
    void SetVehicleFreq(int32 freq) { m_freq = freq; }
    int32 GetVehicleFreq() { return m_freq; }
    void SetFlags(int32 flags) { m_flags = flags; }
    void SetFlag(int32);
    void ClearFlag(int32);
    bool GetFlag(int32 flag) { return (m_flags & (1 << flag)) ? true : false; }
    void SetComponentRulesMask(uint32 rules) { m_compRules = rules; }
    int32 ChooseComponent();
    int32 ChooseSecondComponent();
    static int32 GetMaximumNumberOfPassengersFromNumberOfDoors(int32 model_index);
    bool IsCompDamageModelAvailable(uint32 nCompIndex)
    {
        return m_pStructure->m_nFlagDamageModelsAvailable & (1 << nCompIndex);
    }
    static void LoadVehicleColours();
    static void DeleteVehicleColourTextures();
    static RwRGBA &GetVehicleColour(int32 col) { return ms_vehicleColourTable[col]; }
    void FindEditableMaterialList();
    void SetVehicleColour(uint8 col1, uint8 col2, uint8 col3, uint8 col4);
    uint8 GetNumPossibleColours() { return m_numPossibleColours; }
    void ChooseVehicleColour(uint8 &col1, uint8 &col2, uint8 &col3, uint8 &col4, int32 inc);
    void AvoidSameVehicleColour(UInt8 *, UInt8 *, UInt8 *, UInt8 *);
    static void UpdateVehicleColour(RpClump *, CVehicleModelInfo *);
    void DisableEnvMap();
    void SetEnvMapCoeff(float coeff);
    RpMaterial *GetDirtMaterial(UInt32 idx) { return m_aDirtMaterials[idx]; }
    int32 GetNumRemaps();
    void AddRemap(const char *textureName);
    const char *GetRemapTxdIndex(int16 index) { return m_remaps[index]; }
    static void SetRemapTexture(RwTexture *pRemap) { ms_pRemapTexture = pRemap; }
    static void LoadEnvironmentMaps();
    void SetRenderPipelines();
    void SetCarCustomPlate();
    static void ShutdownEnvironmentMaps();
    static RpAtomic *SetRenderPipelinesCB(RpAtomic *pAtomic, void *pData);
    static void SetComponentsToUse(int8 comp1, int8 comp2)
    {
        ms_compsToUse[0] = comp1;
        ms_compsToUse[1] = comp2;
    }
    static void GetComponentsUsed(int8 &comp1, int8 &comp2)
    {
        comp1 = ms_compsUsed[0];
        comp2 = ms_compsUsed[1];
    }
    bool IsUpgradeAvailable(VehicleUpgradePosn upgrade);
    UpgradePosnDesc &GetUpgradeDescriptor(VehicleUpgradePosn upgrade) { return m_pStructure->m_upgrades[upgrade]; }
    int32 GetVehicleUpgrade(int32 index) { return m_upgradeModels[index]; }
    void SetVehicleUpgrade(int32 index, int32 modelId) { m_upgradeModels[index] = modelId; }
    static void LoadVehicleUpgrades();
    static const CVehicleModelInfo::CLinkedUpgradeList &GetLinkedUpgradeList();
    static void AddWheelUpgrade(int32 wheelClass, int32 model);
    static int32 GetNumWheelUpgrades(int32 wheelClass);
    static int32 GetWheelUpgrade(int32 wheelClass, int32 index);
    void SetWheelUpgradeClass(int8 wheelClass) { m_wheelUpgradeClass = wheelClass; }
    int32 GetWheelUpgradeClass() { return m_wheelUpgradeClass; }
    static RwObject *SetAtomicFlagCB(RwObject *pObj, void *pData);
    static RwObject *ClearAtomicFlagCB(RwObject *pObj, void *pData);
    static RpAtomic *HideAllComponentsAtomicCB(RpAtomic *pAtomic, void *pData);
    static void UseCommonVehicleTexDicationary();
    static void StopUsingCommonVehicleTexDicationary();
    static void SetupLightFlags(CVehicle *pVehicle);
    void SetCustomCarPlateText(char *pText);
    char *GetCustomCarPlateText();
    void SetCustomCarPlateDesign(uint8 carplateDesign) { nCarplateDesign = carplateDesign; }
    uint8 GetCustomCarPlateDesign() { return nCarplateDesign; }
    bool8 CustomCarPlatingAvailable() { return pCustomPlateMaterial != NULL; }
    RpMaterial *GetCustomPlateMaterial() { return pCustomPlateMaterial; }
    Int32 GetNumTimesUsed() { return m_NumTimesUsed; }
    void ResetNumTimesUsed() { m_NumTimesUsed = 0; }
    void IncreaseNumTimesUsed()
    {
        // CCarCtrl::GenerateOneRandomCar's inlined copy: n <= 118 ? n + 1 : 120
        m_NumTimesUsed = MIN(m_NumTimesUsed + 1, 120);
    }
    static RpMaterial *HasAlphaMaterialCB(RpMaterial *pMaterial, void *pData);
    static void SetEditableMaterials(RpClump *pClump);
    static RpAtomic *SetEditableMaterialsCB(RpAtomic *pAtomic, void *pData);
private:
    void SetAtomicRenderCallbacks();
    void SetVehicleComponentFlags(RwFrame *pFrame, uint32 flags);
    void SetVehicleComponentFlags();
    void PreprocessHierarchy();
    void ReduceMaterialsInVehicle();
    static void ResetEditableMaterials(RpClump *pClump);
    static RwFrame *CollapseFramesCB(RwFrame *pFrame, void *pData);
    static RwObject *MoveObjectsCB(RwObject *pObj, void *pData);
    static RpAtomic *SetAtomicRendererCB(RpAtomic *pAtomic, void *pData);
    static RpAtomic *SetAtomicRendererCB_RealHeli(RpAtomic *pAtomic, void *pData);
    static RpAtomic *SetAtomicRendererCB_Heli(RpAtomic *pAtomic, void *pData);
    static RpAtomic *SetAtomicRendererCB_Boat(RpAtomic *pAtomic, void *pData);
    static RpAtomic *SetAtomicRendererCB_Train(RpAtomic *pAtomic, void *pData);
    static RpAtomic *SetAtomicRendererCB_BigVehicle(RpAtomic *pAtomic, void *pData);
    static RpAtomic *HideDamagedAtomicCB(RpAtomic *pAtomic, void *pData);
    static RpAtomic *GetEditableMaterialListCB(RpAtomic *pAtomic, void *pData);
    static RpMaterial *SetEditableMaterialsCB(RpMaterial *pMat, void *pData);
    static RpMaterial *GetEditableMaterialListCB(RpMaterial *pMaterial, void *pData);
    static RpMaterial *SetEnvironmentMapCB(RpMaterial *pMaterial, void *pData);
    static RpAtomic *SetEnvironmentMapAtomicCB(RpAtomic *pAtomic, void *pData);
    static RpMaterial *GetMatFXEffectMaterialCB(RpMaterial *pMaterial, void *pData);
    static RpAtomic *SetEnvMapCoeffAtomicCB(RpAtomic *pAtomic, void *pData);
    static RpMaterial *SetEnvMapCoeffCB(RpMaterial *pMaterial, void *pData);
    static RwTexture *FindTextureCB(const char *pTexname);

    // ms_lightsOn's indices, from the DWARF: an anonymous enum in the original's CVehicleModelInfo
    // (VehicleModelInfo.h:274)
    enum
    {
        FRONT_LEFT_LIGHT,
        FRONT_RIGHT_LIGHT,
        REAR_LEFT_LIGHT,
        REAR_RIGHT_LIGHT,
    };
};

typedef struct
{
    CVehicleModelInfo *pModelInfo;
    int32 numMat1;
    int32 numMat2;
    int32 numMat3;
    int32 numMat4;
    int32 numDirt;
} VehicleColourCBData;
