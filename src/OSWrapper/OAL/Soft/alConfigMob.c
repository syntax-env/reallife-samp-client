// OSWrapper/OAL/Soft/alConfigMob.c: War Drum's configuration for OpenAL Soft. Part of the Code/Android/OpenALSoftInt.c
// unity build (thirdparty/openal-soft-1.15.1/OpenALSoftInt.c, docs/third-party.md), the only part of it that's
// decompiled and counted (Platform, OpenAL/alConfigMob.c): no public source. In place of alsoftrc files, the game
// hands OpenAL Soft a list of key/value pairs (alSetConfigMOB), which the game's alcConfig.c and ALc.c read through
// these functions.
#include <string.h>

#include "alConfigMob.h"

// a configuration option's block and key, as alsoftrc names them
typedef struct
{
    const char *block;
    const char *key;
} MOB_BlockKeyPair;

typedef struct MOB_ConfigGlobals
{
    const MOB_ConfigKeyValue *keyValues;
} MOB_ConfigGlobals;

MOB_ConfigGlobals g_mob_configGlobals;

// indexed by MOB_ConfigKey
const MOB_BlockKeyPair g_ex_configPairs[] = {
    {"", NULL},
    {"root", "disable_cpu_exts"},
    {"root", "rt_prio"},
    {"root", "resampler"},
    {"root", "trap_al_error"},
    {"root", "trap_alc_error"},
    {"root", "drivers"},
    {"root", "default_reverb"},
    {"root", "sends"},
    {"root", "frequency"},
    {"root", "hrtf"},
    {"root", "wide_stereo"},
    {"root", "channels"},
    {"root", "sample_type"},
    {"root", "periods"},
    {"root", "period_size"},
    {"root", "sources"},
    {"root", "slots"},
    {"root", "cf_level"},
    {"root", "hrtf_tables"},
    {"root", "layout"},
    {"root", "layout_stereo"},
    {"root", "layout_quad"},
    {"root", "layout_surround51"},
    {"root", "layout_side51"},
    {"root", "layout_surround61"},
    {"root", "layout_surround71"},
    {"reverb", "boost"},
    {"reverb", "emulate_eax"},
    {"wave", "file"},
};

void alSetConfigMOB(const MOB_ConfigKeyValue *keyValues)
{
    g_mob_configGlobals.keyValues = keyValues;
}

void MOB_ReadALConfig(void)
{
}

void MOB_FreeALConfig(void)
{
}

int MOB_ConfigGetEnumByName(const char *blockName, const char *keyName)
{
    const int arrayLength = sizeof(g_ex_configPairs) / sizeof(g_ex_configPairs[0]);
    const char *blockSearchName = blockName == NULL ? "root" : blockName;
    int i;

    for (i = 0; i < arrayLength; i++)
    {
        const MOB_BlockKeyPair *curr = &g_ex_configPairs[i];
        if (strcmp(curr->block, blockSearchName) == 0 && strcmp(curr->key, keyName) == 0)
            return i;
    }
    return -1;
}

int MOB_ConfigValueStr_KeyStr(const char *blockName, const char *keyName, const char **ret)
{
    int configEnum = MOB_ConfigGetEnumByName(blockName, keyName);
    if (configEnum < 0)
        return 0;
    return MOB_Local_ConfigValueStr(configEnum, ret);
}

int MOB_Local_FindConfigValue(MOB_ConfigKey key, MOB_ConfigValue *outValue)
{
    const MOB_ConfigKeyValue *curr = g_mob_configGlobals.keyValues;
    if (curr)
    {
        while (curr->key != MOB_ConfigKey_NULL)
        {
            if (curr->key == key)
            {
                *outValue = curr->value;
                return 1;
            }
            curr++;
        }
    }
    return 0;
}

int MOB_Local_ConfigValueExists(MOB_ConfigKey key)
{
    MOB_ConfigValue value;
    return MOB_Local_FindConfigValue(key, &value);
}

const char *MOB_Local_GetConfigValue(MOB_ConfigKey key, const char *def)
{
    MOB_ConfigValue value;
    if (MOB_Local_FindConfigValue(key, &value))
        return value.stringVal;
    return def;
}

int MOB_Local_GetConfigValueBool(MOB_ConfigKey key, int def)
{
    MOB_ConfigValue value;
    if (MOB_Local_FindConfigValue(key, &value))
        return value.intVal != 0;
    return def;
}

int MOB_Local_ConfigValueStr(MOB_ConfigKey key, const char **ret)
{
    MOB_ConfigValue value;
    if (MOB_Local_FindConfigValue(key, &value))
    {
        *ret = value.stringVal;
        return 1;
    }
    return 0;
}

int MOB_Local_ConfigValueInt(MOB_ConfigKey key, int *ret)
{
    MOB_ConfigValue value;
    if (MOB_Local_FindConfigValue(key, &value))
    {
        *ret = value.intVal;
        return 1;
    }
    return 0;
}

int MOB_Local_ConfigValueUInt(MOB_ConfigKey key, unsigned int *ret)
{
    MOB_ConfigValue value;
    if (MOB_Local_FindConfigValue(key, &value))
    {
        *ret = value.uintVal;
        return 1;
    }
    return 0;
}

int MOB_Local_ConfigValueFloat(MOB_ConfigKey key, float *ret)
{
    MOB_ConfigValue value;
    if (MOB_Local_FindConfigValue(key, &value))
    {
        *ret = value.floatVal;
        return 1;
    }
    return 0;
}
