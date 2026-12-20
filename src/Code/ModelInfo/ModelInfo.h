#pragma once

#include "../Core/dma.h"
#include "../Templates/Store.h"

class C2dEffect;
class CAtomicModelInfo;
class CBaseModelInfo;
class CBoundingBox;
class CClumpModelInfo;
class CColModel;
class CDamageAtomicModelInfo;
class CLodAtomicModelInfo;
class CLodTimeModelInfo;
class CModelInfoAccelerator;
class CPedModelInfo;
class CTimeModelInfo;
class CVehicleModelInfo;
class CWeaponModelInfo;

// The models CModelInfo::Initialise adds itself, with the generic textures and the temporary collision models
// (CTempColModels) of the vehicle parts and body parts they stand for. Names ours, not the original's (unconfirmed);
// defines, as ModelInfo.cpp's DWARF has no enum for them
#define MODELID_CAR_DOOR 374
#define MODELID_CAR_BUMPER 375
#define MODELID_CAR_PANEL 376
#define MODELID_CAR_BONNET 377
#define MODELID_CAR_BOOT 378
#define MODELID_CAR_WHEEL 379
#define MODELID_BODYPART_1 380
#define MODELID_BODYPART_2 381

// name ours, not the original's (unconfirmed); a define, as no unit that uses it has an enum for it in its DWARF
#define NUM_MODEL_INFOS 20000

// the model info stores' sizes (CModelInfo's CStores); names ours, not the original's (unconfirmed)
#ifdef SAMP_BUILD
#define NUM_ATOMIC_MODEL_INFOS 20000
#define NUM_DAMAGE_ATOMIC_MODEL_INFOS 256
#define NUM_TIME_MODEL_INFOS 300
#define NUM_WEAPON_MODEL_INFOS 128
#define NUM_CLUMP_MODEL_INFOS 256
#define NUM_VEHICLE_MODEL_INFOS 300
#define NUM_PED_MODEL_INFOS 512
#define NUM_2DEFFECTS 256
#else
#define NUM_ATOMIC_MODEL_INFOS 14000
#define NUM_DAMAGE_ATOMIC_MODEL_INFOS 70
#define NUM_TIME_MODEL_INFOS 169
#define NUM_WEAPON_MODEL_INFOS 51
#define NUM_CLUMP_MODEL_INFOS 92
#define NUM_VEHICLE_MODEL_INFOS 212
#define NUM_PED_MODEL_INFOS 278
#define NUM_2DEFFECTS 100
#endif

class CModelInfo
{
private:
    static CBaseModelInfo *ms_modelInfoPtrs[NUM_MODEL_INFOS];
    static int32 ms_lastPositionSearched;
public:
    static void Initialise();
    static void ReInit2dEffects();
    static void ShutDown();
    static CBaseModelInfo *GetModelInfo(int32 index) { return ms_modelInfoPtrs[index]; }
    static CBaseModelInfo *GetModelInfoUInt16(const char *pName, UInt16 *pIndex);
    static CBaseModelInfo *GetModelInfo(const char *pName, int32 *pIndex);
    static CBaseModelInfo *GetModelInfo(const char *pName, int32 start, int32 end);
    static CBaseModelInfo *GetModelInfoFromHashKey(uint32 key, int32 *pIndex);
    static CBaseModelInfo *GetModelInfoFast(CModelInfoAccelerator *pAccel, const char *pName, int32 *pIndex);
    static void ResetModelInfoSearch() { ms_lastPositionSearched = 0; }
    static CAtomicModelInfo *AddAtomicModel(int32 index);
    static CDamageAtomicModelInfo *AddDamageAtomicModel(int32 index);
    static CLodAtomicModelInfo *AddLodAtomicModel(int32 index);
    static CTimeModelInfo *AddTimeModel(int32 index);
    static CLodTimeModelInfo *AddLodTimeModel(int32 index);
    static CWeaponModelInfo *AddWeaponModel(int32 index);
    static CClumpModelInfo *AddClumpModel(int32 index);
    static CVehicleModelInfo *AddVehicleModel(int32 index);
    static CPedModelInfo *AddPedModel(int32 index);
    static void PrintModelInfoStoreUsage();
    static void ConstructMloClumps();
    static CStore<C2dEffect, NUM_2DEFFECTS> &Get2dEffectStore();
    static CColModel &GetColModel(int32 i);  // defined after the class: needs CBaseModelInfo
    static CBoundingBox &GetBoundingBox(int32 i);  // defined after the class: needs CBaseModelInfo
    static Bool8 IsCarModel(int32 index);
    static Bool8 IsHeliModel(int32 index);
    static Bool8 IsPlaneModel(int32 index);
    static Bool8 IsBoatModel(int32 index);
    static Bool8 IsTrainModel(int32 index);
    static Bool8 IsBikeModel(int32 index);
    static Bool8 IsFakePlaneModel(int32 index);
    static Bool8 IsMonsterTruckModel(int32 index);
    static Bool8 IsQuadBikeModel(int32 index);
    static Bool8 IsBmxModel(int32 index);
    static Bool8 IsTrailerModel(int32 index);
    static int32 IsVehicleModelType(int32 index);
private:
    static void SetModelInfo(int32 index, CBaseModelInfo *pModelInfo) { ms_modelInfoPtrs[index] = pModelInfo; }
    static void RemoveModelInfo(int32);
};

#include "BaseModelInfo.h"

inline CColModel &CModelInfo::GetColModel(int32 i)
{
    return GetModelInfo(i)->GetColModel();
}

inline CBoundingBox &CModelInfo::GetBoundingBox(int32 i)
{
    return GetModelInfo(i)->GetBoundingBox();
}
