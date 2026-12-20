#include "CustomBuildingRenderer.h"
#include "MBR/CustomBuildingPipeline.h"
#include "../../RWMBR/SDK/src/pipe/p2/p2stdcls.h"
#include "../Core/Clock.h"

// defined in PipelinePlugin.cpp
const uint32 GetPipelineID(RpAtomic *pAtomic);

CCustomBuildingRenderer::CCustomBuildingRenderer()
{
}

CCustomBuildingRenderer::~CCustomBuildingRenderer()
{
}

RwBool CCustomBuildingRenderer::Initialise()
{
    if (!CCustomBuildingPipeline::CreatePipe())
        return FALSE;

    if (!CCustomBuildingDNPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

void CCustomBuildingRenderer::Shutdown()
{
    CCustomBuildingPipeline::DestroyPipe();
    CCustomBuildingDNPipeline::DestroyPipe();
}

RwBool CCustomBuildingRenderer::PluginAttach()
{
    if (!CCustomBuildingDNPipeline::ExtraVertColourPluginAttach())
        return FALSE;

    return TRUE;
}

RpAtomic *CCustomBuildingRenderer::AtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    // geometry with night colours as well as day ones goes through the day and night pipeline
    // (the pipeline's rxGEOMETRY_* names for RpGeometry's flags: this unit's DWARF has RxGeometryFlag, not RpGeometryFlag)
    if ((RpGeometryGetFlags(pGeom) & (rxGEOMETRY_PRELIT2 | rxGEOMETRY_PRELIT)) ==
            (rxGEOMETRY_PRELIT2 | rxGEOMETRY_PRELIT) ||
        (CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) && pGeom->preLitLum))
        return CCustomBuildingDNPipeline::CustomPipeAtomicSetup(pAtomic);

    return CCustomBuildingPipeline::CustomPipeAtomicSetup(pAtomic);
}

RwBool CCustomBuildingRenderer::IsCBPCPipelineAttached(RpAtomic *pAtomic)
{
    const uint32 pipelineID = GetPipelineID(pAtomic);
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    if (pipelineID == CUSTOM_BUILDING_DN_PIPE_ID || pipelineID == CUSTOM_BUILDING_PIPE_ID)
        return TRUE;

    if ((RpGeometryGetFlags(pGeom) & (rxGEOMETRY_PRELIT2 | rxGEOMETRY_PRELIT)) ==
            (rxGEOMETRY_PRELIT2 | rxGEOMETRY_PRELIT) ||
        (CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) && pGeom->preLitLum))
        return TRUE;

    return FALSE;
}

void CCustomBuildingRenderer::UpdateDayNightBalanceParam()
{
    float fBDN = 0.0f;
    const float minutes = CClock::GetMinutesSinceMidnight();

    // 1 is night and 0 day: night until 6:00, fading to day by 7:00, day until 20:00, fading to night by 21:00
    if (minutes < 360.0f)
        fBDN = 1.0f;
    else if (minutes < 420.0f)
        fBDN = (420.0f - minutes) / 60.0f;
    else if (minutes < 1200.0f)
        fBDN = 0.0f;
    else if (minutes < 1260.0f)
        fBDN = 1.0f - (1260.0f - minutes) / 60.0f;
    else
        fBDN = 1.0f;

    SetDayNightBalanceParam(fBDN);
}

void CCustomBuildingRenderer::Update()
{
    UpdateDayNightBalanceParam();
}
