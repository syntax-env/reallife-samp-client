#pragma once

#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../../RWMBR/SDK/world/bamateri.h"
#include "MBR/CustomBuildingDNPipeline.h"

class CCustomBuildingRenderer
{
public:
    CCustomBuildingRenderer();
    ~CCustomBuildingRenderer();
    static RwBool Initialise();
    static RwBool PluginAttach();
    static void Shutdown();
    static void Update();
    static RpAtomic *AtomicSetup(RpAtomic *pAtomic);
    static RpClump *ClumpSetup(RpClump *);
    static RpMaterial *MaterialSetup(RpMaterial *);
    static RpMaterial *MaterialSetupDN(RpMaterial *);
    static RwRGBA *SetupDNVertColourTab(RpGeometry *);
    static RwBool IsCBPCPipelineAttached(RpAtomic *pAtomic);
    static void SetDayNightBalanceParam(float b) { CCustomBuildingDNPipeline::SetDNBalanceParam(b); }
    // the body is from its users (CSkidmarks::Render)
    static float GetDayNightBalanceParam() { return CCustomBuildingDNPipeline::GetDNBalanceParam(); }
private:
    static void UpdateDayNightBalanceParam();
    static void UpdateAmbientColor();
};

inline float cbrGetDayNightBalanceParam()
{
    return CCustomBuildingRenderer::GetDayNightBalanceParam();
}

inline void cbrSetDayNightBalanceParam(float b)
{
    CCustomBuildingRenderer::SetDayNightBalanceParam(b);
}
