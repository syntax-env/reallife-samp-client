// OSWrapper/OAL/Soft/Include/alConfigMob.h: War Drum's configuration for OpenAL Soft (alConfigMob.c), built into the
// Code/Android/OpenALSoftInt.c unity build. No public source: the types are from the DWARF (the enum at line 19, the
// value union at 24, the key/value pair at 32), the prototypes from alConfigMob.c's definitions.
#ifndef AL_CONFIG_MOB_H
#define AL_CONFIG_MOB_H

// one key per configuration option OpenAL Soft 1.15.1 reads (block "root" unless named), in g_ex_configPairs' order
typedef enum
{
    MOB_ConfigKey_NULL,
    MOB_ConfigKey_root_disable_cpu_exts,
    MOB_ConfigKey_root_rt_prio,
    MOB_ConfigKey_root_resampler,
    MOB_ConfigKey_root_trap_al_error,
    MOB_ConfigKey_root_trap_alc_error,
    MOB_ConfigKey_root_drivers,
    MOB_ConfigKey_root_default_reverb,
    MOB_ConfigKey_root_sends,
    MOB_ConfigKey_root_frequency,
    MOB_ConfigKey_root_hrtf,
    MOB_ConfigKey_root_wide_stereo,
    MOB_ConfigKey_root_channels,
    MOB_ConfigKey_root_sample_type,
    MOB_ConfigKey_root_periods,
    MOB_ConfigKey_root_period_size,
    MOB_ConfigKey_root_sources,
    MOB_ConfigKey_root_slots,
    MOB_ConfigKey_root_cf_level,
    MOB_ConfigKey_root_hrtf_tables,
    MOB_ConfigKey_root_layout,
    MOB_ConfigKey_root_layout_stereo,
    MOB_ConfigKey_root_layout_quad,
    MOB_ConfigKey_root_layout_surround51,
    MOB_ConfigKey_root_layout_side51,
    MOB_ConfigKey_root_layout_surround61,
    MOB_ConfigKey_root_layout_surround71,
    MOB_ConfigKey_reverb_boost,
    MOB_ConfigKey_reverb_emulate_eax,
    MOB_ConfigKey_wave_file
} MOB_ConfigKey;

typedef union
{
    const char *stringVal;
    int intVal;
    unsigned int uintVal;
    float floatVal;
} MOB_ConfigValue;

struct MOB_ConfigKeyValue_Struct
{
    MOB_ConfigKey key;
    MOB_ConfigValue value;
};
typedef struct MOB_ConfigKeyValue_Struct MOB_ConfigKeyValue;

// the game's settings, a list ended by a MOB_ConfigKey_NULL key
void alSetConfigMOB(const MOB_ConfigKeyValue *keyValues);
void MOB_ReadALConfig(void);
void MOB_FreeALConfig(void);
int MOB_ConfigGetEnumByName(const char *blockName, const char *keyName);
int MOB_ConfigValueStr_KeyStr(const char *blockName, const char *keyName, const char **ret);
int MOB_Local_FindConfigValue(MOB_ConfigKey key, MOB_ConfigValue *outValue);
int MOB_Local_ConfigValueExists(MOB_ConfigKey key);
const char *MOB_Local_GetConfigValue(MOB_ConfigKey key, const char *def);
int MOB_Local_GetConfigValueBool(MOB_ConfigKey key, int def);
int MOB_Local_ConfigValueStr(MOB_ConfigKey key, const char **ret);
int MOB_Local_ConfigValueInt(MOB_ConfigKey key, int *ret);
int MOB_Local_ConfigValueUInt(MOB_ConfigKey key, unsigned int *ret);
int MOB_Local_ConfigValueFloat(MOB_ConfigKey key, float *ret);

#endif
