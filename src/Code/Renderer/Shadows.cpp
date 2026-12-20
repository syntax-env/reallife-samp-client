#include "Shadows.h"
#include "RealTimeShadow.h"
#include "color.h"
#include "specialfx.h"
#include "Sprite.h"
#include "pointlights.h"
#include "weather.h"
#include "../Animation/CutsceneMgr.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Core/Camera.h"
#include "../Core/Fire.h"
#include "../Core/Game.h"
#include "../Core/TimeCycle.h"
#include "../Core/player.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../RwStuff/TxdStore.h"
#include "../Vehicles/Bike.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../Core/ModelIds.h"

UInt32 Colours[8] = {0xffffffff, 0xff0000ff, 0x00ff00ff, 0x0000ffff, 0xffff00ff, 0xff00ffff, 0x00ffffff, 0x000000ff};

RwTexture *gpShadowCarTex;
RwTexture *gpShadowPedTex;
RwTexture *gpShadowHeliTex;
RwTexture *gpShadowBikeTex;
RwTexture *gpShadowBaronTex;
RwTexture *gpShadowExplosionTex;
RwTexture *gpShadowHeadLightsTex;
RwTexture *gpShadowHeadLightsTex2;
RwTexture *gpBloodPoolTex;
RwTexture *gpHandManTex;
RwTexture *gpCrackedGlassTex;
RwTexture *gpPostShadowTex;

UInt16 CShadows::ShadowsStoredToBeRendered;
CStoredShadow CShadows::asShadowsStored[MAX_STORED_SHADOWS];
CPolyBunch CShadows::aPolyBunches[MAX_POLY_BUNCHES];
CStaticShadow CShadows::aStaticShadows[MAX_STATIC_SHADOWS];
CPolyBunch *CShadows::pEmptyBunchList;
CPermanentShadow CShadows::aPermanentShadows[MAX_PERMANENT_SHADOWS];

static RwImVertexIndex ShadowIndexList[24];

// the original's name (its DWARF's file-scope constant); that it is what the fog render state is set from is ours
// (unconfirmed)
static const bool bUseFogForShadows = false;

void CShadows::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"), NULL);

    gpShadowCarTex = RwTextureRead("shad_car", NULL);
    gpShadowPedTex = RwTextureRead("shad_ped", NULL);
    gpShadowHeliTex = RwTextureRead("shad_heli", NULL);
    gpShadowBikeTex = RwTextureRead("shad_bike", NULL);
    gpShadowBaronTex = RwTextureRead("shad_rcbaron", NULL);
    gpShadowExplosionTex = RwTextureRead("shad_exp", NULL);
    gpShadowHeadLightsTex = RwTextureRead("headlight", NULL);
    gpShadowHeadLightsTex2 = RwTextureRead("headlight1", NULL);
    gpBloodPoolTex = RwTextureRead("bloodpool_64", NULL);
    gpHandManTex = RwTextureRead("handman", NULL);
    gpCrackedGlassTex = RwTextureRead("wincrack_32", NULL);
    gpPostShadowTex = RwTextureRead("lamp_shad_64", NULL);

    CTxdStore::PopCurrentTxd();

    ShadowIndexList[0] = 0;
    ShadowIndexList[1] = 2;
    ShadowIndexList[2] = 1;

    ShadowIndexList[3] = 0;
    ShadowIndexList[4] = 3;
    ShadowIndexList[5] = 2;

    ShadowIndexList[6] = 0;
    ShadowIndexList[7] = 4;
    ShadowIndexList[8] = 3;

    ShadowIndexList[9] = 0;
    ShadowIndexList[10] = 5;
    ShadowIndexList[11] = 4;

    ShadowIndexList[12] = 0;
    ShadowIndexList[13] = 6;
    ShadowIndexList[14] = 5;

    ShadowIndexList[15] = 0;
    ShadowIndexList[16] = 7;
    ShadowIndexList[17] = 6;

    ShadowIndexList[18] = 0;
    ShadowIndexList[19] = 8;
    ShadowIndexList[20] = 7;

    ShadowIndexList[21] = 0;
    ShadowIndexList[22] = 9;
    ShadowIndexList[23] = 8;

    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        aStaticShadows[C].ID = 0;
        aStaticShadows[C].pFirstBunch = NULL;
    }

    pEmptyBunchList = &aPolyBunches[0];
    for (int32 C = 0; C < MAX_POLY_BUNCHES - 1; C++)
        aPolyBunches[C].pNext = &aPolyBunches[C + 1];
    aPolyBunches[MAX_POLY_BUNCHES - 1].pNext = NULL;

    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}

void CShadows::Shutdown()
{
    RwTextureDestroy(gpShadowCarTex);
    RwTextureDestroy(gpShadowPedTex);
    RwTextureDestroy(gpShadowHeliTex);
    RwTextureDestroy(gpShadowBikeTex);
    RwTextureDestroy(gpShadowBaronTex);
    RwTextureDestroy(gpShadowExplosionTex);
    RwTextureDestroy(gpShadowHeadLightsTex);
    RwTextureDestroy(gpShadowHeadLightsTex2);
    RwTextureDestroy(gpBloodPoolTex);
    RwTextureDestroy(gpHandManTex);
    RwTextureDestroy(gpCrackedGlassTex);
    RwTextureDestroy(gpPostShadowTex);
}

void CShadows::AddPermanentShadow(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX, float ForwardY,
                                  float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                  float ShadowDepth, UInt32 Duration, float TextureScale)
{
    int32 C;
    for (C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type == SHAD_TYPE_NONE)
            break;
    }

    if (C >= MAX_PERMANENT_SHADOWS)
    {
        UInt32 TimeOldestFootStep = 0xffffffff;
        for (Int32 TestC = 0; TestC < MAX_PERMANENT_SHADOWS; TestC++)
        {
            if (aPermanentShadows[TestC].ForwardX * aPermanentShadows[TestC].ForwardX +
                        aPermanentShadows[TestC].ForwardY * aPermanentShadows[TestC].ForwardY <
                    0.25f &&
                aPermanentShadows[TestC].SideX * aPermanentShadows[TestC].SideX +
                        aPermanentShadows[TestC].SideY * aPermanentShadows[TestC].SideY <
                    0.25f &&
                aPermanentShadows[TestC].StartTime < TimeOldestFootStep)
            {
                C = TestC;
                TimeOldestFootStep = aPermanentShadows[TestC].StartTime;
            }
        }
    }

    if (C < MAX_PERMANENT_SHADOWS)
    {
        aPermanentShadows[C].Type = Type;
        aPermanentShadows[C].pTex = pTexture;
        aPermanentShadows[C].Coors = *pCoors;
        aPermanentShadows[C].ForwardX = ForwardX;
        aPermanentShadows[C].ForwardY = ForwardY;
        aPermanentShadows[C].SideX = SideX;
        aPermanentShadows[C].SideY = SideY;
        aPermanentShadows[C].Brightness = Brightness;
        aPermanentShadows[C].Red = Red;
        aPermanentShadows[C].Green = Green;
        aPermanentShadows[C].Blue = Blue;
        aPermanentShadows[C].ShadowDepth = ShadowDepth;
        aPermanentShadows[C].Duration = Duration;
        aPermanentShadows[C].TextureScale = TextureScale;
        aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
    }
}

bool CShadows::StoreStaticShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                 float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green,
                                 UInt8 Blue, float ShadowDepth, float TextureScale, float MaxDist, bool bFromTree,
                                 float Margin)
{
    Int16 ShadowNum = 0;
    float DistSqr, Dist, ShadowStrength;

    DistSqr = (pCoors->x - TheCamera.GetPosition().x) * (pCoors->x - TheCamera.GetPosition().x) +
              (pCoors->y - TheCamera.GetPosition().y) * (pCoors->y - TheCamera.GetPosition().y);

    if (DistSqr < MaxDist * MaxDist || MaxDist == 0.0f)
    {
        if (MaxDist != 0.0f)
        {
            Dist = CMaths::Sqrt(DistSqr);
            if (Dist >= MaxDist * 0.75f)
            {
                ShadowStrength = 1.0f - (Dist - MaxDist * 0.75f) * (4.0f / MaxDist);
                Brightness = Brightness * ShadowStrength;
                Red = Red * ShadowStrength;
                Green = Green * ShadowStrength;
                Blue = Blue * ShadowStrength;
            }
        }

        while (ShadowNum < MAX_STATIC_SHADOWS &&
               (aStaticShadows[ShadowNum].ID != ID || aStaticShadows[ShadowNum].pFirstBunch == NULL))
        {
            ShadowNum++;
        }

        if (ShadowNum < MAX_STATIC_SHADOWS)
        {
            if ((CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < Margin &&
                 CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < Margin) ||
                (CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < 0.05f &&
                 CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < 0.05f &&
                 CMaths::Abs(pCoors->z - aStaticShadows[ShadowNum].Coors.z) < 2.0f &&
                 aStaticShadows[ShadowNum].ForwardX == ForwardX && aStaticShadows[ShadowNum].ForwardY == ForwardY &&
                 aStaticShadows[ShadowNum].SideX == SideX && aStaticShadows[ShadowNum].SideY == SideY))
            {
                aStaticShadows[ShadowNum].UpdatedThisFrame = true;
                aStaticShadows[ShadowNum].Type = Type;
                aStaticShadows[ShadowNum].pTex = pTexture;
                aStaticShadows[ShadowNum].Brightness = Brightness;
                aStaticShadows[ShadowNum].Red = Red;
                aStaticShadows[ShadowNum].Green = Green;
                aStaticShadows[ShadowNum].Blue = Blue;
                aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
                aStaticShadows[ShadowNum].TextureScale = TextureScale;
                aStaticShadows[ShadowNum].bFromTree = bFromTree;
                aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
                return true;
            }
            aStaticShadows[ShadowNum].Free();
        }
        else
        {
            ShadowNum = 0;
            while (ShadowNum < MAX_STATIC_SHADOWS && aStaticShadows[ShadowNum].pFirstBunch)
            {
                ShadowNum++;
            }
            if (ShadowNum == MAX_STATIC_SHADOWS)
                return true;
        }

        {
            aStaticShadows[ShadowNum].ID = ID;
            aStaticShadows[ShadowNum].Type = Type;
            aStaticShadows[ShadowNum].pTex = pTexture;
            aStaticShadows[ShadowNum].Brightness = Brightness;
            aStaticShadows[ShadowNum].Red = Red;
            aStaticShadows[ShadowNum].Green = Green;
            aStaticShadows[ShadowNum].Blue = Blue;
            aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
            aStaticShadows[ShadowNum].TextureScale = TextureScale;
            aStaticShadows[ShadowNum].Coors = *pCoors;
            aStaticShadows[ShadowNum].ForwardX = ForwardX;
            aStaticShadows[ShadowNum].ForwardY = ForwardY;
            aStaticShadows[ShadowNum].SideX = SideX;
            aStaticShadows[ShadowNum].SideY = SideY;
            aStaticShadows[ShadowNum].UpdatedThisFrame = true;
            aStaticShadows[ShadowNum].bFromTree = bFromTree;
            aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
            GeneratePolysForStaticShadow(ShadowNum);
            if (aStaticShadows[ShadowNum].pFirstBunch == NULL)
                return false;
        }
    }
    return true;
}

