#include "AtomicModelInfo.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"
#include "VehicleModelInfo.h"
#include "../Renderer/HierarchyIds.h"
#include "../Animation/AnimManager.h"
#include "../Control/tag.h"
#include "../Core/KeyGen.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/2DEffect.h"
#include <string.h>

bool CDamageAtomicModelInfo::m_bCreateDamagedVersion;

void CAtomicModelInfo::SetAtomic(RpAtomic *pAtomic)
{
    RpGeometry *pGeom;

    if (m_pRwObject)
    {
        pGeom = RpAtomicGetGeometry((RpAtomic *)m_pRwObject);

        m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
    }

    m_pRwObject = (RwObject *)pAtomic;

    pGeom = RpAtomicGetGeometry(pAtomic);

    m_num2dEffects += RpGeometryGetNum2dEffects(pGeom);

    AddTexDictionaryRef();
    if (GetAnimFileIndex() != -1)
        CAnimManager::AddAnimBlockRef(GetAnimFileIndex());

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(pAtomic, NULL);
    }

    if (!GetIsUpgrade() && GetIsTag())
        CTagManager::SetupAtomic(pAtomic);

    SetHasBeenPreRendered(true);
}

void CAtomicModelInfo::Init()
{
    CBaseModelInfo::Init();
}

void CAtomicModelInfo::DeleteRwObject()
{
    if (m_pRwObject)
    {
        RpGeometry *pGeom = RpAtomicGetGeometry((RpAtomic *)m_pRwObject);

        m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);

        RwFrame *pFrame = RpAtomicGetFrame((RpAtomic *)m_pRwObject);
        RpAtomicDestroy((RpAtomic *)m_pRwObject);
        RwFrameDestroy(pFrame);
        m_pRwObject = NULL;

        RemoveTexDictionaryRef();
        if (GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRef(GetAnimFileIndex());
    }
}

RpAtomic *CAtomicModelInfo::GetAtomicFromDistance(float dist)
{
    if (IsVisibleFromDistance(dist))
        return (RpAtomic *)m_pRwObject;

    return NULL;
}

RwObject *CAtomicModelInfo::CreateInstance(RwMatrix *pMatrix)
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    RpAtomic *pAtomic = RpAtomicClone((RpAtomic *)m_pRwObject);
    RwFrame *pFrame = RwFrameCreate();
    *RwFrameGetMatrix(pFrame) = *pMatrix;
    RpAtomicSetFrame(pAtomic, pFrame);

    RemoveRef();

    return (RwObject *)pAtomic;
}

RwObject *CAtomicModelInfo::CreateInstance()
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    RpAtomic *pAtomic = RpAtomicClone((RpAtomic *)m_pRwObject);
    RwFrame *pFrame = RwFrameCreate();
    RpAtomicSetFrame(pAtomic, pFrame);

    RemoveRef();

    return (RwObject *)pAtomic;
}

struct UpgradePrefix
{
    const char *pPrefix;
    int32 id;
};

