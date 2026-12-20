#include "p2renderstate.h"
#include "bapipe.h"
#include "../../plcore/baerr.h"
#include "../../../../../Code/Renderer/color.h"

RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
        {
            *rsvp = RXPIPELINEGLOBAL(defaultRenderState);
        }
        else if (rsvp != &RXPIPELINEGLOBAL(defaultRenderState))
        {
            // before the engine starts, only the default vector itself can be set (_rxPipelineOpen does)
            RWERROR((E_RW_PLUGINNOTINIT));
            return NULL;
        }
        else
        {
            CRGBA OpaqueWhite(255, 255, 255, 255);

            rsvp->Flags =
                rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE | rxRENDERSTATEFLAG_ZTESTENABLE | rxRENDERSTATEFLAG_ZWRITEENABLE;
            rsvp->ShadeMode = rwSHADEMODEGOURAUD;
            rsvp->SrcBlend = rwBLENDSRCALPHA;
            rsvp->DestBlend = rwBLENDINVSRCALPHA;
            rsvp->TextureRaster = NULL;
            rsvp->AddressModeU = rwTEXTUREADDRESSWRAP;
            rsvp->AddressModeV = rwTEXTUREADDRESSWRAP;
            rsvp->FilterMode = rwFILTERLINEAR;
            rsvp->BorderColor = OpaqueWhite;
            rsvp->FogType = rwFOGTYPENAFOGTYPE;
            rsvp->FogColor = OpaqueWhite;
        }
    }
    else
    {
        RWERROR((E_RW_NULLP));
        return NULL;
    }

    return rsvp;
}

const RxRenderStateVector *RxRenderStateVectorGetDefaultRenderStateVector()
{
    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
    {
        return &RXPIPELINEGLOBAL(defaultRenderState);
    }

    RWERROR((E_RW_PLUGINNOTINIT));
    return NULL;
}

RxRenderStateVector *RxRenderStateVectorCreate(RwBool current)
{
    RxRenderStateVector *NewVector;

    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
    {
        NewVector = (RxRenderStateVector *)RwMalloc(sizeof(RxRenderStateVector), 0);

        if (NewVector != NULL)
        {
            if (current)
            {
                if (!RxRenderStateVectorLoadDriverState(NewVector))
                {
                    // original bug: NewVector is still returned after this frees it
                    RxRenderStateVectorDestroy(NewVector);
                }
            }
            else
            {
                *NewVector = RXPIPELINEGLOBAL(defaultRenderState);
            }
        }
        else
        {
            RWERROR((E_RW_NOMEM, sizeof(RxRenderStateVector)));
            return NULL;
        }
    }
    else
    {
        RWERROR((E_RW_PLUGINNOTINIT));
        return NULL;
    }

    return NewVector;
}

void RxRenderStateVectorDestroy(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        RwFree(rsvp);
    }
    else
    {
        RWERROR((E_RW_NULLP));
    }
}

RxRenderStateVector *RxRenderStateVectorLoadDriverState(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        RwBool flag;

        rsvp->Flags = 0;

        RwRenderStateGet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE;
        RwRenderStateGet(rwRENDERSTATEZTESTENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_ZTESTENABLE;
        RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_ZWRITEENABLE;
        RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_VERTEXALPHAENABLE;

        RwRenderStateGet(rwRENDERSTATESHADEMODE, (void *)&rsvp->ShadeMode);
        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&rsvp->SrcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&rsvp->DestBlend);
        RwRenderStateGet(rwRENDERSTATETEXTURERASTER, (void *)&rsvp->TextureRaster);
        if (RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, (void *)&rsvp->AddressModeU))
        {
            rsvp->AddressModeV = rsvp->AddressModeU;
        }
        RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, (void *)&rsvp->FilterMode);
        RwRenderStateGet(rwRENDERSTATEBORDERCOLOR, (void *)&rsvp->BorderColor);
        RwRenderStateGet(rwRENDERSTATEFOGTYPE, (void *)&rsvp->FogType);
        RwRenderStateGet(rwRENDERSTATEFOGCOLOR, (void *)&rsvp->FogColor);
    }
    else
    {
        RWERROR((E_RW_NULLP));
        return NULL;
    }

    return rsvp;
}