void CShadows::StoreShadowToBeRendered(UInt8 Type, CVector *pCoors, float ForwardX, float ForwardY, float SideX,
                                       float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue)
{
    switch (Type)
    {
    // an empty case (lines 517-518 are free before case 1's on 519-521): SimplifyCFG drops it and moves the last case
    // (6) into its slot, which gives the original's literal pool order
    case 0:
        break;
    case 1:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, 15.0f, false, 1.0f, NULL, false);
        break;
    case 2:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, 15.0f, false, 1.0f, NULL, false);
        break;
    case 3:
        StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, pCoors, ForwardX, ForwardY, SideX, SideY,
                                Brightness, Red, Green, Blue, 15.0f, false, 1.0f, NULL, false);
        break;
    case 4:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowHeliTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, 15.0f, false, 1.0f, NULL, false);
        break;
    case 5:
        StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowHeadLightsTex, pCoors, ForwardX, ForwardY, SideX, SideY,
                                Brightness, Red, Green, Blue, 15.0f, false, 1.0f, NULL, false);
        break;
    case 6:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpBloodPoolTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, 15.0f, false, 1.0f, NULL, false);
        break;
    }
}

void CShadows::StoreShadowToBeRendered(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX, float ForwardY,
                                       float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                       float ShadowDepth, bool OnWater, float TextureScale,
                                       CRealTimeShadow *pRealTimeShadow, bool bIsPlayer)
{
    if (ShadowsStoredToBeRendered < MAX_STORED_SHADOWS)
    {
        CStoredShadow *pStoredShadow = &asShadowsStored[ShadowsStoredToBeRendered];
        pStoredShadow->Type = Type;
        pStoredShadow->pTex = pTexture;
        pStoredShadow->Coors = *pCoors;
        pStoredShadow->ForwardX = ForwardX;
        pStoredShadow->ForwardY = ForwardY;
        pStoredShadow->SideX = SideX;
        pStoredShadow->SideY = SideY;
        pStoredShadow->Brightness = Brightness;
        pStoredShadow->Red = Red;
        pStoredShadow->Green = Green;
        pStoredShadow->Blue = Blue;
        pStoredShadow->ShadowDepth = ShadowDepth;
        pStoredShadow->bIsPlayer = bIsPlayer;
        pStoredShadow->OnWater = OnWater;
        pStoredShadow->TextureScale = TextureScale;
        pStoredShadow->pRealTimeShadow = pRealTimeShadow;
        ShadowsStoredToBeRendered++;
    }
}

bool UseAdvancedShadows(Int32 Type)
{
    if (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH)
    {
        switch (Type)
        {
        case VEHICLE_TYPE_CAR:
        case VEHICLE_TYPE_MONSTERTRUCK:
        case VEHICLE_TYPE_BIKE:
        case VEHICLE_TYPE_BMX:
        case VEHICLE_TYPE_TRAILER:
            return true;
        }
    }
    return false;
}

// the model indices' names aren't in the headers
void CShadows::StoreShadowForVehicle(CVehicle *pVehicle, VEH_SHD_TYPE VehicleShadowType)
{
    RwTexture *pShadowTexture = gpShadowCarTex;

    if (CTimeCycle::GetShadowStrength())
    {
        float ShadowDepth;
        CVector ShadowPos = pVehicle->GetPosition();
        CVector CamPos = TheCamera.GetPosition();

        float DistSqr =
            (ShadowPos.x - CamPos.x) * (ShadowPos.x - CamPos.x) + (ShadowPos.y - CamPos.y) * (ShadowPos.y - CamPos.y);
        if (CCutsceneMgr::IsCutsceneRunning())
            DistSqr /= TheCamera.LODDistMultiplier * TheCamera.LODDistMultiplier * 4.0f;

        float fMAX_SHADOW_DISTANCE;
        bool bDrawShadow = false;
        switch (VehicleShadowType)
        {
        case VEHICLE_SHADOW_PLANE:
        case VEHICLE_SHADOW_RCBARON:
            fMAX_SHADOW_DISTANCE = MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 256.0f : 144.0f;
            break;
        case VEHICLE_SHADOW_HUGEPLANE:
            fMAX_SHADOW_DISTANCE = MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 512.0f : 288.0f;
            break;
        case VEHICLE_SHADOW_HELI:
            fMAX_SHADOW_DISTANCE = MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 256.0f : 144.0f;
            break;
        default:
            // the line table has the setting's test and the distance test on one line (a macro, perhaps), and no
            // location for fMAX_SHADOW_DISTANCE before the advanced shadows test: it's set after it
            if (DistSqr >= (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 32.0f : 18.0f) *
                               (MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 32.0f : 18.0f))
                return;
            if (UseAdvancedShadows(pVehicle->GetVehicleType()))
            {
                g_realTimeShadowMan.DoShadowThisFrame(pVehicle);
                return;
            }
            fMAX_SHADOW_DISTANCE = MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 32.0f : 18.0f;
            bDrawShadow = true;
            break;
        }

        if (bDrawShadow || DistSqr < fMAX_SHADOW_DISTANCE * fMAX_SHADOW_DISTANCE)
        {
            const float Dist = CMaths::Sqrt(DistSqr);
            Int16 ShadowStrength = CTimeCycle::GetShadowStrength();
            if (Dist >= fMAX_SHADOW_DISTANCE * 0.75f)
                ShadowStrength =
                    ShadowStrength * ((Dist - fMAX_SHADOW_DISTANCE * 0.75f) / (fMAX_SHADOW_DISTANCE * -0.25f) + 1.0f);

            const uint32 ModelIndex = pVehicle->GetModelIndex();
            CColModel *pColModel = &pVehicle->GetColModel();
            float ShadowLength = pColModel->GetBoundBoxMax().y - pColModel->GetBoundBoxMin().y;
            float ShadowWidth = pColModel->GetBoundBoxMax().x - pColModel->GetBoundBoxMin().x;
            float DisplaceScale = 1.0f;

            switch (ModelIndex)
            {
            case MODEL_RCRAIDER:
            case MODEL_RCGOBLIN:
                ShadowLength *= 1.5f;
                ShadowWidth *= 2.0f;
                DisplaceScale = 0.2f;
                break;
            case MODEL_LEVIATHN:
            case MODEL_HUNTER:
            case MODEL_SEASPAR:
            case MODEL_SPARROW:
            case MODEL_MAVERICK:
            case MODEL_POLMAV:
                ShadowWidth *= 3.0f;
                ShadowLength *= 1.4f;
                DisplaceScale = 0.5f;
                break;
            case MODEL_PIZZABOY:
            case MODEL_PCJ600:
            case MODEL_FAGGIO:
            case MODEL_BMX:
            case MODEL_BIKE:
            case MODEL_MTBIKE:
            case MODEL_FCR900:
            case MODEL_NRG500:
                ShadowLength *= 1.2f;
                DisplaceScale = 0.05f;
                break;
            case MODEL_FREEWAY:
            case MODEL_SANCHEZ:
            case MODEL_COPBIKE:
                ShadowLength *= 1.5f;
                DisplaceScale = 0.03f;
                break;
            case MODEL_VORTEX:
                return;
            }

            float Displace = (ShadowLength * 0.5f - pColModel->GetBoundBoxMax().y) * DisplaceScale;
            ShadowPos.x -= pVehicle->GetMatrix().GetForward().x * Displace;
            ShadowPos.y -= pVehicle->GetMatrix().GetForward().y * Displace;

            ShadowDepth = 4.5f;
            switch (VehicleShadowType)
            {
            case VEHICLE_SHADOW_BIKE:
            {
                const float _1_8_rad = 16.0f / PI;
                CBike *pBike = (CBike *)pVehicle;
                float scale = 1.0f;
                scale += CMaths::Abs(pBike->RideAnimData.m_fLeanAngle) * _1_8_rad;
                // status 4: the original's value; its name is unconfirmed
                if (pVehicle->GetStatus() == STATUS_ABANDONED)
                {
                    float fZet = CMaths::Abs(pVehicle->GetMatrix().GetRight().z);
                    if (fZet > 0.6f)
                        scale = scale + fZet * 4.0f;
                }
                ShadowWidth *= scale;
                pShadowTexture = gpShadowBikeTex;
                break;
            }
            case VEHICLE_SHADOW_HELI:
                pShadowTexture = gpShadowHeliTex;
                if (FindPlayerVehicle(-1, false) == pVehicle)
                    ShadowDepth = 50.0f;
                break;
            case VEHICLE_SHADOW_PLANE:
            case VEHICLE_SHADOW_HUGEPLANE:
                pShadowTexture = gpShadowBaronTex;
                ShadowStrength = CTimeCycle::GetShadowStrength();
                if (FindPlayerVehicle(-1, false) == pVehicle)
                    ShadowDepth = 50.0f;
                break;
            case VEHICLE_SHADOW_RCBARON:
                pShadowTexture = gpShadowBaronTex;
                ShadowLength *= 1.5f;
                ShadowWidth *= 2.2f;
                break;
            case VEHICLE_SHADOW_CAR:
                pShadowTexture = gpShadowCarTex;
                break;
            }

            CVector2D ParamL, ParamW;
            ParamL.x = pVehicle->GetMatrix().GetForward().x;
            ParamL.y = pVehicle->GetMatrix().GetForward().y;

            CVector worldUpVec(0.0f, 0.0f, 1.0f);
            CVector carRightVec = CrossProduct(pVehicle->GetMatrix().GetForward(), worldUpVec);

            ParamW.x = carRightVec.x;
            ParamW.y = carRightVec.y;

            float lengthParamW = CMaths::Sqrt(ParamW.x * ParamW.x + ParamW.y * ParamW.y);
            if (lengthParamW < 0.5f)
            {
                ParamW.x = ParamW.x / lengthParamW * 0.5f;
                ParamW.y = ParamW.y / lengthParamW * 0.5f;
            }
            if (pVehicle->GetMatrix().GetUp().z < 0.0f)
            {
                ParamW.x = -ParamW.x;
                ParamW.y = -ParamW.y;
            }

            switch (VehicleShadowType)
            {
            case VEHICLE_SHADOW_BIKE:
                if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.6f)
                {
                    ParamW.x = pVehicle->GetMatrix().GetUp().x;
                    ParamW.y = pVehicle->GetMatrix().GetUp().y;
                }
                break;
            case VEHICLE_SHADOW_HELI:
                if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.57f)
                {
                    ParamW.x = pVehicle->GetMatrix().GetUp().x;
                    ParamW.y = pVehicle->GetMatrix().GetUp().y;
                }
                if (CMaths::Abs(pVehicle->GetMatrix().GetForward().z) > 0.57f)
                {
                    ParamL.x = pVehicle->GetMatrix().GetUp().x;
                    ParamL.y = pVehicle->GetMatrix().GetUp().y;
                }
                break;
            default:
                break;
            }

            bool bIsPlayerVehicle = false;
            if (pVehicle->m_nVehicleFlags.bIsRCVehicle)
                bIsPlayerVehicle = true;
            else
                bIsPlayerVehicle = (FindPlayerVehicle(-1, false) == pVehicle);

            if (pVehicle->m_vecMoveSpeed.Magnitude() * CTimer::GetTimeStep() > 0.1f || bIsPlayerVehicle)
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                            ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f),
                                            ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, ShadowDepth,
                                            bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
                else
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                            ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            -(ParamW.x * (ShadowWidth * 0.5f)), -(ParamW.y * (ShadowWidth * 0.5f)),
                                            ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, ShadowDepth,
                                            bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
            }
            else
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    StoreStaticShadow((u_native)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                      ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f), ShadowStrength,
                                      ShadowStrength, ShadowStrength, ShadowStrength, 4.5f, 1.0f, 0.0f, false, 0.1f);
                }
                else
                {
                    StoreStaticShadow((u_native)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                      ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      -(ParamW.x * (ShadowWidth * 0.5f)), -(ParamW.y * (ShadowWidth * 0.5f)),
                                      ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.5f, 1.0f, 0.0f,
                                      false, 0.1f);
                }
            }
        }
    }
}

