// OSWrapper/OS_AND/ANDSystem.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <jni.h>
#include <string.h>
#include "OSWrapper/OS_BASE/OS/OSSystem.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_thread/nv_thread.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_event/nv_event.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_syscaps/nv_syscaps.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_media/war_media.h"

OSDeviceChip deviceChip = OSDC_UnknownAndroid;
OSDeviceForm deviceForm = OSDF_Phone;
OSDefinedDevice definedDevice = OSDD_UndefinedAndroid;

void AND_SystemInitialize()
{
    NvSysCaps tmpcaps;
    nvGetSystemCapabilities(&tmpcaps, true);
    if (!tmpcaps.cpu_is_tegra)
        deviceChip = OSDC_UnknownAndroid;
    else if (!tmpcaps.cpu_is_t3plus)
        deviceChip = OSDC_Tegra2;
    else if (tmpcaps.cpu_is_tng)
        deviceChip = OSDC_Tegra4;
    else
        deviceChip = OSDC_Tegra3;

    int val = AND_DeviceType();
    deviceForm = (OSDeviceForm)(val & 1);  // bit 0: OSDF_Phone if set, else OSDF_Tablet

    const char *manufacturer = OS_SystemGetBuildinfo(0);
    const char *product = OS_SystemGetBuildinfo(1);
    const char *model = OS_SystemGetBuildinfo(2);
    const char *hardware = OS_SystemGetBuildinfo(3);  // "UNKNOWN": OS_SystemGetBuildinfo takes 0 to 2

    if (strcasecmp(manufacturer, "Amazon") == 0 && strlen(model) > 2)
    {
        if (strcasecmp(model, "Kindle Fire") == 0 || (model[0] == 'K' && model[1] == 'F'))
            definedDevice = OSDD_KindleFire;
        else if (model[0] == 'A' && model[1] == 'F' && model[2] == 'T')
            definedDevice = OSDD_FireTV;
        else if (model[0] == 'S' && model[1] == 'D')
        {
            definedDevice = OSDD_FirePhone;
            deviceChip = OSDC_AmazonFire;
        }
        else
            definedDevice = OSDD_UndefinedAndroid;
    }
    else if (strcasecmp(manufacturer, "NVIDIA") == 0)
    {
        definedDevice = OSDD_UndefinedAndroid;
        bool x1 = strstr(product, "foster") != NULL;
        if (x1)
            deviceChip = OSDC_TegraX1;
    }
    else
        definedDevice = OSDD_UndefinedAndroid;
}

OSDeviceChip OS_SystemChip()
{
    return deviceChip;
}

OSDeviceForm OS_SystemForm()
{
    return deviceForm;
}

OSDefinedDevice OS_SystemDevice()
{
    return definedDevice;
}

int OS_SystemVersion()
{
    return 10;
}

int OS_GetDeviceInfo(int index)
{
    return AND_GetDeviceInfo(index);
}

const char *OS_SystemGetDeviceID()
{
    return AND_GetDeviceID();
}

const char *OS_SystemGetBuildinfo(int index)
{
    if (index < 0 || index > 2)
        return "UNKNOWN";
    return AND_GetAndroidBuildinfo(index);
}

const char *OS_SystemGetAppId()
{
    return AND_GetAppId();
}

bool OS_DeviceIsTV()
{
    return AND_DeviceIsTV();
}
