#include "PC_GrassRenderer.h"
#include "../Core/General.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../../RWMBR/SDK/src/baframe.h"
#include "../../RWMBR/SDK/src/batextur.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/world/baclump.h"
#include "../../RWMBR/SDK/world/bageomet.h"
#include "../../RWMBR/SDK/world/bamateri.h"
#include <string.h>

CVector CGrassRenderer::m_vecCameraPos;
float CGrassRenderer::m_windBending;
float CGrassRenderer::m_closeDist;
float CGrassRenderer::m_farDist = 10.0f;

static CPPTriPlantBuffer PPTriPlantBuffer;

static RwTexture *_pPlantTexture;

CGrassRenderer::CGrassRenderer()
{
}

CGrassRenderer::~CGrassRenderer()
{
}

void CGrassRenderer::Shutdown()
{
}

void CGrassRenderer::SetCurrentScanCode(uint16 currScanCode)
{
}

void CGrassRenderer::AddTriPlant(PPTriPlant *pSrcPlant, uint32 ePlantModelSet)
{
    PPTriPlantBuffer.ChangeCurrentPlantModelsSet(ePlantModelSet);

    PPTriPlant *pDstPlant = PPTriPlantBuffer.GetPPTriPlantPtr(1);

    *pDstPlant = *pSrcPlant;

    PPTriPlantBuffer.IncreaseBufferIndex(ePlantModelSet, 1);
}

void CGrassRenderer::FlushTriPlantBuffer()
{
    PPTriPlantBuffer.Flush();
}

bool8 CGrassRenderer::SetPlantModelsTab(uint32 index, RpAtomic **plantModels)
{
    return PPTriPlantBuffer.SetPlantModelsTab(index, plantModels);
}

RpAtomic **CGrassRenderer::GetPlantModelsTab(uint32 index)
{
    return PPTriPlantBuffer.GetPlantModelsTab(index);
}

void CGrassRenderer::SetGlobalCameraPos(const CVector &camPos)
{
    m_vecCameraPos = camPos;
}

void CGrassRenderer::SetCloseFarAlphaDist(float closeDist, float farDist)
{
    m_closeDist = closeDist;
    m_farDist = farDist;
}

void CGrassRenderer::SetGlobalWindBending(float bending)
{
    m_windBending = bending;
}

static RpMaterial *setMatColourAndTextureCB(RpMaterial *pMat, void *pData)
{
    RwRGBA *pCol = (RwRGBA *)pData;

    pMat->color = *pCol;

    RwTexture *pOldTexture = pMat->texture;
    if (pOldTexture != _pPlantTexture)
    {
        RpMaterialSetTexture(pMat, _pPlantTexture);
    }

    return pMat;
}

static void SetMaterialColourAndTexture(RpAtomic *pAtomic, RwRGBA color, RwTexture *pTexture)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    _pPlantTexture = pTexture;

    RpGeometryForAllMaterials(pGeom, setMatColourAndTextureCB, &color);
}