void CShadows::StoreCarLightShadow(CVehicle *pCar, Int32 ID, RwTexture *pTexture, CVector *pShadowPos, float ForwardX,
                                   float ForwardY, float SideX, float SideY, UInt8 Red, UInt8 Green, UInt8 Blue,
                                   float Radius)
{
    CVector CamPos;
    float DistSqr;
    bool bRenderAlways;

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_TOPDOWN &&
        TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_TOP_DOWN_PED && !CCutsceneMgr::IsCutsceneRunning() &&
        pCar->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (FindPlayerVehicle(-1, false) != pCar)
            return;
        if (!FindPlayerPed(-1))
            return;
        if (((CBike *)pCar)->m_aWheelCounts[0] == 0.0f && ((CBike *)pCar)->m_aWheelCounts[1] == 0.0f)
            return;
    }

    if ((pShadowPos->x - TheCamera.GetPosition().x) * TheCamera.CamFrontXNorm +
            (pShadowPos->y - TheCamera.GetPosition().y) * TheCamera.CamFrontYNorm >
        -Radius)
    {
        float Dist;

        StoreStaticShadow((u_native)pCar + ID, SHAD_TYPE_ADDITIVE, pTexture, pShadowPos, ForwardX, ForwardY, SideX,
                          SideY, 128, Red, Green, Blue, 6.0f, 1.0f, 0.0f, false, 0.05f);
    }
}

float MAX_DISTANCE_PED_SHADOWS = MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 32.0f : 15.0f;
float MAX_DISTANCE_PED_SHADOWS_SQR = MAX_DISTANCE_PED_SHADOWS * MAX_DISTANCE_PED_SHADOWS;

void CShadows::StoreShadowForPedObject(CEntity *pPed, float ShadowDisplacementX, float ShadowDisplacementY,
                                       float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY)
{
    CVector ShadowPos;
    ((CPed *)pPed)->GetBonePosition(ShadowPos, BONETAG_ROOT, false);
    float DistSqr = (ShadowPos.x - TheCamera.GetPosition().x) * (ShadowPos.x - TheCamera.GetPosition().x) +
                    (ShadowPos.y - TheCamera.GetPosition().y) * (ShadowPos.y - TheCamera.GetPosition().y);
    if (DistSqr < MAX_DISTANCE_PED_SHADOWS_SQR)
    {
        CEntity *pPlayer = FindPlayerPed(-1);
        bool bIsPlayer = pPlayer == pPed;
        if (bIsPlayer || TheCamera.IsSphereVisible(pPed->GetPosition(), 2.0f))
        {
            float Dist = CMaths::Sqrt(DistSqr);
            Int16 ShadowStrength = CTimeCycle::GetShadowStrength();
            if (Dist >= MAX_DISTANCE_PED_SHADOWS * 0.5f)
                ShadowStrength = ShadowStrength *
                                 (1.0f - (Dist - MAX_DISTANCE_PED_SHADOWS * 0.5f) / (MAX_DISTANCE_PED_SHADOWS * 0.5f));

            if (CGame::currArea != AREA_MAIN_MAP)
            {
                ShadowStrength = ShadowStrength * 0.65f;
                ShadowDisplacementX *= 0.5f;
                ShadowDisplacementY *= 0.5f;
                ShadowFrontX *= 0.75f;
                ShadowFrontY *= 0.75f;
                ShadowSideX *= 0.75f;
                ShadowSideY *= 0.75f;
            }

            ShadowPos.x += ShadowDisplacementX;
            ShadowPos.y += ShadowDisplacementY;

            StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &ShadowPos, ShadowFrontX, ShadowFrontY, ShadowSideX,
                                    ShadowSideY, ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.0f,
                                    false, 1.0f, NULL, bIsPlayer);
        }
    }
}

bool CShadows::StoreRealTimeShadow(CPhysical *pPhysical, float ShadowDisplacementX, float ShadowDisplacementY,
                                   float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY)
{
    CRealTimeShadow *pRealTimeShadow = pPhysical->m_pRealTimeShadow;
    if (!pRealTimeShadow)
        return false;

    CVector ShadowPos = pPhysical->GetPosition();
    if (pPhysical->GetIsTypePed())
    {
        float oldZ = ShadowPos.z;
        ((CPed *)pPhysical)->GetBonePosition(ShadowPos, BONETAG_ROOT, false);
        if (oldZ > ShadowPos.z)
            ShadowPos.z = oldZ;
        ShadowPos.z += -0.85f;
    }

    float DistSqr = (ShadowPos.x - TheCamera.GetPosition().x) * (ShadowPos.x - TheCamera.GetPosition().x) +
                    (ShadowPos.y - TheCamera.GetPosition().y) * (ShadowPos.y - TheCamera.GetPosition().y);

    if (pPhysical == FindPlayerPed(-1) ||
        TheCamera.IsSphereVisible(ShadowPos, MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 6.0f : 2.0f))
    {
        float Dist = CMaths::Sqrt(DistSqr);
        // The DWARF declares ShadowStrength at 1291 and inlines GetShadowStrength at 1294, inside the if; the else's columns
        // (1298: the conversion at 25, `*` at 57, the two `-` at 65 and 73, `/` at 108) put GetShadowStrength() first
        Int16 ShadowStrength;
        if (Dist < MAX_DISTANCE_PED_SHADOWS * 0.5f)
        {
            ShadowStrength = CTimeCycle::GetShadowStrength();
        }
        else
        {
            ShadowStrength = CTimeCycle::GetShadowStrength() *
                             (1.0f - (Dist - MAX_DISTANCE_PED_SHADOWS * 0.5f) / (MAX_DISTANCE_PED_SHADOWS * 0.5f));
        }
        ShadowStrength = ShadowStrength * (pRealTimeShadow->m_fadeVal / 100.0f);

        RwTexture *pTexture = pRealTimeShadow->GetShadowRwTexture();

        CVector sunVec = -CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
        if (sunVec.z > -0.75f)
        {
            sunVec.z = -0.75f;
            float modLength = sunVec.Magnitude();
            sunVec.x /= modLength;
            sunVec.y /= modLength;
        }

        float azimuth = CMaths::ATan2(sunVec.x, sunVec.y) * 180.0f / PI;
        float elevation = CMaths::ATan2(sunVec.y, sunVec.z) * 180.0f / PI;
        RwFrame *pLightFrame = pRealTimeShadow->SetLightProperties(azimuth, -elevation, true);

        CVector dir(*RwMatrixGetAt(RwFrameGetMatrix(pLightFrame)));
        dir.Normalise();

        CalcPedShadowValues(dir, &ShadowFrontX, &ShadowFrontY, &ShadowSideX, &ShadowSideY, &ShadowDisplacementX,
                            &ShadowDisplacementY);
        ShadowPos.x -= ShadowDisplacementX * 2.5f;
        ShadowPos.y -= ShadowDisplacementY * 2.5f;

        float SHADOW_SCALE_FACTOR = 1.5f;

        if (!pPhysical->GetIsTypePed())
            SHADOW_SCALE_FACTOR = 2.25f;
        ShadowFrontX *= SHADOW_SCALE_FACTOR;
        ShadowFrontY *= SHADOW_SCALE_FACTOR;
        ShadowSideX *= SHADOW_SCALE_FACTOR;
        ShadowSideY *= SHADOW_SCALE_FACTOR;

        StoreShadowToBeRendered(SHAD_TYPE_MASKCOLOR, pTexture, &ShadowPos, ShadowFrontX, ShadowFrontY, ShadowSideX,
                                ShadowSideY, ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.0f,
                                false, 1.0f, pRealTimeShadow, false);
        return true;
    }

    return false;
}

void CShadows::StoreShadowForTree(CEntity *pTree)
{
}

void CShadows::StoreShadowForPole(CEntity *pPole, float OffsetX, float OffsetY, float ShiftUp, float Length,
                                  float Width, UInt32 Number)
{
    if (CTimeCycle::GetPoleShadowStrength() == 0)
        return;

    {
        CVector ShadowPos;
        float DisplacementX, DisplacementY;
        Int32 ShadowStrength;

        if (pPole->HasFullTransform() && pPole->GetMatrix().GetUp().z < 0.5f)
            return;

        ShadowStrength = CTimeCycle::GetPoleShadowStrength() * (pPole->GetMatrix().GetUp().z - 0.5f) * 2.0f;

        ShadowPos = pPole->GetPosition();

        ShadowPos.x += pPole->GetMatrix().GetForward().x * OffsetY + pPole->GetMatrix().GetRight().x * OffsetX;
        ShadowPos.y += pPole->GetMatrix().GetForward().y * OffsetY + pPole->GetMatrix().GetRight().y * OffsetX;
        ShadowPos.z += ShiftUp;

        // the PC 1.0 build closes the bracket after the half length, -(Length * 0.5f) * sun (#2434); Android's code
        // needs it round the whole product
        DisplacementX = -(Length * 0.5f * CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].x);
        DisplacementY = -(Length * 0.5f * CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].y);
        ShadowPos.x += DisplacementX;
        ShadowPos.y += DisplacementY;

        StoreStaticShadow((u_native)pPole + Number + 51, SHAD_TYPE_DARK, gpPostShadowTex, &ShadowPos, DisplacementX,
                          DisplacementY, CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue] * Width,
                          CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue] * Width,
                          (Int16)(2 * ShadowStrength / 3), 0, 0, 0, 9.0f, 1.0f, 40.0f, false, 0.0f);
    }
}

