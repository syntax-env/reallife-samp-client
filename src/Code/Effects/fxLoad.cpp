#include "fxManager.h"
#include "fxEmitter.h"
#include "fxInfo.h"
#include "fxInterp.h"
#include "fxPrim.h"
#include "fxSystem.h"
#include "../Core/KeyGen.h"
#include "../RwStuff/TxdStore.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/batextur.h"

#include <stdio.h>
#include <string.h>

u_native OpenFile(const char *pFilename, const char *pReadString);
bool8 ReadLine(u_native id, char *pLine, int32 maxLen);
int32 CloseFile(u_native id);

// names ours, not the original's (unconfirmed)
// The size of the line buffers the loaders read the file into
#define FX_LOAD_LINE_SIZE 256

bool8 FxManager_c::LoadFxProject(char *filename)
{
    char txdFilename[128];

    strcpy(txdFilename, filename);
    int32 len = strlen(txdFilename);

    // "effects.fxp" becomes "effects.txd", then (the PC version's name, written over it) "effectsPC.txd"
    txdFilename[len - 3] = 't';
    txdFilename[len - 2] = 'x';
    txdFilename[len - 1] = 'd';

    txdFilename[len - 4] = 'P';
    txdFilename[len - 3] = 'C';
    txdFilename[len - 2] = '.';
    txdFilename[len - 1] = 't';
    txdFilename[len] = 'x';
    txdFilename[len + 1] = 'd';
    txdFilename[len + 2] = '\0';

    m_txdIndex = CTxdStore::AddTxdSlot("fx", "txd", false);
    CTxdStore::LoadTxd(m_txdIndex, txdFilename);
    CTxdStore::AddRef(m_txdIndex);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(m_txdIndex, NULL);

    u_native fileId = OpenFile(filename, "r");
    if (fileId == 0)
        return false;

    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s", charBuff);

    while (true)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        if (strcmp(charBuff, "FX_SYSTEM_DATA:") == 0)
            LoadFxSystemBP(filename, fileId);
        else
            break;
    }

    CloseFile(fileId);

    CTxdStore::PopCurrentTxd();

    m_fxMemPool.Optimise();

    return true;
}

FxSystemBP_c *FxManager_c::LoadFxSystemBP(char *filename, u_native fileId)
{
    FxSystemBP_c *fxSysBPPtr;
    int32 version;
    char lineBuff[FX_LOAD_LINE_SIZE];

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%d", &version);

    fxSysBPPtr = new FxSystemBP_c;
    fxSysBPPtr->Load(filename, fileId, version);

    m_fxSystemBPList.AddItem(fxSysBPPtr);

    return fxSysBPPtr;
}

bool8 FxSystemBP_c::Load(char *filename, u_native fileId, int32 version)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[32];
    char nameBuff[128];
    char nameBuff2[32];
    int32 intVar;
    float floatVar;

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);

    if (version > 100)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %s", charBuff, nameBuff);
    }

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %s", charBuff, nameBuff2);
    m_hashName = CKeyGen::GetUppercaseKey(nameBuff2);

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %f", charBuff, &m_length);

    if (version > 105)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %f", charBuff, &m_loopIntervalMin);
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %f", charBuff, &m_loopIntervalMax);
    }
    else
    {
        m_loopIntervalMin = 0.0f;
        m_loopIntervalMax = 0.0f;
    }

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_playMode = intVar;

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %f", charBuff, &floatVar);
    m_cullDist_ui16 = floatVar * FX_SYSTEM_CULL_DIST_SCALE;

    if (version > 103)
    {
        RwV3d center;
        float radius;

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %f %f %f %f", charBuff, &center.x, &center.y, &center.z, &radius);

        m_boundingSphere = NULL;
        SetBoundingSphere(&center, radius);
    }

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_numFxPrimBPs = intVar;

    m_fxPrimBPPtrs = (FxPrimBP_c **)g_fxMan.m_fxMemPool.GetMem(m_numFxPrimBPs * sizeof(FxPrimBP_c *), 4);

    FxName32_t textureInfo[8][4];

    for (int32 i = 0; i < m_numFxPrimBPs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        if (strcmp(charBuff, "FX_PRIM_EMITTER_DATA:") == 0)
        {
            m_fxPrimBPPtrs[i] = new FxEmitterBP_c;
            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasFlatFxInfo = false;
            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasHeatHazeFxInfo = false;

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            m_fxPrimBPPtrs[i]->Load(fileId, version, textureInfo[i]);

            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasFlatFxInfo =
                ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->IsFxInfoPresent(FX_INFO_FLAT_DATA);
            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasHeatHazeFxInfo =
                ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->IsFxInfoPresent(FX_INFO_HEATHAZE_DATA);
        }
    }

    if (version > 107)
    {
        int32 omit;

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &omit);
    }

    if (version > 108)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %s", charBuff, nameBuff);
    }

    for (int32 i = 0; i < m_numFxPrimBPs; i++)
        m_fxPrimBPPtrs[i]->LoadTextures(textureInfo[i], version);

    return false;
}