RwBool CGrassRenderer::DrawTriPlants(PPTriPlant *triPlants, RwInt32 numTriPlants, RpAtomic **plantModelsTab,
                                     RwMatrix *pLTM)
{
    int32 TriIdx;

    for (TriIdx = 0; TriIdx < numTriPlants; TriIdx++)
    {
        PPTriPlant *pCurrTriPlant = &triPlants[TriIdx];

        const CVector *v1 = &pCurrTriPlant->V1;
        const CVector *v2 = &pCurrTriPlant->V2;
        const CVector *v3 = &pCurrTriPlant->V3;

        CVector diff = pCurrTriPlant->center - m_vecCameraPos;
        const float dist = diff.Magnitude();

        float farDist = 0.0f;
        if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        {
            farDist = m_farDist;
        }
        else
        {
            farDist = m_farDist * 0.5f;
        }

        const float farFadeLimit = farDist + 20.0f;

        if (dist > farFadeLimit)
            continue;

        RpAtomic *pAtomic = plantModelsTab[pCurrTriPlant->model_id];

        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

        RwMatrix *pRwMatrix = RwFrameGetMatrix(pFrame);

        CGeneral::SetRandomSeed(pCurrTriPlant->seed);

        RwRGBA PCcolour;
        const uint8 srcAlpha = pCurrTriPlant->color.alpha;
        if (dist < farDist)
        {
            PCcolour.alpha = srcAlpha;
        }
        else
        {
            int32 alpha = CMaths::Floor((farFadeLimit - dist) / 20.0f * srcAlpha);
            alpha = CMaths::Min(alpha, 255.0f);
            alpha = CMaths::Max(alpha, 0.0f);
            PCcolour.alpha = alpha;
        }

        const int16 intensityVar = pCurrTriPlant->intensity_var;
        uint16 intensity = pCurrTriPlant->intensity;
        intensity = CMaths::Min(intensity, 255.0f);

        PCcolour.red = (pCurrTriPlant->color.red * intensity) >> 8;
        PCcolour.green = (pCurrTriPlant->color.green * intensity) >> 8;
        PCcolour.blue = (pCurrTriPlant->color.blue * intensity) >> 8;

        SetMaterialColourAndTexture(pAtomic, PCcolour, pCurrTriPlant->texture_ptr);

        const int32 count = pCurrTriPlant->num_plants;
        for (int32 i = 0; i < count; i++)
        {
            const float s = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            const float t = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            CVector posPlant;
            GenPointInTriangle(&posPlant, v1, v2, v3, s, t);

            CVector diff = posPlant - m_vecCameraPos;
            const float dist = diff.Magnitude();

            const float nearFadeLimit = m_closeDist - 2.0f;
            if (dist < nearFadeLimit)
            {
                // too close to draw: still use up the three numbers a drawn plant takes (its XY and Z scales and its
                // bending), so the plants after it come out the same whether or not this one is drawn
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                continue;
            }

            RwFrameTranslate(pFrame, &posPlant, rwCOMBINEREPLACE);

            const float variationXY = pCurrTriPlant->scale_var_xy;
            const float scaleXY = pCurrTriPlant->scale.x + variationXY * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            pRwMatrix->right.x *= scaleXY;
            pRwMatrix->up.y *= scaleXY;

            const float variationZ = pCurrTriPlant->scale_var_z;
            const float scaleZ = pCurrTriPlant->scale.y + variationZ * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            pRwMatrix->at.z *= scaleZ;

            const float variationBend = pCurrTriPlant->wind_bend_var;
            const float bending = (1.0f + variationBend * CGeneral::GetRandomNumberInRange(0.0f, 1.0f)) *
                                  (m_windBending * pCurrTriPlant->wind_bend_scale);
            pRwMatrix->at.x = bending;
            pRwMatrix->at.y = bending;

            RwMatrixUpdate(pRwMatrix);

            RpAtomicRender(pAtomic);
        }
    }

    return TRUE;
}

CPPTriPlantBuffer::CPPTriPlantBuffer()
{
    m_currentIndex = 0;
    SetPlantModelsSet(PPPLANTBUF_MODEL_SET0);

    for (int32 i = 0; i < 4; i++)
        m_pPlantModelsTab[i] = NULL;
}

CPPTriPlantBuffer::~CPPTriPlantBuffer()
{
}

void CPPTriPlantBuffer::Flush()
{
    if (m_currentIndex > 0)
    {
        RpAtomic **plantModels = NULL;

        switch (m_plantModelsSet)
        {
        case PPPLANTBUF_MODEL_SET0:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET0];
            break;
        case PPPLANTBUF_MODEL_SET1:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET1];
            break;
        case PPPLANTBUF_MODEL_SET2:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET2];
            break;
        case PPPLANTBUF_MODEL_SET3:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET3];
            break;
        }

        const uint32 nextSeed = CGeneral::GetRandomNumber();

        CGrassRenderer::DrawTriPlants(m_Buffer, m_currentIndex, plantModels, NULL);
        m_currentIndex = 0;

        CGeneral::SetRandomSeed(nextSeed);
    }
}

PPTriPlant *CPPTriPlantBuffer::GetPPTriPlantPtr(int32 amountToAdd)
{
    if (m_currentIndex > 0 && m_currentIndex + amountToAdd > PPTRIPLANT_BUFFER_SIZE)
        Flush();

    return &m_Buffer[m_currentIndex];
}

void CPPTriPlantBuffer::ChangeCurrentPlantModelsSet(int32 newSet)
{
    if (GetPlantModelsSet() != newSet)
    {
        Flush();
        SetPlantModelsSet(newSet);
    }
}

void CPPTriPlantBuffer::IncreaseBufferIndex(int32 pipeMode, int32 amount)
{
    if (GetPlantModelsSet() != pipeMode)
        return;

    m_currentIndex += amount;
    if (m_currentIndex >= PPTRIPLANT_BUFFER_SIZE)
        Flush();
}

bool8 CPPTriPlantBuffer::SetPlantModelsTab(uint32 index, RpAtomic **pPlantModels)
{
    if (index > 3)
        return false;

    m_pPlantModelsTab[index] = pPlantModels;
    return true;
}

RpAtomic **CPPTriPlantBuffer::GetPlantModelsTab(uint32 index)
{
    if (index > 3)
        return NULL;

    RpAtomic **plantModels = m_pPlantModelsTab[index];
    return plantModels;
}