void CShadows::SetRenderModeForShadowType(UInt8 ShadowType)
{
    switch (ShadowType)
    {
    case SHAD_TYPE_DARK:
    case SHAD_TYPE_OIL:
    case SHAD_TYPE_OIL_BURNING:
    case SHAD_TYPE_OIL_DONE_BURNING:
    case SHAD_TYPE_SCRIPT_OIL:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        break;
    case SHAD_TYPE_ADDITIVE:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        break;
    case SHAD_TYPE_MASKCOLOR:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCCOLOR);
        break;
    }
}

void CShadows::RenderStoredShadows(bool renderAdditive)
{
    CVector ShadowPos;
    CColPoint TestColPoint;
    UInt8 lightingMult;

    RenderBuffer::ClearRenderBuffer();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)bUseFogForShadows);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet((RwRenderState)30, (void *)0);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
        asShadowsStored[ShadowNum].bRendered = false;

    const bool useFullAlpha =
        MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH && CGame::currArea == AREA_MAIN_MAP && !renderAdditive;

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
    {
        if (asShadowsStored[ShadowNum].bRendered == false)
        {
            RwTexture *tex = asShadowsStored[ShadowNum].pTex;
            const bool isAdditive = asShadowsStored[ShadowNum].Type == SHAD_TYPE_ADDITIVE || tex == gpBloodPoolTex ||
                                    tex == gpShadowHeadLightsTex || tex == gpShadowHeadLightsTex2 ||
                                    tex == gpShadowExplosionTex;

            const bool skipDraw = (isAdditive != renderAdditive);

            SetRenderModeForShadowType(asShadowsStored[ShadowNum].Type);

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(asShadowsStored[ShadowNum].pTex));
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

            for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < ShadowsStoredToBeRendered; RenderShadowNum++)
            {
                if (asShadowsStored[ShadowNum].Type == asShadowsStored[RenderShadowNum].Type &&
                    asShadowsStored[ShadowNum].pTex == asShadowsStored[RenderShadowNum].pTex)
                {
                    if (!skipDraw)
                    {
                        float MaxDeltaX = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardX) +
                                          CMaths::Abs(asShadowsStored[RenderShadowNum].SideX);
                        float MaxDeltaY = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardY) +
                                          CMaths::Abs(asShadowsStored[RenderShadowNum].SideY);

                        if (asShadowsStored[RenderShadowNum].pRealTimeShadow)
                        {
                            MaxDeltaX +=
                                asShadowsStored[RenderShadowNum].pRealTimeShadow->m_ClumpWorldBoundingSphere.radius;
                            MaxDeltaY +=
                                asShadowsStored[RenderShadowNum].pRealTimeShadow->m_ClumpWorldBoundingSphere.radius;
                        }

                        ShadowPos = asShadowsStored[RenderShadowNum].Coors;

                        float XMin = ShadowPos.x - MaxDeltaX;
                        float XMax = ShadowPos.x + MaxDeltaX;
                        float YMin = ShadowPos.y - MaxDeltaY;
                        float YMax = ShadowPos.y + MaxDeltaY;

                        int32 nLeft = MAX((int32)CMaths::Floor(XMin / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
                        int32 nBottom = MAX((int32)CMaths::Floor(YMin / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
                        int32 nRight = MIN((int32)CMaths::Floor(XMax / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET),
                                           WORLD_MAX_SECTOR_X);
                        int32 nTop = MIN((int32)CMaths::Floor(YMax / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET),
                                         WORLD_MAX_SECTOR_Y);

                        CWorld::AdvanceCurrentScanCode();

                        CStoredShadow *pShadow = &asShadowsStored[RenderShadowNum];
                        UInt16 Brightness = useFullAlpha ? 255 : pShadow->Brightness;
                        UInt8 Red = useFullAlpha ? 255 : pShadow->Red;
                        UInt8 Green = useFullAlpha ? 255 : pShadow->Green;
                        UInt8 Blue = useFullAlpha ? 255 : pShadow->Blue;

                        if (pShadow->pRealTimeShadow && MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH)
                            Brightness = Brightness * pShadow->pRealTimeShadow->m_fadeVal / 100;

                        for (int32 LoopY = nBottom; LoopY <= nTop; LoopY++)
                        {
                            for (int32 LoopX = nLeft; LoopX <= nRight; LoopX++)
                            {
                                CSector &sector = CWorld::GetSector(LoopX, LoopY);
                                if (pShadow->pRealTimeShadow)
                                {
                                    CastRealTimeShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax,
                                                                 YMax, &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                                 pShadow->SideX, pShadow->SideY, Brightness, Red, Green,
                                                                 Blue, pShadow->ShadowDepth, pShadow->TextureScale,
                                                                 NULL, pShadow->pRealTimeShadow, &lightingMult);
                                }
                                else if (pShadow->bIsPlayer)
                                {
                                    CastPlayerShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax,
                                                               YMax, &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                               pShadow->SideX, pShadow->SideY, Brightness, Red, Green,
                                                               Blue, pShadow->ShadowDepth, pShadow->TextureScale, NULL,
                                                               &lightingMult, asShadowsStored[ShadowNum].Type);
                                }
                                else
                                {
                                    CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax,
                                                         &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                         pShadow->SideX, pShadow->SideY, Brightness, Red, Green, Blue,
                                                         pShadow->ShadowDepth, pShadow->TextureScale, NULL,
                                                         &lightingMult, asShadowsStored[ShadowNum].Type);
                                }
                            }
                        }
                    }
                    asShadowsStored[RenderShadowNum].bRendered = true;
                }
            }
            RenderBuffer::RenderStuffInBuffer();
        }
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    if (renderAdditive)
        ShadowsStoredToBeRendered = 0;
}

void CShadows::RenderStaticShadows(bool renderAdditive)
{
    RenderBuffer::ClearRenderBuffer();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)bUseFogForShadows);
    RwRenderStateSet((RwRenderState)30, (void *)0);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
        aStaticShadows[ShadowNum].bRendered = false;

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
    {
        if (!aStaticShadows[ShadowNum].pFirstBunch || aStaticShadows[ShadowNum].bRendered)
            continue;

        SetRenderModeForShadowType(aStaticShadows[ShadowNum].Type);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(aStaticShadows[ShadowNum].pTex));

        for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < MAX_STATIC_SHADOWS; RenderShadowNum++)
        {
            if (!aStaticShadows[RenderShadowNum].pFirstBunch)
                continue;

            const bool isAdditive = aStaticShadows[RenderShadowNum].Type == SHAD_TYPE_ADDITIVE ||
                                    aStaticShadows[RenderShadowNum].pTex == gpBloodPoolTex ||
                                    aStaticShadows[RenderShadowNum].pTex == gpShadowHeadLightsTex ||
                                    aStaticShadows[RenderShadowNum].pTex == gpShadowHeadLightsTex2 ||
                                    aStaticShadows[RenderShadowNum].pTex == gpShadowExplosionTex;

            const bool skipDraw = isAdditive != renderAdditive;

            if (aStaticShadows[ShadowNum].Type != aStaticShadows[RenderShadowNum].Type ||
                aStaticShadows[ShadowNum].pTex != aStaticShadows[RenderShadowNum].pTex)
                continue;

            if (!skipDraw)
            {
                CPolyBunch *pCurrentBunch = aStaticShadows[RenderShadowNum].pFirstBunch;
                while (pCurrentBunch)
                {
                    uint8 colR, colG, colB;
                    AffectColourWithLighting(aStaticShadows[RenderShadowNum].Type,
                                             aStaticShadows[RenderShadowNum].lightingMult,
                                             aStaticShadows[RenderShadowNum].Red, aStaticShadows[RenderShadowNum].Green,
                                             aStaticShadows[RenderShadowNum].Blue, &colR, &colG, &colB);

                    RwIm3DVertex *pVertices;
                    RwImVertexIndex *pIndices;
                    RenderBuffer::StartStoring((pCurrentBunch->NumPoints - 2) * 3, pCurrentBunch->NumPoints, &pIndices,
                                               &pVertices);
                    Int32 QuickAlpha = aStaticShadows[RenderShadowNum].Brightness * (1.0f - CWeather::Foggyness * 0.5f);

                    for (int32 C = 0; C < pCurrentBunch->NumPoints; C++)
                    {
                        RwIm3DVertexSetRGBA(&pVertices[C], colR, colG, colB, QuickAlpha);
                        RwIm3DVertexSetU(&pVertices[C], pCurrentBunch->nTextureX[C] * 0.005f);
                        RwIm3DVertexSetV(&pVertices[C], pCurrentBunch->nTextureY[C] * 0.005f);
                        RwIm3DVertexSetPos(&pVertices[C], pCurrentBunch->Coors[C].x, pCurrentBunch->Coors[C].y,
                                           pCurrentBunch->Coors[C].z + 0.06f);
                    }
                    for (int32 C = 0; C < (pCurrentBunch->NumPoints - 2) * 3; C++)
                        pIndices[C] = ShadowIndexList[C];

                    RenderBuffer::StopStoring();
                    pCurrentBunch = pCurrentBunch->pNext;
                }
            }
            aStaticShadows[RenderShadowNum].bRendered = true;
        }
        RenderBuffer::RenderStuffInBuffer();
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}

void CShadows::GeneratePolysForStaticShadow(Int16 ShadowNum)
{
    CVector ShadowPos;
    float MaxDeltaX, MaxDeltaY;
    Int32 nLeft, nRight, nTop, nBottom, LoopX, LoopY;
    float XMin, XMax, YMin, YMax;

    MaxDeltaX = CMaths::Abs(aStaticShadows[ShadowNum].ForwardX) + CMaths::Abs(aStaticShadows[ShadowNum].SideX);
    MaxDeltaY = CMaths::Abs(aStaticShadows[ShadowNum].ForwardY) + CMaths::Abs(aStaticShadows[ShadowNum].SideY);

    ShadowPos = aStaticShadows[ShadowNum].Coors;

    XMin = ShadowPos.x - MaxDeltaX;
    XMax = ShadowPos.x + MaxDeltaX;
    YMin = ShadowPos.y - MaxDeltaY;
    YMax = ShadowPos.y + MaxDeltaY;

    nLeft = MAX((Int32)CMaths::Floor(XMin / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nBottom = MAX((Int32)CMaths::Floor(YMin / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), 0);
    nRight = MIN((Int32)CMaths::Floor(XMax / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_X);
    nTop = MIN((Int32)CMaths::Floor(YMax / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET), WORLD_MAX_SECTOR_Y);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax, &ShadowPos,
                                 aStaticShadows[ShadowNum].ForwardX, aStaticShadows[ShadowNum].ForwardY,
                                 aStaticShadows[ShadowNum].SideX, aStaticShadows[ShadowNum].SideY, 0, 0, 0, 0,
                                 aStaticShadows[ShadowNum].ShadowDepth, aStaticShadows[ShadowNum].TextureScale,
                                 &aStaticShadows[ShadowNum].pFirstBunch, &aStaticShadows[ShadowNum].lightingMult, 0);
        }
    }
}

