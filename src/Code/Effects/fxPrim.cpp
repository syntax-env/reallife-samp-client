#include "fxPrim.h"

#include "../../RWMBR/SDK/src/plcore/baimmedi.h"

#include <stddef.h>

RwBlendFunction g_blendFunctions[11] = {
    rwBLENDZERO,      rwBLENDONE,          rwBLENDSRCCOLOR,    rwBLENDINVSRCCOLOR,
    rwBLENDSRCALPHA,  rwBLENDINVSRCALPHA,  rwBLENDDESTALPHA,   rwBLENDINVDESTALPHA,
    rwBLENDDESTCOLOR, rwBLENDINVDESTCOLOR, rwBLENDSRCALPHASAT,
};

FxPrimBP_c::FxPrimBP_c()
{
    m_texturePtr = m_texturePtr2 = m_texturePtr3 = m_texturePtr4 = NULL;
}

FxPrimBP_c::~FxPrimBP_c()
{
    if (m_texturePtr)
    {
        RwTextureDestroy(m_texturePtr);
        m_texturePtr = NULL;
    }

    if (m_texturePtr2)
    {
        RwTextureDestroy(m_texturePtr2);
        m_texturePtr2 = NULL;
    }

    if (m_texturePtr3)
    {
        RwTextureDestroy(m_texturePtr3);
        m_texturePtr3 = NULL;
    }
    // original bug: m_texturePtr4 (the fourth animation frame, FxEmitterBP_c's) is never destroyed
}

void FxPrimBP_c::GetRWMatrix(RwMatrix *mat)
{
    if (m_matVals_i16 == NULL)
    {
        mat->right.x = 1.0f;
        RwMatrixGetRight(mat)->y = 0.0f;
        mat->right.z = 0.0f;
        mat->up.x = 0.0f;
        RwMatrixGetUp(mat)->y = 1.0f;
        mat->up.z = 0.0f;
        mat->at.x = 0.0f;
        RwMatrixGetAt(mat)->y = 0.0f;
        mat->at.z = 1.0f;
        mat->pos.x = 0.0f;
        RwMatrixGetPos(mat)->y = 0.0f;
        RwMatrixGetPos(mat)->z = 0.0f;
    }
    else
    {
        mat->right.x = m_matVals_i16[0] / FX_PRIM_MATRIX_SCALE;
        mat->right.y = m_matVals_i16[1] / FX_PRIM_MATRIX_SCALE;
        mat->right.z = m_matVals_i16[2] / FX_PRIM_MATRIX_SCALE;

        mat->up.x = m_matVals_i16[3] / FX_PRIM_MATRIX_SCALE;
        mat->up.y = m_matVals_i16[4] / FX_PRIM_MATRIX_SCALE;
        mat->up.z = m_matVals_i16[5] / FX_PRIM_MATRIX_SCALE;

        mat->at.x = m_matVals_i16[6] / FX_PRIM_MATRIX_SCALE;
        mat->at.y = m_matVals_i16[7] / FX_PRIM_MATRIX_SCALE;
        mat->at.z = m_matVals_i16[8] / FX_PRIM_MATRIX_SCALE;

        mat->pos.x = m_matVals_i16[9] / FX_PRIM_MATRIX_SCALE;
        mat->pos.y = m_matVals_i16[10] / FX_PRIM_MATRIX_SCALE;
        mat->pos.z = m_matVals_i16[11] / FX_PRIM_MATRIX_SCALE;
    }
}

FxPrim_c::FxPrim_c()
{
    m_bpPtr = NULL;
    m_fxSysPtr = NULL;
    m_enabled = true;
}

FxPrim_c::~FxPrim_c()
{
    m_bpPtr = NULL;
    m_fxSysPtr = NULL;
}

void FxPrim_c::Enable(bool8 on)
{
    m_enabled = on;
}
