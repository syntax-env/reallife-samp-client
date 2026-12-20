// Partial: NVIDIA nv_syscaps (older samples pack; docs/third-party.md). Layout from the DWARF.
#pragma once

struct _NvSysCaps;

struct _NvSysCaps
{
    char gl_vendor[256];  // 0x0
    char gl_version[256];  // 0x100
    char gl_renderer[256];  // 0x200
    char has_nvtime;  // 0x300
    char has_s3tc;  // 0x301
    char has_nlz;  // 0x302
    char has_csaa;  // 0x303
    char has_pvrtc;  // 0x304
    char has_atitc;  // 0x305
    char z_has_padding[2];  // 0x306
    int gpu_mem_total_mb;  // 0x308
    int gpu_mem_free_mb;  // 0x30c
    int cpu_num_cores;  // 0x310
    int cpu_max_mhz;  // 0x314
    int cpu_vfp_version;  // 0x318
    int cpu_arch_version;  // 0x31c
    int cpu_part_version;  // 0x320
    char cpu_has_neon;  // 0x324
    char cpu_is_tegra;  // 0x325
    char cpu_is_t3plus;  // 0x326
    char cpu_is_tng;  // 0x327
    int mem_total_mb;  // 0x328
};

typedef struct _NvSysCaps NvSysCaps;

void nvGetSystemCapabilities(NvSysCaps *syscaps, bool getGLESFeatures);