void CShadows::CastShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax, CVector *pShadowPos,
                                    float ForwardX, float ForwardY, float SideX, float SideY, Int16 Brightness,
                                    UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth, float TextureScale,
                                    CPolyBunch **ppBunch, UInt8 *lightingMult, Int32 ShadowType)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && !pEntity->m_nFlags.bDontCastShadowsOn && pEntity->IsInCurrentArea() &&
                pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (boundRect.right > XMin && boundRect.left < XMax && boundRect.top > YMin && boundRect.bottom < YMax)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pShadowPos->z > pEntity->GetPosition().z +
                                            CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX,
                                           SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale, ppBunch,
                                           lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

void CShadows::CastPlayerShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                          CVector *pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY,
                                          Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth,
                                          float TextureScale, CPolyBunch **ppBunch, UInt8 *lightingMult,
                                          Int32 ShadowType)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && pEntity->IsInCurrentArea() && pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (boundRect.right > XMin && boundRect.left < XMax && boundRect.top > YMin && boundRect.bottom < YMax)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pShadowPos->z > pEntity->GetPosition().z +
                                            CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX,
                                           SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale, ppBunch,
                                           lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

// the texture types' names aren't in the DWARF
void CShadows::CastRealTimeShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                            CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                            float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                            float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                            CRealTimeShadow *pRealTimeShadow, UInt8 *lightingMult)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && !pEntity->m_nFlags.bDontCastShadowsOn && pEntity->IsInCurrentArea())
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (boundRect.right > XMin && boundRect.left < XMax && boundRect.top > YMin && boundRect.bottom < YMax)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pShadowPos->z > pEntity->GetPosition().z +
                                            CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z)
                    {
                        CastShadowEntityXYZ(pEntity, pShadowPos, ForwardX, ForwardY, SideX, SideY, Brightness, Red,
                                            Green, Blue, ShadowDepth, TextureScale, ppBunch, pRealTimeShadow,
                                            lightingMult);
                    }
                }
            }
        }
    }
}

void CShadows::CastShadowEntityXY(CEntity *pEntity, float XMin, float YMin, float XMax, float YMax, CVector *pShadowPos,
                                  float ForwardX, float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red,
                                  UInt8 Green, UInt8 Blue, float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                  UInt8 *lightingMult, Int32 ShadowType)
{
    static CVector List[2][10];
    static CVector Texture[2][10];
    static CVector Points[4];
    CVector *pToList;
    CVector *pFromList;
    CVector *pToTexture;
    CVector *pFromTexture;
    CVector Vtx1, Vtx2, Vtx3;
    Int32 i, PointsOnToList, PointsOnFromList;
    float DeltaY, DeltaX, Distance, OldDistance, Interp;
    Int16 InOrOut, ToList, FromList;
    // InOrOut's values: the DWARF's anonymous enum, declared in this function (Shadows.cpp:2579)
    enum
    {
        INOROUT_FIRST,  // the polygon's first point
        INOROUT_IN,
        INOROUT_OUT,
    };

    CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = pColModel->GetCollisionData();
    if (!pColData || pColData->m_nNoOfTriangles == 0)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    const float ForwardTX = ForwardX * pEntity->GetMatrix().GetRight().x + ForwardY * pEntity->GetMatrix().GetRight().y;
    const float ForwardTY =
        ForwardX * pEntity->GetMatrix().GetForward().x + ForwardY * pEntity->GetMatrix().GetForward().y;
    const float SideTX = SideX * pEntity->GetMatrix().GetRight().x + SideY * pEntity->GetMatrix().GetRight().y;
    const float SideTY = SideX * pEntity->GetMatrix().GetForward().x + SideY * pEntity->GetMatrix().GetForward().y;
    const float BaseX = pShadowPos->x - pEntity->GetPosition().x;
    const float BaseY = pShadowPos->y - pEntity->GetPosition().y;
    const float BaseTX = BaseX * pEntity->GetMatrix().GetRight().x + BaseY * pEntity->GetMatrix().GetRight().y;
    const float BaseTY = BaseX * pEntity->GetMatrix().GetForward().x + BaseY * pEntity->GetMatrix().GetForward().y;

    Points[0].x = BaseTX + ForwardTX - SideTX;
    Points[0].y = BaseTY + ForwardTY - SideTY;
    Points[1].x = BaseTX + ForwardTX + SideTX;
    Points[1].y = BaseTY + ForwardTY + SideTY;
    Points[2].x = BaseTX - ForwardTX + SideTX;
    Points[2].y = BaseTY - ForwardTY + SideTY;
    Points[3].x = BaseTX - ForwardTX - SideTX;
    Points[3].y = BaseTY - ForwardTY - SideTY;

    const float ShadowZXFormed = pShadowPos->z - pEntity->GetPosition().z;

    float MinTY, MaxTY, MinTX, MaxTX;

    MinTX = CMaths::Min(CMaths::Min(Points[0].x, Points[1].x), CMaths::Min(Points[2].x, Points[3].x));
    MaxTX = CMaths::Max(CMaths::Max(Points[0].x, Points[1].x), CMaths::Max(Points[2].x, Points[3].x));
    MinTY = CMaths::Min(CMaths::Min(Points[0].y, Points[1].y), CMaths::Min(Points[2].y, Points[3].y));
    MaxTY = CMaths::Max(CMaths::Max(Points[0].y, Points[1].y), CMaths::Max(Points[2].y, Points[3].y));

    Int32 NumSect = pColData->m_useColModelSections ? pColData->GetNoOfColModelSections() : 1;

    for (i = 0; i < NumSect; i++)
    {
        bool bDoThisSegment = true;
        Int32 StartTri, EndTri;
        if (pColData->m_useColModelSections)
        {
            const CColModelSection &section = pColData->GetColModelSection(i);
            if (MaxTX > section.bb.m_vecMin.x && MinTX < section.bb.m_vecMax.x && MaxTY > section.bb.m_vecMin.y &&
                MinTY < section.bb.m_vecMax.y)
            {
                StartTri = section.startIndex;
                EndTri = section.endIndex + 1;
            }
            else
                bDoThisSegment = false;
        }
        else
        {
            StartTri = 0;
            EndTri = pColData->m_nNoOfTriangles;
        }

        if (bDoThisSegment)
        {
            for (int32 Tri = StartTri; Tri < EndTri; Tri++)
            {
                if (CMaths::Abs(pColData->m_pTrianglePlaneArray[Tri].GetNormalZ()) > 0.1f)
                {
                    CColTriangle &tri = pColData->m_pTriangleArray[Tri];
                    pColData->GetTrianglePoint(Vtx1, tri.m_nIndex1);
                    pColData->GetTrianglePoint(Vtx2, tri.m_nIndex2);
                    pColData->GetTrianglePoint(Vtx3, tri.m_nIndex3);

                    if (Vtx1.x > MinTX || Vtx2.x > MinTX || Vtx3.x > MinTX)
                        if (Vtx1.x < MaxTX || Vtx2.x < MaxTX || Vtx3.x < MaxTX)
                            if (Vtx1.y > MinTY || Vtx2.y > MinTY || Vtx3.y > MinTY)
                                if (Vtx1.y < MaxTY || Vtx2.y < MaxTY || Vtx3.y < MaxTY)
                                    if (Vtx1.z < ShadowZXFormed || Vtx2.z < ShadowZXFormed || Vtx3.z < ShadowZXFormed)
                                        if (Vtx1.z > (ShadowZXFormed - ShadowDepth) ||
                                            Vtx2.z > (ShadowZXFormed - ShadowDepth) ||
                                            Vtx3.z > (ShadowZXFormed - ShadowDepth))
                                        {
                                            List[0][0].x = Points[0].x;
                                            List[0][0].y = Points[0].y;
                                            List[0][1].x = Points[1].x;
                                            List[0][1].y = Points[1].y;
                                            List[0][2].x = Points[2].x;
                                            List[0][2].y = Points[2].y;
                                            List[0][3].x = Points[3].x;
                                            List[0][3].y = Points[3].y;
                                            Texture[0][0].x = 0.0f;
                                            Texture[0][0].y = 0.0f;
                                            Texture[0][1].x = 1.0f;
                                            Texture[0][1].y = 0.0f;
                                            Texture[0][2].x = 1.0f;
                                            Texture[0][2].y = 1.0f;
                                            Texture[0][3].x = 0.0f;
                                            Texture[0][3].y = 1.0f;

                                            InOrOut = INOROUT_FIRST;
                                            PointsOnToList = 0;
                                            PointsOnFromList = 4;
                                            ToList = 1;
                                            FromList = 0;

                                            pToList = List[ToList];
                                            pFromList = List[FromList];
                                            pToTexture = Texture[ToList];
                                            pFromTexture = Texture[FromList];

                                            for (Int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx2.x - Vtx1.x;
                                                DeltaY = Vtx2.y - Vtx1.y;
                                                Distance = (pFromList[Point].x - Vtx1.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx1.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            (pFromTexture[Point].x * Interp) +
                                                            (pFromTexture[Point - 1].x * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].y =
                                                            (pFromTexture[Point].y * Interp) +
                                                            (pFromTexture[Point - 1].y * (1.0f - Interp));
                                                        pToList[PointsOnToList].x =
                                                            (pFromList[Point].x * Interp) +
                                                            (pFromList[Point - 1].x * (1.0f - Interp));
                                                        pToList[PointsOnToList++].y =
                                                            (pFromList[Point].y * Interp) +
                                                            (pFromList[Point - 1].y * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            (pFromTexture[Point].x * Interp) +
                                                            (pFromTexture[Point - 1].x * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].y =
                                                            (pFromTexture[Point].y * Interp) +
                                                            (pFromTexture[Point - 1].y * (1.0f - Interp));
                                                        pToList[PointsOnToList].x =
                                                            (pFromList[Point].x * Interp) +
                                                            (pFromList[Point - 1].x * (1.0f - Interp));
                                                        pToList[PointsOnToList++].y =
                                                            (pFromList[Point].y * Interp) +
                                                            (pFromList[Point - 1].y * (1.0f - Interp));
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance =
                                                (pFromList[0].x - Vtx1.x) * DeltaY - (pFromList[0].y - Vtx1.y) * DeltaX;
                                            if ((InOrOut == INOROUT_OUT && Distance > 0.0f) ||
                                                (InOrOut == INOROUT_IN && Distance <= 0.0f))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx1.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx1.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    (pFromTexture[0].x * Interp) +
                                                    (pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp));
                                                pToTexture[PointsOnToList].y =
                                                    (pFromTexture[0].y * Interp) +
                                                    (pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp));
                                                pToList[PointsOnToList].x =
                                                    (pFromList[0].x * Interp) +
                                                    (pFromList[PointsOnFromList - 1].x * (1.0f - Interp));
                                                pToList[PointsOnToList++].y =
                                                    (pFromList[0].y * Interp) +
                                                    (pFromList[PointsOnFromList - 1].y * (1.0f - Interp));
                                            }

                                            PointsOnFromList = PointsOnToList;
                                            FromList = ToList;
                                            ToList = 1 - ToList;
                                            pFromList = List[FromList];
                                            pToList = List[ToList];
                                            pFromTexture = Texture[FromList];
                                            pToTexture = Texture[ToList];

                                            InOrOut = INOROUT_FIRST;
                                            PointsOnToList = 0;
                                            for (Int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx3.x - Vtx2.x;
                                                DeltaY = Vtx3.y - Vtx2.y;
                                                Distance = (pFromList[Point].x - Vtx2.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx2.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            (pFromTexture[Point].x * Interp) +
                                                            (pFromTexture[Point - 1].x * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].y =
                                                            (pFromTexture[Point].y * Interp) +
                                                            (pFromTexture[Point - 1].y * (1.0f - Interp));
                                                        pToList[PointsOnToList].x =
                                                            (pFromList[Point].x * Interp) +
                                                            (pFromList[Point - 1].x * (1.0f - Interp));
                                                        pToList[PointsOnToList++].y =
                                                            (pFromList[Point].y * Interp) +
                                                            (pFromList[Point - 1].y * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            (pFromTexture[Point].x * Interp) +
                                                            (pFromTexture[Point - 1].x * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].y =
                                                            (pFromTexture[Point].y * Interp) +
                                                            (pFromTexture[Point - 1].y * (1.0f - Interp));
                                                        pToList[PointsOnToList].x =
                                                            (pFromList[Point].x * Interp) +
                                                            (pFromList[Point - 1].x * (1.0f - Interp));
                                                        pToList[PointsOnToList++].y =
                                                            (pFromList[Point].y * Interp) +
                                                            (pFromList[Point - 1].y * (1.0f - Interp));
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance =
                                                (pFromList[0].x - Vtx2.x) * DeltaY - (pFromList[0].y - Vtx2.y) * DeltaX;
                                            if ((InOrOut == INOROUT_OUT && Distance > 0.0f) ||
                                                (InOrOut == INOROUT_IN && Distance <= 0.0f))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx2.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx2.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    (pFromTexture[0].x * Interp) +
                                                    (pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp));
                                                pToTexture[PointsOnToList].y =
                                                    (pFromTexture[0].y * Interp) +
                                                    (pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp));
                                                pToList[PointsOnToList].x =
                                                    (pFromList[0].x * Interp) +
                                                    (pFromList[PointsOnFromList - 1].x * (1.0f - Interp));
                                                pToList[PointsOnToList++].y =
                                                    (pFromList[0].y * Interp) +
                                                    (pFromList[PointsOnFromList - 1].y * (1.0f - Interp));
                                            }

                                            PointsOnFromList = PointsOnToList;
                                            FromList = ToList;
                                            ToList = 1 - ToList;
                                            pFromList = List[FromList];
                                            pToList = List[ToList];
                                            pFromTexture = Texture[FromList];
                                            pToTexture = Texture[ToList];

                                            InOrOut = INOROUT_FIRST;
                                            PointsOnToList = 0;
                                            for (Int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx1.x - Vtx3.x;
                                                DeltaY = Vtx1.y - Vtx3.y;
                                                Distance = (pFromList[Point].x - Vtx3.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx3.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            (pFromTexture[Point].x * Interp) +
                                                            (pFromTexture[Point - 1].x * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].y =
                                                            (pFromTexture[Point].y * Interp) +
                                                            (pFromTexture[Point - 1].y * (1.0f - Interp));
                                                        pToList[PointsOnToList].x =
                                                            (pFromList[Point].x * Interp) +
                                                            (pFromList[Point - 1].x * (1.0f - Interp));
                                                        pToList[PointsOnToList++].y =
                                                            (pFromList[Point].y * Interp) +
                                                            (pFromList[Point - 1].y * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            (pFromTexture[Point].x * Interp) +
                                                            (pFromTexture[Point - 1].x * (1.0f - Interp));
                                                        pToTexture[PointsOnToList].y =
                                                            (pFromTexture[Point].y * Interp) +
                                                            (pFromTexture[Point - 1].y * (1.0f - Interp));
                                                        pToList[PointsOnToList].x =
                                                            (pFromList[Point].x * Interp) +
                                                            (pFromList[Point - 1].x * (1.0f - Interp));
                                                        pToList[PointsOnToList++].y =
                                                            (pFromList[Point].y * Interp) +
                                                            (pFromList[Point - 1].y * (1.0f - Interp));
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance =
                                                (pFromList[0].x - Vtx3.x) * DeltaY - (pFromList[0].y - Vtx3.y) * DeltaX;
                                            if ((InOrOut == INOROUT_OUT && Distance > 0.0f) ||
                                                (InOrOut == INOROUT_IN && Distance <= 0.0f))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx3.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx3.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    (pFromTexture[0].x * Interp) +
                                                    (pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp));
                                                pToTexture[PointsOnToList].y =
                                                    (pFromTexture[0].y * Interp) +
                                                    (pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp));
                                                pToList[PointsOnToList].x =
                                                    (pFromList[0].x * Interp) +
                                                    (pFromList[PointsOnFromList - 1].x * (1.0f - Interp));
                                                pToList[PointsOnToList++].y =
                                                    (pFromList[0].y * Interp) +
                                                    (pFromList[PointsOnFromList - 1].y * (1.0f - Interp));
                                            }

                                            if (PointsOnToList >= 3)
                                            {
                                                CVector normal;
                                                pColData->m_pTrianglePlaneArray[Tri].GetNormal(normal);
                                                const float NormOffSet = DotProduct(normal, Vtx1);
                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                    pToList[C].z = -(pToList[C].x * normal.x + pToList[C].y * normal.y -
                                                                     NormOffSet) /
                                                                   normal.z;

                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                {
                                                    const float TempListX = pToList[C].x;
                                                    // The x line reads pToList[C].x itself: the original's first
                                                    // operand is 12 columns wide, TempListX's 9 (#2641)
                                                    pToList[C].x = pToList[C].x * pEntity->GetMatrix().GetRight().x +
                                                                   pToList[C].y * pEntity->GetMatrix().GetForward().x +
                                                                   pEntity->GetPosition().x;
                                                    pToList[C].y = TempListX * pEntity->GetMatrix().GetRight().y +
                                                                   pToList[C].y * pEntity->GetMatrix().GetForward().y +
                                                                   pEntity->GetPosition().y;
                                                    pToList[C].z = pEntity->GetPosition().z + pToList[C].z;
                                                }

                                                *lightingMult = pColData->m_pTriangleArray[Tri].m_nLighting;

                                                if (ppBunch)
                                                {
                                                    if (pEmptyBunchList)
                                                    {
                                                        CPolyBunch *pOurBunch = pEmptyBunchList;
                                                        pEmptyBunchList = pEmptyBunchList->pNext;
                                                        pOurBunch->pNext = *ppBunch;
                                                        *ppBunch = pOurBunch;
                                                        pOurBunch->NumPoints = PointsOnToList;
                                                        for (int32 C = 0; C < PointsOnToList; C++)
                                                        {
                                                            pOurBunch->Coors[C] = pToList[C];
                                                            pOurBunch->nTextureX[C] = pToTexture[C].x * 200.0f;
                                                            pOurBunch->nTextureY[C] = pToTexture[C].y * 200.0f;
                                                        }
                                                    }
                                                }
                                                else
                                                {
                                                    RwIm3DVertex *pVertices;
                                                    RwImVertexIndex *pIndices;
                                                    RenderBuffer::StartStoring((PointsOnToList - 2) * 3, PointsOnToList,
                                                                               &pIndices, &pVertices);
                                                    uint8 colR, colG, colB;
                                                    AffectColourWithLighting(ShadowType, *lightingMult, Red, Green,
                                                                             Blue, &colR, &colG, &colB);
                                                    for (int32 C = 0; C < PointsOnToList; C++)
                                                    {
                                                        RwIm3DVertexSetRGBA(&pVertices[C], colR, colG, colB,
                                                                            Brightness);
                                                        RwIm3DVertexSetU(&pVertices[C], pToTexture[C].x * TextureScale);
                                                        RwIm3DVertexSetV(&pVertices[C], pToTexture[C].y * TextureScale);
                                                        RwIm3DVertexSetPos(&pVertices[C], pToList[C].x, pToList[C].y,
                                                                           pToList[C].z + 0.06f);
                                                    }
                                                    for (int32 C = 0; C < (PointsOnToList - 2) * 3; C++)
                                                        pIndices[C] = ShadowIndexList[C];
                                                    RenderBuffer::StopStoring();
                                                }
                                            }
                                        }
                }
            }
        }
    }
}