void CAtomicModelInfo::SetupVehicleUpgradeFlags(const char *pName)
{
    static const UpgradePrefix pUpgradePrefixes[14] = {
        {"bnt_", VEH_UPGRADE_BONNET},        {"bntl_", VEH_UPGRADE_BONNET_LEFT},
        {"bntr_", VEH_UPGRADE_BONNET_RIGHT}, {"spl_", VEH_UPGRADE_SPOILER},
        {"wg_l_", VEH_UPGRADE_WING_LEFT},    {"wg_r_", VEH_UPGRADE_WING_RIGHT},
        {"fbb_", VEH_UPGRADE_FRONTBULLBAR},  {"bbb_", VEH_UPGRADE_BACKBULLBAR},
        {"lgt_", VEH_UPGRADE_FRONTLIGHTS},   {"rf_", VEH_UPGRADE_ROOF},
        {"nto_", VEH_UPGRADE_NITRO},         {"hydralics", VEH_UPGRADE_HYDRAULICS},
        {"stereo", VEH_UPGRADE_STEREO},      {NULL, 0},
    };
    static const UpgradePrefix pReplacementPrefixes[9] = {
        {"chss_", CAR_CHASSIS},   {"wheel_", CAR_WHEEL_RF}, {"exh_", CAR_EXHAUST},
        {"fbmp_", CAR_BUMPFRONT}, {"rbmp_", CAR_BUMPREAR},  {"misc_a_", CAR_MISC_A},
        {"misc_b_", CAR_MISC_B},  {"misc_c_", CAR_MISC_C},  {NULL, 0},
    };

    if (GetIsUpgrade())
        return;

    m_flags &= 0xff;

    int32 i;
    for (i = 0; pUpgradePrefixes[i].pPrefix != NULL; i++)
    {
        if (!strncmp(pUpgradePrefixes[i].pPrefix, pName, strlen(pUpgradePrefixes[i].pPrefix)))
        {
            m_flags |= MI_IS_UPGRADE | (pUpgradePrefixes[i].id << MI_UPGRADE_ID_SHIFT);
            return;
        }
    }

    for (i = 0; pReplacementPrefixes[i].pPrefix != NULL; i++)
    {
        if (!strncmp(pReplacementPrefixes[i].pPrefix, pName, strlen(pReplacementPrefixes[i].pPrefix)))
        {
            m_flags |= MI_IS_UPGRADE | MI_REPLACEMENT_UPGRADE | (pReplacementPrefixes[i].id << MI_UPGRADE_ID_SHIFT);
            return;
        }
    }
}

CTimeInfo *CTimeInfo::FindOtherTimeModel(const char *pName)
{
    char otherName[24];
    bool isNightTimeObj = false;  // unused
    char *pIdentifier;
    int32 i;
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo = NULL;

    strcpy(otherName, pName);

    if ((pIdentifier = strstr(otherName, "_nt")) != NULL)
    {
        strcpy(pIdentifier, "_dy");
    }
    else if ((pIdentifier = strstr(otherName, "_dy")) != NULL)
    {
        strcpy(pIdentifier, "_nt");
    }
    else
    {
        return NULL;
    }

    uint32 key = CKeyGen::GetUppercaseKey(otherName);

    for (i = 0; i < NUM_MODEL_INFOS; i++)
    {
        pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo)
        {
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo)
            {
                if (pModelInfo->GetHashKey() == key)
                    break;
            }
        }
    }

    if (i == NUM_MODEL_INFOS)
        return NULL;

    m_otherModel = i;
    return pTimeInfo;
}

void CDamageAtomicModelInfo::Init()
{
    CAtomicModelInfo::Init();
    m_pDamageAtomic = NULL;
}

void CDamageAtomicModelInfo::SetDamagedAtomic(RpAtomic *pAtomic)
{
    m_pDamageAtomic = pAtomic;

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::SetCustomFXAtomicRenderPipelinesVMICB(pAtomic, NULL);
    }
}

RwObject *CDamageAtomicModelInfo::CreateInstance(RwMatrix *pMatrix)
{
    if (m_bCreateDamagedVersion)
    {
        if (m_pDamageAtomic == NULL)
            return NULL;

        RpAtomic *pAtomic = RpAtomicClone(m_pDamageAtomic);
        RwFrame *pFrame = RwFrameCreate();
        *RwFrameGetMatrix(pFrame) = *pMatrix;
        RpAtomicSetFrame(pAtomic, pFrame);
        return (RwObject *)pAtomic;
    }

    return CAtomicModelInfo::CreateInstance(pMatrix);
}

RwObject *CDamageAtomicModelInfo::CreateInstance()
{
    if (m_bCreateDamagedVersion)
    {
        if (m_pDamageAtomic == NULL)
            return NULL;

        RpAtomic *pAtomic = RpAtomicClone(m_pDamageAtomic);
        RwFrame *pFrame = RwFrameCreate();
        RpAtomicSetFrame(pAtomic, pFrame);
        return (RwObject *)pAtomic;
    }

    return CAtomicModelInfo::CreateInstance();
}

void CDamageAtomicModelInfo::DeleteRwObject()
{
    if (m_pDamageAtomic)
    {
        RwFrame *pFrame = RpAtomicGetFrame(m_pDamageAtomic);
        RpAtomicDestroy(m_pDamageAtomic);
        RwFrameDestroy(pFrame);
        m_pDamageAtomic = NULL;
    }

    CAtomicModelInfo::DeleteRwObject();
}
