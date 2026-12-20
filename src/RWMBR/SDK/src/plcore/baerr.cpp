#include "baerr.h"
#include "balibtyp.h"
#include "batype.h"

#include <stdarg.h>

#define RWERRORGLOBAL(var) (RWPLUGINOFFSET(rwErrorGlobals, RwEngineInstance, errorModule.globalsOffset)->var)

static RwModuleInfo errorModule;

void *_rwErrorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    errorModule.globalsOffset = offset;
    errorModule.numInstances++;

    RWERRORGLOBAL(errorCode.pluginID) = 0;
    RWERRORGLOBAL(errorCode.errorCode) = E_RW_NOERROR;

    return instance;
}

void *_rwErrorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    errorModule.numInstances--;

    return instance;
}

RwError *RwErrorSet(RwError *code)
{
    // only the first error is kept, until RwErrorGet clears it; negative codes are the core's (plugin ID 0)
    if (RWERRORGLOBAL(errorCode.pluginID) == 0 && RWERRORGLOBAL(errorCode.errorCode) == E_RW_NOERROR)
    {
        if (code->errorCode < 0)
        {
            RWERRORGLOBAL(errorCode.pluginID) = 0;
        }
        else
        {
            RWERRORGLOBAL(errorCode.pluginID) = code->pluginID;
        }

        RWERRORGLOBAL(errorCode.errorCode) = code->errorCode;
    }

    return code;
}

RwError *RwErrorGet(RwError *code)
{
    *code = RWERRORGLOBAL(errorCode);

    RWERRORGLOBAL(errorCode.pluginID) = 0;
    RWERRORGLOBAL(errorCode.errorCode) = E_RW_NOERROR;

    return code;
}

RwInt32 _rwerror(RwInt32 code, ...)
{
    va_list ap;  // unused: this build keeps only the code, not its arguments

    return code;
}