struct ProjectionParam
{
    RwV3d at;
    RwMatrix invShdMatrix;
    RwUInt8 shadowValue;
    RwBool fade;
    RwUInt32 numIm3DBatch;
    RwMatrix AtomicLTM;
};

static CVector *IntersectEntityRenderTriangleCB(CVector *collTriangle, CVector *collNormal, void *data)
{
    ProjectionParam *param = (ProjectionParam *)data;
    RwV3d collVerts[3];

    RwV3dTransformPoints(collVerts, collTriangle, 3, &param->AtomicLTM);

    if (DotProduct(*collNormal, CVector(param->at)) > 0.0f)
        return collTriangle;

    RwV3d vShad[3];
    CVector adj = -*collNormal * 0.028f;
    RwV3d newVerts[3];
    RwV3dAdd(&newVerts[0], &collVerts[0], &adj);
    RwV3dAdd(&newVerts[1], &collVerts[1], &adj);
    RwV3dAdd(&newVerts[2], &collVerts[2], &adj);
    RwV3dTransformPoints(vShad, newVerts, 3, &param->invShdMatrix);

    const float ZCLIP = 0.0f;
    if (vShad[0].z < ZCLIP && vShad[1].z < ZCLIP && vShad[2].z < ZCLIP)
        return collTriangle;
    if (vShad[0].x < 0.0f && vShad[1].x < 0.0f && vShad[2].x < 0.0f)
        return collTriangle;
    if (vShad[0].x > 1.0f && vShad[1].x > 1.0f && vShad[2].x > 1.0f)
        return collTriangle;
    if (vShad[0].y < 0.0f && vShad[1].y < 0.0f && vShad[2].y < 0.0f)
        return collTriangle;
    if (vShad[0].y > 1.0f && vShad[1].y > 1.0f && vShad[2].y > 1.0f)
        return collTriangle;

    {
        RwIm3DVertex *pVertices;
        RwIm3DVertex *imv;
        RwImVertexIndex *pIndices;

        RenderBuffer::StartStoring(3, 3, &pIndices, &pVertices);
        imv = pVertices;

        RwIm3DVertexSetPos(&imv[0], collVerts[0].x, collVerts[0].y, collVerts[0].z);
        RwIm3DVertexSetPos(&imv[1], collVerts[1].x, collVerts[1].y, collVerts[1].z);
        RwIm3DVertexSetPos(&imv[2], collVerts[2].x, collVerts[2].y, collVerts[2].z);

        RwIm3DVertexSetU(&imv[0], vShad[0].x);
        RwIm3DVertexSetU(&imv[1], vShad[1].x);
        RwIm3DVertexSetU(&imv[2], vShad[2].x);

        RwIm3DVertexSetV(&imv[0], vShad[0].y);
        RwIm3DVertexSetV(&imv[1], vShad[1].y);
        RwIm3DVertexSetV(&imv[2], vShad[2].y);

        if (param->fade)
        {
            RwReal fadeVal = 1.0f - vShad[0].z * vShad[0].z;
            RwUInt8 val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
            RwIm3DVertexSetRGBA(&imv[0], val, val, val, val);

            fadeVal = 1.0f - vShad[1].z * vShad[1].z;
            val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
            RwIm3DVertexSetRGBA(&imv[1], val, val, val, val);

            fadeVal = 1.0f - vShad[2].z * vShad[2].z;
            val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
            RwIm3DVertexSetRGBA(&imv[2], val, val, val, val);
        }
        else
        {
            RwUInt8 val = param->shadowValue;
            RwIm3DVertexSetRGBA(&imv[0], val, val, val, val);
            RwIm3DVertexSetRGBA(&imv[1], val, val, val, val);
            RwIm3DVertexSetRGBA(&imv[2], val, val, val, val);
        }

        pIndices[0] = 0;
        pIndices[1] = 1;
        pIndices[2] = 2;

        RenderBuffer::StopStoring();
    }

    return collTriangle;
}