bool8 FxEmitterBP_c::LoadTextures(FxName32_t *textureInfo, int32 version)
{
    char maskName[64];

    sprintf(maskName, "%sm", textureInfo[0].txt);
    m_texturePtr = RwTextureRead(textureInfo[0].txt, maskName);
    if (m_texturePtr == NULL)
        m_texturePtr = RwTextureRead(textureInfo[0].txt, NULL);

    if (version > 101)
    {
        if (strcmp(textureInfo[1].txt, "NULL") != 0)
        {
            sprintf(maskName, "%sm", textureInfo[1].txt);
            m_texturePtr2 = RwTextureRead(textureInfo[1].txt, maskName);
            if (m_texturePtr2 == NULL)
                m_texturePtr2 = RwTextureRead(textureInfo[1].txt, NULL);
        }

        if (strcmp(textureInfo[2].txt, "NULL") != 0)
        {
            sprintf(maskName, "%sm", textureInfo[2].txt);
            m_texturePtr3 = RwTextureRead(textureInfo[2].txt, maskName);
            if (m_texturePtr3 == NULL)
                m_texturePtr3 = RwTextureRead(textureInfo[2].txt, NULL);
        }

        if (strcmp(textureInfo[3].txt, "NULL") != 0)
        {
            sprintf(maskName, "%sm", textureInfo[3].txt);
            m_texturePtr4 = RwTextureRead(textureInfo[3].txt, maskName);
            if (m_texturePtr4 == NULL)
                m_texturePtr4 = RwTextureRead(textureInfo[3].txt, NULL);
        }
    }

    return true;
}

bool8 FxEmitterBP_c::Load(u_native fileId, int32 version, FxName32_t *textureInfo)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];
    float floatVar;

    FxPrimBP_c::Load(fileId, version, textureInfo);

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %f", charBuff, &floatVar);
    m_lodStart_ui16 = floatVar * FX_EMITTER_LOD_SCALE;

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %f", charBuff, &floatVar);
    m_lodEnd_ui16 = floatVar * FX_EMITTER_LOD_SCALE;

    return true;
}

bool8 FxPrimBP_c::Load(u_native fileId, int32 version, FxName32_t *textureInfo)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];
    int32 intVar;
    float matTemp[12];

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s", charBuff);

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %s", charBuff, charBuff);

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %f %f %f %f %f %f %f %f %f %f %f %f", charBuff, &matTemp[0], &matTemp[1], &matTemp[2],
           &matTemp[3], &matTemp[4], &matTemp[5], &matTemp[6], &matTemp[7], &matTemp[8], &matTemp[9], &matTemp[10],
           &matTemp[11]);

    if (matTemp[0] == 1.0f && matTemp[1] == 0.0f && matTemp[2] == 0.0f && matTemp[3] == 0.0f && matTemp[4] == 1.0f &&
        matTemp[5] == 0.0f && matTemp[6] == 0.0f && matTemp[7] == 0.0f && matTemp[8] == 1.0f && matTemp[9] == 0.0f &&
        matTemp[10] == 0.0f && matTemp[11] == 0.0f)
    {
        m_matVals_i16 = NULL;
    }
    else
    {
        m_matVals_i16 = (int16 *)g_fxMan.m_fxMemPool.GetMem(12 * sizeof(int16), 2);

        for (int32 i = 0; i < 12; i++)
            m_matVals_i16[i] = matTemp[i] * FX_PRIM_MATRIX_SCALE;
    }

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %s", charBuff, textureInfo[0].txt);

    if (version > 101)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %s", charBuff, textureInfo[1].txt);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %s", charBuff, textureInfo[2].txt);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %s", charBuff, textureInfo[3].txt);
    }

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_alphaOn = intVar;

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_srcBlendId = intVar;

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_dstBlendId = intVar;

    m_fxInfoMan.Load(fileId, version);

    return true;
}