inline void CShadows::CastShadowEntityXYZ(CEntity *pEntity, CVector *pShadowPos, float ForwardX, float ForwardY,
                                          float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green,
                                          UInt8 Blue, float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                          CRealTimeShadow *pRealTimeShadow, UInt8 *lightingMult)
{
    if (!pRealTimeShadow)
        return;

    CShadowCamera *shadowCamera = pRealTimeShadow->GetShadowCamera();

    CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    RwMatrix shadowMatrix = *RwFrameGetMatrix(RwCameraGetFrame(shadowCamera->GetRwCamera()));

    const RwV3d Xaxis = {1.0f, 0.0f, 0.0f};
    const RwV3d Yaxis = {0.0f, 1.0f, 0.0f};
    const RwV3d Zaxis = {0.0f, 0.0f, 1.0f};

    ProjectionParam param;

    param.at = *RwMatrixGetAt(&shadowMatrix);
    pEntity->GetMatrix().CopyToRwMatrix(&param.AtomicLTM);

    param.invShdMatrix = shadowMatrix;
    RwMatrixInvert(&param.invShdMatrix, &shadowMatrix);

    const float radius = shadowCamera->GetRwCamera()->viewWindow.x;
    const float fadeDist = 0.0f;

    RwV3d scl;
    scl.x = scl.y = -0.5f / radius;
    scl.z = 1.0f / radius;
    RwMatrixScale(&param.invShdMatrix, &scl, rwCOMBINEPOSTCONCAT);

    RwV3d tr;
    tr.x = tr.y = 0.5f;
    tr.z = 0.0f;
    RwMatrixTranslate(&param.invShdMatrix, &tr, rwCOMBINEPOSTCONCAT);

    param.fade = FALSE;
    param.shadowValue = Brightness;

    const float MAX_COLL_DIST = 2.0f;
    const float MAX_COLL_DIST_SQR = MAX_COLL_DIST * MAX_COLL_DIST;

    RwMatrix LTMmatrix;
    pEntity->GetMatrix().CopyToRwMatrix(&LTMmatrix);
    RwMatrix invLTMmatrix;
    RwMatrixInvert(&invLTMmatrix, &LTMmatrix);

    RwSphere collSphereWorld;

    RwSphere collSphereObj;
    {
        RwSphere *pCollSphereWorld = &pRealTimeShadow->m_ClumpWorldBoundingSphere;

        CVector shadowDir(-ForwardX, -ForwardY, 0.0f);
        float shadowSize = shadowDir.NormaliseAndMag();
        CVector center = *pShadowPos;
        center += shadowDir * (shadowSize + pCollSphereWorld->radius * -0.5f);
        float radius = (shadowSize + pCollSphereWorld->radius) * 1.15f;

        collSphereWorld.center = center;
        collSphereWorld.radius = radius;

        RwV3dTransformPoints(&collSphereObj.center, &center, 1, &invLTMmatrix);
        collSphereObj.radius = radius;
    }

    CColSphere collSphereObj2;
    collSphereObj2.Set(collSphereObj.radius, CVector(collSphereObj.center), 0, 0, 255);

    for (int32 Tri = 0; Tri < pColData->m_nNoOfTriangles; Tri++)
    {
        CVector collTriangle[3];

        const uint16 Index1 = pColData->m_pTriangleArray[Tri].m_nIndex1;
        const uint16 Index2 = pColData->m_pTriangleArray[Tri].m_nIndex2;
        const uint16 Index3 = pColData->m_pTriangleArray[Tri].m_nIndex3;

        pColData->GetTrianglePoint(collTriangle[0], Index1);
        pColData->GetTrianglePoint(collTriangle[1], Index2);
        pColData->GetTrianglePoint(collTriangle[2], Index3);

        if (!CCollision::TestSphereTriangle(collSphereObj2, pColData->m_pTriCompressedVectorArray,
                                            pColData->m_pTriangleArray[Tri], pColData->m_pTrianglePlaneArray[Tri]))
            continue;

        const float NORMAL_SCALE = 0.028f;
        CVector collNormal;
        collNormal.x = pColData->m_pTrianglePlaneArray[Tri].GetNormalX();
        collNormal.y = pColData->m_pTrianglePlaneArray[Tri].GetNormalY();
        collNormal.z = pColData->m_pTrianglePlaneArray[Tri].GetNormalZ();

        CVector collNormalScaled = collNormal * NORMAL_SCALE;
        collTriangle[0] += collNormalScaled;
        collTriangle[1] += collNormalScaled;
        collTriangle[2] += collNormalScaled;

        bool bBreakTriangleProcessing = false;
        IntersectEntityRenderTriangleCB(collTriangle, &collNormal, &param);
    }
}

void CShadows::UpdateStaticShadows()
{
    MAX_DISTANCE_PED_SHADOWS = MobileSettings::Get(MS_Shadows) == MS_SHADOWS_HIGH ? 32.0f : 15.0f;
    MAX_DISTANCE_PED_SHADOWS_SQR = MAX_DISTANCE_PED_SHADOWS * MAX_DISTANCE_PED_SHADOWS;

    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        if (aStaticShadows[C].pFirstBunch && !aStaticShadows[C].UpdatedThisFrame &&
            (!aStaticShadows[C].bFromTree || CTimer::m_snTimeInMilliseconds > aStaticShadows[C].TimeAdded + 5000))
        {
            aStaticShadows[C].Free();
        }
        aStaticShadows[C].UpdatedThisFrame = false;
    }
}

void CShadows::UpdatePermanentShadows()
{
    static int lastSetting = -1;

    int curSetting = MobileSettings::Get(MS_Shadows);
    if (curSetting != MS_SHADOWS_OFF && curSetting != lastSetting)
    {
        CTxdStore::PushCurrentTxd();
        CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"), NULL);
        gpShadowCarTex = RwTextureRead(curSetting == MS_SHADOWS_HIGH ? "shad_car_dark" : "shad_car", NULL);
        gpShadowPedTex = RwTextureRead(curSetting == MS_SHADOWS_HIGH ? "shad_ped_dark" : "shad_ped", NULL);
        gpShadowHeliTex = RwTextureRead(curSetting == MS_SHADOWS_HIGH ? "shad_heli_dark" : "shad_heli", NULL);
        gpShadowBikeTex = RwTextureRead(curSetting == MS_SHADOWS_HIGH ? "shad_bike_dark" : "shad_bike", NULL);
        gpShadowBaronTex = RwTextureRead(curSetting == MS_SHADOWS_HIGH ? "shad_rcbaron_dark" : "shad_rcbaron", NULL);
        gpPostShadowTex = RwTextureRead(curSetting == MS_SHADOWS_HIGH ? "lamp_shad_64_dark" : "lamp_shad_64", NULL);
        CTxdStore::PopCurrentTxd();
        lastSetting = curSetting;
    }

    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type != SHAD_TYPE_NONE)
        {
            uint32 UnderWay = CTimer::GetTimeInMilliseconds() - aPermanentShadows[C].StartTime;
            if (UnderWay >= aPermanentShadows[C].Duration)
            {
                aPermanentShadows[C].Type = SHAD_TYPE_NONE;
            }
            else if (UnderWay < aPermanentShadows[C].Duration * 3 / 4)
            {
                if (!StoreStaticShadow(
                        (u_native)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex,
                        &aPermanentShadows[C].Coors, aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY,
                        aPermanentShadows[C].SideX, aPermanentShadows[C].SideY, aPermanentShadows[C].Brightness,
                        aPermanentShadows[C].Red, aPermanentShadows[C].Green, aPermanentShadows[C].Blue,
                        aPermanentShadows[C].ShadowDepth, 1.0f, 40.0f, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
            else
            {
                const float Mult = 1.0f - (float)(UnderWay - aPermanentShadows[C].Duration * 3 / 4) /
                                              (float)(aPermanentShadows[C].Duration / 4);
                if (!StoreStaticShadow(
                        (u_native)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex,
                        &aPermanentShadows[C].Coors, aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY,
                        aPermanentShadows[C].SideX, aPermanentShadows[C].SideY, aPermanentShadows[C].Brightness * Mult,
                        aPermanentShadows[C].Red * Mult, aPermanentShadows[C].Green * Mult,
                        aPermanentShadows[C].Blue * Mult, aPermanentShadows[C].ShadowDepth, 1.0f, 40.0f, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
        }
    }

    if (EVERY_N_FRAMES(4))
    {
        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type != SHAD_TYPE_OIL_BURNING)
                continue;

            aPermanentShadows[C].Type = SHAD_TYPE_OIL_DONE_BURNING;
            aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
            aPermanentShadows[C].Duration = 2000;

            float ClosestDist = 3.0f;
            Int32 ClosestFire = -1;
            for (int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
            {
                if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL ||
                    aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL)
                {
                    float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                    if (Dist < ClosestDist)
                    {
                        ClosestDist = Dist;
                        ClosestFire = OtherFires;
                    }
                }
            }

            if (ClosestFire >= 0)
            {
                aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, 1.8f, false, NULL, 2000, 0, true);

                float DirX = aPermanentShadows[ClosestFire].Coors.x - aPermanentShadows[C].Coors.x;
                float DirY = aPermanentShadows[ClosestFire].Coors.y - aPermanentShadows[C].Coors.y;
                ClosestDist = 3.0f;
                ClosestFire = -1;
                for (Int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
                {
                    if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL ||
                        aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL)
                    {
                        float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                        if (Dist < ClosestDist &&
                            (aPermanentShadows[OtherFires].Coors.x - aPermanentShadows[C].Coors.x) * DirX +
                                    (aPermanentShadows[OtherFires].Coors.y - aPermanentShadows[C].Coors.y) * DirY <
                                0.0f)
                        {
                            ClosestDist = Dist;
                            ClosestFire = OtherFires;
                        }
                    }
                }

                if (ClosestFire >= 0)
                {
                    aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                    gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, 1.8f, false, NULL, 2000, 0, true);
                }
            }
        }

        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type == SHAD_TYPE_OIL_JUST_IGNITED)
                aPermanentShadows[C].Type = SHAD_TYPE_OIL_BURNING;
        }
    }
}

void CShadows::RemoveOilInArea(float MinX, float MaxX, float MinY, float MaxY)
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if ((aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL || aPermanentShadows[C].Type == SHAD_TYPE_OIL) &&
            aPermanentShadows[C].Coors.x > MinX && aPermanentShadows[C].Coors.x < MaxX &&
            aPermanentShadows[C].Coors.y > MinY && aPermanentShadows[C].Coors.y < MaxY)
        {
            aPermanentShadows[C].Type = SHAD_TYPE_NONE;
        }
    }
}

void CShadows::GunShotSetsOilOnFire(const CVector *pShotStart, const CVector *pShotEnd)
{
    float SmallestDist = 1.0f;
    Int32 NearestOilSlick = -1;
    CVector ShotStart = *pShotStart;
    CVector ShotEnd = *pShotEnd;

    ShotStart.z *= 0.27f;
    ShotEnd.z *= 0.27f;

    for (Int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL || aPermanentShadows[C].Type == SHAD_TYPE_OIL)
        {
            CVector OilCoors = aPermanentShadows[C].Coors;
            OilCoors.z *= 0.27f;
            float Dist = CCollision::DistToLine(&ShotStart, &ShotEnd, &OilCoors);
            if (Dist < SmallestDist)
            {
                SmallestDist = Dist;
                NearestOilSlick = C;
            }
        }
    }

    if (NearestOilSlick >= 0)
    {
        aPermanentShadows[NearestOilSlick].Type = SHAD_TYPE_OIL_BURNING;
        gFireManager.StartFire(aPermanentShadows[NearestOilSlick].Coors, 1.8f, false, NULL, 2000, 0, true);
    }
}

void CStaticShadow::Free()
{
    CPolyBunch *pCurrentBunch, *pOldEmptyBunchList;

    if (pFirstBunch)
    {
        pOldEmptyBunchList = CShadows::pEmptyBunchList;
        CShadows::pEmptyBunchList = pFirstBunch;
        pCurrentBunch = pFirstBunch;
        while (pCurrentBunch->pNext)
            pCurrentBunch = pCurrentBunch->pNext;
        pCurrentBunch->pNext = pOldEmptyBunchList;
    }
    pFirstBunch = NULL;
    ID = 0;
}

void CShadows::PrintDebugPoly(CVector *pVect1, CVector *pVect2, CVector *pVect3)
{
}

void CShadows::CalcPedShadowValues(CVector UnitVecToLight, float *pShadowFrontX, float *pShadowFrontY,
                                   float *pShadowSideX, float *pShadowSideY, float *pShadowDisplacementX,
                                   float *pShadowDisplacementY)
{
    *pShadowFrontX = -UnitVecToLight.x;
    *pShadowFrontY = -UnitVecToLight.y;
    const float Length = CMaths::Sqrt(*pShadowFrontX * *pShadowFrontX + *pShadowFrontY * *pShadowFrontY);
    *pShadowFrontX *= (Length + 1.0f) / Length;
    *pShadowFrontY *= (Length + 1.0f) / Length;
    *pShadowSideX = -UnitVecToLight.y / Length;
    *pShadowSideY = UnitVecToLight.x / Length;
    *pShadowDisplacementX = -UnitVecToLight.x;
    *pShadowDisplacementY = -UnitVecToLight.y;
    const float SHADOW_SCALE_FACTOR = 0.5f;
    *pShadowFrontX *= SHADOW_SCALE_FACTOR;
    *pShadowFrontY *= SHADOW_SCALE_FACTOR;
    *pShadowSideX *= SHADOW_SCALE_FACTOR;
    *pShadowSideY *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementX *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementY *= SHADOW_SCALE_FACTOR;
}

void CShadows::RenderExtraPlayerShadows()
{
    if (CTimeCycle::GetLightShadowStrength() != 0)
    {
        CVehicle *pVeh = FindPlayerVehicle(-1, false);
        if (pVeh)
        {
            if (pVeh->m_nModelIndex != MODEL_RCBANDIT && pVeh->GetVehicleAppearance() != APR_BIKE)
            {
                if (pVeh->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
                    pVeh->GetBaseVehicleType() != VEHICLE_TYPE_FAKE_PLANE &&
                    pVeh->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                {
                    for (int32 Light = 0; Light < CPointLights::NumLights; Light++)
                    {
                        if (CPointLights::aLights[Light].Type == CPointLights::PLTYPE_POINTLIGHT &&
                            CPointLights::aLights[Light].bCastsShadowFromPlayerCarAndPed)
                        {
                            if (CPointLights::aLights[Light].Red != 0.0f ||
                                CPointLights::aLights[Light].Green != 0.0f || CPointLights::aLights[Light].Blue != 0.0f)
                            {
                                CVector Diff = CPointLights::aLights[Light].Coors - FindPlayerCoors(-1);
                                const float Distance = Diff.Magnitude();
                                if (Distance < CPointLights::aLights[Light].Range)
                                {
                                    Int16 Darkness;
                                    if (Distance < CPointLights::aLights[Light].Range * 0.5f)
                                        Darkness = 5 * CTimeCycle::GetLightShadowStrength() / 8;
                                    else
                                        Darkness = (1.0f - (Distance * 2.0f - CPointLights::aLights[Light].Range) /
                                                               CPointLights::aLights[Light].Range) *
                                                   (5 * CTimeCycle::GetLightShadowStrength() / 8);

                                    Diff *= 1.0f / Distance;

                                    CVector ShadowPos = FindPlayerVehicle(-1, false)->GetPosition();
                                    ShadowPos.x -= Diff.x * 1.2f;
                                    ShadowPos.y -= Diff.y * 1.2f;

                                    const float ShadowLength =
                                        pVeh->GetColModel().GetBoundBoxMax().y - pVeh->GetColModel().GetBoundBoxMin().y;
                                    const float ShadowWidth =
                                        pVeh->GetColModel().GetBoundBoxMax().x - pVeh->GetColModel().GetBoundBoxMin().x;

                                    const float Displace = ShadowLength * 0.5f - pVeh->GetColModel().GetBoundBoxMax().y;
                                    ShadowPos.x -= Displace * pVeh->GetMatrix().GetForward().x;
                                    ShadowPos.y -= Displace * pVeh->GetMatrix().GetForward().y;

                                    if (pVeh->GetMatrix().GetUp().z > 0.0f)
                                    {
                                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos,
                                                                ShadowLength * 0.5f * pVeh->GetMatrix().GetForward().x,
                                                                ShadowLength * 0.5f * pVeh->GetMatrix().GetForward().y,
                                                                ShadowWidth * 0.5f * pVeh->GetMatrix().GetRight().x,
                                                                ShadowWidth * 0.5f * pVeh->GetMatrix().GetRight().y,
                                                                Darkness, 0, 0, 0, 4.5f, false, 1.0f, NULL, false);
                                    }
                                    else
                                    {
                                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos,
                                                                ShadowLength * 0.5f * pVeh->GetMatrix().GetForward().x,
                                                                ShadowLength * 0.5f * pVeh->GetMatrix().GetForward().y,
                                                                -(ShadowWidth * 0.5f * pVeh->GetMatrix().GetRight().x),
                                                                -(ShadowWidth * 0.5f * pVeh->GetMatrix().GetRight().y),
                                                                Darkness, 0, 0, 0, 4.5f, false, 1.0f, NULL, false);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void CShadows::TidyUpShadows()
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}

int32 RenderBuffer::IndicesToBeStored;
int32 RenderBuffer::VerticesToBeStored;

void RenderBuffer::ClearRenderBuffer()
{
    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

void RenderBuffer::StartStoring(int32 IndicesWeNeed, int32 VerticesWeNeed, RwImVertexIndex **ppIndex,
                                RwIm3DVertex **ppVertex)
{
    if (TempBufferIndicesStored + IndicesWeNeed >= TEMPBUFFERINDEXSIZE)
        RenderStuffInBuffer();
    if (TempBufferVerticesStored + VerticesWeNeed >= TEMPBUFFERVERTSIZE)
        RenderStuffInBuffer();
    *ppIndex = &TempBufferRenderIndexList[TempBufferIndicesStored];
    *ppVertex = &TempVertexBuffer.m_3d[TempBufferVerticesStored];
    IndicesToBeStored = IndicesWeNeed;
    VerticesToBeStored = VerticesWeNeed;
}

void RenderBuffer::StopStoring()
{
    for (int32 C = TempBufferIndicesStored; C < TempBufferIndicesStored + IndicesToBeStored; C++)
        TempBufferRenderIndexList[C] += TempBufferVerticesStored;
    TempBufferIndicesStored += IndicesToBeStored;
    TempBufferVerticesStored += VerticesToBeStored;
}

void RenderBuffer::RenderStuffInBuffer()
{
    if (TempBufferVerticesStored)
    {
        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }
    }
    else
    {
        if (RwIm3DTransform(TempVertexBuffer.m_3d, 1, NULL, rwIM3D_VERTEXUV))
        {
            RwImVertexIndex DeGenerate[3] = {0, 0, 0};
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, DeGenerate, 3);
            RwIm3DEnd();
        }
    }
    ClearRenderBuffer();
}

void CShadows::RenderIndicatorShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                     float ForwardY, float SideX, float SideY, Int16 Brightness)
{
    CVector SpriteCoors = *pCoors;
    float GroundZ;
    float DistX, DistY, Dist, ColourMult;
    UInt8 Red, Green, Blue;

    Int32 alpha = 255;  // the DWARF's const 255 (line 4446); passing it to the three markers is a guess
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.8f, COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.9f, COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY), COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
}

void CShadows::AffectColourWithLighting(uint8 shadowType, uint8 lightingMult, uint8 origR, uint8 origG, uint8 origB,
                                        uint8 *r, uint8 *g, uint8 *b)
{
    float colMult;
    if (shadowType == SHAD_TYPE_ADDITIVE)
        colMult = 1.0f;
    else
    {
        float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
        dayNightLightingMult = dayNightLightingMult * 0.6f + 0.4f;
        float polyLightingMult = CColTriangle::CalculateLighting(lightingMult, 0.5f);
        polyLightingMult = polyLightingMult * 0.7f + 0.3f;
        colMult = MIN(dayNightLightingMult, polyLightingMult);
    }
    *r = origR * colMult;
    *g = origG * colMult;
    *b = origB * colMult;
}