void FxInfoManager_c::Load(u_native fileId, int32 version)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];
    int32 i;

    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
    sscanf(lineBuff, "%s %d", charBuff, &m_numFxInfos);

    m_movementOffset = -1;
    m_renderOffset = -1;

    m_fxInfoPtrs = (FxInfo_c **)g_fxMan.m_fxMemPool.GetMem(m_numFxInfos * sizeof(FxInfo_c *), 4);

    for (i = 0; i < m_numFxInfos; i++)
    {
        int32 timeMode = 1;

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        if (strcmp(charBuff, "FX_INFO_EMRATE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMRATE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMSIZE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMSIZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMSPEED_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMSPEED_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMDIR_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMDIR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMANGLE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMANGLE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMLIFE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMLIFE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMPOS_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMPOS_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMWEATHER_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMWEATHER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_EMROTATION_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMROTATION_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_NOISE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_NOISE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_FORCE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FORCE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_FRICTION_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FRICTION_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_ATTRACTPT_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ATTRACTPT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_ATTRACTLINE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ATTRACTLINE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_GROUNDCOLLIDE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_GROUNDCOLLIDE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_WIND_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_WIND_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_JITTER_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_JITTER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_ROTSPEED_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ROTSPEED_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_FLOAT_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FLOAT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_UNDERWATER_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_UNDERWATER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOUR_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOUR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_SIZE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SIZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_SPRITERECT_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SPRITERECT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_HEATHAZE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_HEATHAZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_TRAIL_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_TRAIL_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_FLAT_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FLAT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_DIR_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_DIR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_ANIMTEX_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ANIMTEX_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOURRANGE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOURRANGE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_SELFLIT_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SELFLIT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOURBRIGHT_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOURBRIGHT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }
        else if (strcmp(charBuff, "FX_INFO_SMOKE_DATA:") == 0)
        {
            if (version > 0)
            {
                ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SMOKE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        }

        m_fxInfoPtrs[i]->m_timeModeParticle = timeMode;

        if (m_fxInfoPtrs[i]->m_type & FX_INFO_EMISSION_GROUP)
        {
        }
        else if (m_fxInfoPtrs[i]->m_type & FX_INFO_MOVEMENT_GROUP)
        {
            if (m_movementOffset == -1)
                m_movementOffset = i;
        }
        else if (m_fxInfoPtrs[i]->m_type & FX_INFO_RENDER_GROUPS)
        {
            if (m_renderOffset == -1)
                m_renderOffset = i;
        }
    }

    if (m_renderOffset == -1)
        m_renderOffset = m_numFxInfos;

    if (m_movementOffset == -1)
        m_movementOffset = m_renderOffset;
}

void FxInterpInfoFloat_c::Load(u_native fileId)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (float *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(float), 4);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_INTERP_TIME_SCALE;

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &m_keys[i][j]);
        }
    }
}

void FxInterpInfoU255_c::Load(u_native fileId)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_INTERP_TIME_SCALE;

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_keys[i][j] = floatVar * FX_INTERP_U255_SCALE;
        }
    }
}

void FxInterpInfo32_c::Load(u_native fileId)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (int16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(int16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_INTERP_TIME_SCALE;

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_keys[i][j] = floatVar * FX_INTERP_32_SCALE;
        }
    }
}

void FxInterpInfo255_c::Load(u_native fileId)
{
    char lineBuff[FX_LOAD_LINE_SIZE];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (int16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(int16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_INTERP_TIME_SCALE;

            ReadLine(fileId, lineBuff, FX_LOAD_LINE_SIZE);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_keys[i][j] = floatVar * FX_INTERP_255_SCALE;
        }
    }
}
