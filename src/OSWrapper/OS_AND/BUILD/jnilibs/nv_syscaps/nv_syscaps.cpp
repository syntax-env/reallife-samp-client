// OSWrapper/OS_AND/BUILD/jnilibs/nv_syscaps/nv_syscaps.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <stdlib.h>
#include <unistd.h>
#include <zlib.h>
#include <stdio.h>
#include <string.h>
#include "OSWrapper/OS_AND/BUILD/jnilibs/nv_syscaps/nv_syscaps.h"

// names ours, not the original's (unconfirmed)
// The most characters kept of the GL vendor, renderer and version strings (their arrays' size less the terminator)
#define SYSCAPS_GL_STRING_MAX 255
// How long the NV system time test waits between its two reads (us)
#define SYSCAPS_NVTIME_WAIT_US 2000
// A system file holding one number is read only when shorter than this
#define SYSCAPS_NUMBER_FILE_MAX 16
// The GPU heap sizes' bytes per megabyte
#define SYSCAPS_BYTES_PER_MB 0x100000

typedef khronos_uint64_t EGLuint64NV;
typedef EGLuint64NV (*PFNEGLGETSYSTEMTIMEFREQUENCYNVPROC)();
typedef EGLuint64NV (*PFNEGLGETSYSTEMTIMENVPROC)();

char separators[6] = {' ', '\t', '\n', '\r', '\0', ':'};

bool charIsSeparator(char c)
{
    for (int i = 0; i < (int)sizeof(separators); i++)
        if (c == separators[i])
            return true;
    return false;
}

static char foundToken[128];

const char *findDataNextToken(const char *data)
{
    const char *s;
    const char *outstr = NULL;
    int len = 0;

    while (charIsSeparator(*data))
        data++;

    s = data;

    while (!charIsSeparator(*s))
    {
        s++;
        len++;
    }

    strncpy(foundToken, data, len);
    foundToken[len] = '\0';
    outstr = foundToken;
    return outstr;
}

// The line table puts the outer loop test at 115, the first-character compare at 118, the inner loop's "*c" test at
// 121, "*f == *c" at 123 (its *f is loaded first), the shared increment at 126 (the second of the two increments, at
// depth 5: inside the if) and a test of str[0] at 134 (column 8: an "if (" at depth 3) that the original still makes
// after a mismatch. A check of "*c" alone there folds away (clang knows *c != 0 after a mismatch), so the line-134
// test reads str itself; the "!*c" return before it leaves no code of its own (threaded into the loop's exits).
const char *findDataMatch(const char *data, const char *str)
{
    const char *d, *c, *f;
    d = data;
    while (*d)
    {
        if (*d == *str)
        {
            c = str;
            f = d;
            while (*c)
            {
                if (*f == *c)
                {
                    f++;
                    c++;
                }
                else
                    break;
            }
            if (!*c)
                return d;

            if (!*str)
                return d;
            d = f;
        }
        d++;
    }
    return NULL;
}

const char *findDataString(const char *data, const char *str, int maxlen)
{
    const char *start = data;
    const char *outstr = NULL;
    int dlen = 0;
    int slen = strlen(str);
    char nc;

    // returns the last match found when the next one would pass maxlen (the original's behaviour)
    while (dlen + slen <= maxlen)
    {
        outstr = strstr(start, str);
        if (!outstr)
            break;
        if (outstr == data || charIsSeparator(outstr[-1]))
        {
            nc = outstr[slen];
            if (charIsSeparator(nc))
                return outstr;
        }
        start = outstr + slen;
        dlen = start - data;
    }
    return outstr;
}

static char findStringTempData[4096];

const char *findDataStringEOL(const char *data, const char *str)
{
    int len = 0;
    const char *d = data;
    while (*d != '\0' && *d != '\n' && *d != '\r')
    {
        d++;
        len++;
    }

    strncpy(findStringTempData, data, len);
    findStringTempData[len] = '\0';
    return findDataString(findStringTempData, str, len);
}

int readDataFile(const char *fname, char *outbuf, size_t buflen)
{
    if (!fname || !outbuf || !buflen)
        return -1;
    FILE *f = fopen(fname, "r");
    if (!f)
        return -1;
    int count = fread(outbuf, 1, buflen, f);
    fclose(f);
    outbuf[buflen - 1] = '\0';
    return count;
}

// The DWARF's locals (databuf, efinish, estart, len, c) and the line table: len++ on its own line (250:6),
// "if (len>0)" at 253 (the compare at column 11), estart = efinish after the print. efinish and len are two induction
// variables that arm64's LSR merges (neither keeps a location there; len is const 0 from its initialiser).
static void logExtensionsStrings(const char *exts)
{
    if (!exts)
        return;

    char databuf[4096];
    const char *efinish = exts;
    const char *estart = exts;
    int len = 0;
    while (*efinish)
    {
        const char c = *efinish++;

        len++;
        if (charIsSeparator(c))
        {
            if (len > 0)
            {
                strncpy(databuf, estart, len);
                databuf[len] = '\0';
                __android_log_print(ANDROID_LOG_VERBOSE, "nv_syscaps", "..> %s", databuf);
            }
            estart = efinish;
            len = 0;
        }
    }

    if (len > 0)
    {
        strncpy(databuf, estart, len);
        databuf[len] = '\0';
        __android_log_print(ANDROID_LOG_VERBOSE, "nv_syscaps", "..> %s", databuf);
    }
}

// The shapes come from the DWARF's locals and the line table's columns: the cpuinfo block's findstr
// (432) holds each findDataStringEOL result (calls at 435, 439 and 444, tests at 440:8 and, one level deeper, 445:9;
// 436:33 is the "!=" after NULL), tmparch/tmppart (461, 465 at column 25: declarations) are reassigned by the two
// findDataNextToken calls (462, 463), and the meminfo block declares mts and findstr (488, 489: the call at 489:25),
// advances findstr at 492:12 (the "+=") and stores at depth 4 (496:27), inside a test of tok that folds away. The
// reassigned pointers are allocas mem2reg can't promote on its quick path, which puts the config.gz counters' phis
// (and registers) in the original's order (tools/m2rorder.py); the meminfo shape also gives the "if (findstr)" its
// cmp/beq. findDataNextToken's and findDataStringEOL's loops step a pointer and len together (94:4 "s++", 95:6
// "len++"; 195/196), which gives the inlined copies' increment order.
void nvGetSystemCapabilities(NvSysCaps *syscaps, bool getGLESFeatures)
{
    char databuf[4096];
    int dataLen;
    const GLubyte *tmps;
    const char *exts;
    const char *offs;

    if (!syscaps)
        return;
    memset(syscaps, 0, sizeof(NvSysCaps));

    if (getGLESFeatures)
    {
        EGLDisplay disp = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        __android_log_print(ANDROID_LOG_VERBOSE, "nv_syscaps", "!!> EGL_EXTENSIONS:\n");
        logExtensionsStrings(eglQueryString(disp, EGL_EXTENSIONS));
        __android_log_print(ANDROID_LOG_VERBOSE, "nv_syscaps", "!!> GL_EXTENSIONS:\n");
        exts = (const char *)glGetString(GL_EXTENSIONS);
        logExtensionsStrings(exts);

        tmps = glGetString(GL_VENDOR);
        strncpy(syscaps->gl_vendor, (const char *)tmps, SYSCAPS_GL_STRING_MAX);
        syscaps->gl_vendor[SYSCAPS_GL_STRING_MAX] = '\0';
        tmps = glGetString(GL_RENDERER);
        strncpy(syscaps->gl_renderer, (const char *)tmps, SYSCAPS_GL_STRING_MAX);
        syscaps->gl_renderer[SYSCAPS_GL_STRING_MAX] = '\0';
        tmps = glGetString(GL_VERSION);
        strncpy(syscaps->gl_version, (const char *)tmps, SYSCAPS_GL_STRING_MAX);
        syscaps->gl_version[SYSCAPS_GL_STRING_MAX] = '\0';

        PFNEGLGETSYSTEMTIMEFREQUENCYNVPROC m_eglGetSystemTimeFrequencyNVProc =
            (PFNEGLGETSYSTEMTIMEFREQUENCYNVPROC)eglGetProcAddress("eglGetSystemTimeFrequencyNV");
        PFNEGLGETSYSTEMTIMENVPROC m_eglGetSystemTimeNVProc =
            (PFNEGLGETSYSTEMTIMENVPROC)eglGetProcAddress("eglGetSystemTimeNV");
        if (m_eglGetSystemTimeFrequencyNVProc && m_eglGetSystemTimeNVProc)
        {
            EGLuint64NV m_eglSystemTimeFrequency = m_eglGetSystemTimeFrequencyNVProc();
            if (m_eglSystemTimeFrequency)
            {
                EGLuint64NV time1, time2;
                time1 = m_eglGetSystemTimeNVProc();
                usleep(SYSCAPS_NVTIME_WAIT_US);
                time2 = m_eglGetSystemTimeNVProc();
                if (time1 != time2)
                    syscaps->has_nvtime = 1;
            }
        }

        if (strstr(exts, "GL_EXT_texture_compression_s3tc"))
            syscaps->has_s3tc = 1;
        if (strstr(exts, "GL_NV_depth_nonlinear"))
            syscaps->has_nlz = 1;
        if (strstr(exts, "GL_NV_coverage_sample"))
            syscaps->has_csaa = 1;
        if (strstr(exts, "GL_IMG_texture_compression_pvrtc"))
            syscaps->has_pvrtc = 1;
        if (strstr(exts, "GL_AMD_compressed_ATC_texture"))
            syscaps->has_atitc = 1;
    }

    // cpuCount (381) is at function scope and starts at 0 for the test after the block, which folds away: JumpThreading
    // unfolds the clamp's select through that test (select.unfold), so the select that comes back has no location (the
    // cmp's row is line 0), its dbg.value is gone and the path that skips the block jumps past the store. The arms'
    // order and the clamp's and the test's spelling left no trace
    int cpuCount = 0;
    dataLen = readDataFile("/sys/devices/system/cpu/present", databuf, sizeof(databuf));
    if (dataLen > 1 && dataLen < SYSCAPS_NUMBER_FILE_MAX)
    {
        const char *findstr = findDataNextToken(databuf);
        int fcount = strlen(findstr);
        if (fcount == 1)
            cpuCount = 1;
        else
        {
            cpuCount = 1 + atoi(findstr + 2);
            cpuCount = cpuCount > 1 ? cpuCount : 1;
        }
    }
    if (cpuCount > 0)
        syscaps->cpu_num_cores = cpuCount;

    dataLen = readDataFile("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", databuf, sizeof(databuf));
    if (dataLen > 3 && dataLen < SYSCAPS_NUMBER_FILE_MAX)
    {
        int mhz = atoi(databuf);
        syscaps->cpu_max_mhz = (mhz < 1000) ? 0 : mhz / 1000;
    }

    dataLen = readDataFile("/proc/cpuinfo", databuf, sizeof(databuf));
    if (dataLen > 10)
    {
        char arch[32];
        char part[32];
        const char *features = findDataString(databuf, "Features", dataLen);
        const char *findstr;
        if (features)
        {
            findstr = findDataStringEOL(features, "neon");
            syscaps->cpu_has_neon = NULL != findstr;
            findstr = findDataStringEOL(features, "vfpv4");
            if (findstr)
                syscaps->cpu_vfp_version = 4;
            else
            {
                findstr = findDataStringEOL(features, "vfpv3");
                if (findstr)
                    syscaps->cpu_vfp_version = 3;
            }
        }

        const char *tmparch = findDataString(databuf, "CPU architecture", dataLen);
        tmparch = findDataNextToken(tmparch + 16);
        tmparch = findDataNextToken(tmparch);
        strcpy(arch, tmparch);
        const char *tmppart = findDataString(databuf, "CPU part", dataLen);
        tmppart = findDataNextToken(tmppart + 8);
        tmppart = findDataNextToken(tmppart);
        strcpy(part, tmppart);
        if (arch[0] && part[0])
        {
            syscaps->cpu_arch_version = strtol(arch, NULL, 0);
            syscaps->cpu_part_version = strtol(part, NULL, 0);
        }
    }

    dataLen = readDataFile("/proc/meminfo", databuf, sizeof(databuf));
    if (dataLen > 10)
    {
        const char *mts = "MemTotal:";
        const char *findstr = findDataString(databuf, mts, dataLen);
        if (findstr)
        {
            findstr += strlen(mts);
            const char *tok = findDataNextToken(findstr);
            if (tok)
            {
                syscaps->mem_total_mb = atoi(tok) / 1024;
            }
        }
    }

    gzFile kernelConfig = gzopen("/proc/config.gz", "r");
    if (kernelConfig)
    {
        int conf_tegra_count = 0;
        int conf_arch_tegra_count = 0;
        char tmpbuf[512];
        while (gzgets(kernelConfig, tmpbuf, sizeof(tmpbuf)))
        {
            if (tmpbuf[0] != '#' && strstr(tmpbuf, "=y"))
            {
                bool hasArchTegra = strstr(tmpbuf, "CONFIG_ARCH_TEGRA") != NULL;
                if (hasArchTegra)
                    conf_arch_tegra_count++;
                bool hasTegra = strstr(tmpbuf, "CONFIG_TEGRA") != NULL;
                if (hasTegra)
                    conf_tegra_count++;
            }
        }
        if (conf_tegra_count > 2 && conf_arch_tegra_count > 0)
            syscaps->cpu_is_tegra = 1;
        gzclose(kernelConfig);
    }

    if (syscaps->cpu_is_tegra)
    {
        if (syscaps->cpu_has_neon)
            syscaps->cpu_is_t3plus = 1;
        if (syscaps->cpu_vfp_version > 3 || (syscaps->cpu_part_version & 0xff) > 9 || syscaps->cpu_arch_version >= 8)
            syscaps->cpu_is_tng = 1;
    }

    dataLen = readDataFile("/sys/devices/platform/tegra-nvmap/misc/nvmap/heap-generic-0/total_size", databuf,
                           sizeof(databuf));
    if (dataLen < 0)
        dataLen = readDataFile("/sys/devices/virtual/misc/nvmap/heap-generic-0/total_size", databuf, sizeof(databuf));
    if (dataLen > 3 && dataLen < SYSCAPS_NUMBER_FILE_MAX)
    {
        int size = atoi(databuf);
        syscaps->gpu_mem_total_mb = (size < SYSCAPS_BYTES_PER_MB) ? 0 : size / SYSCAPS_BYTES_PER_MB;
    }

    dataLen =
        readDataFile("/sys/devices/platform/tegra-nvmap/misc/nvmap/heap-generic-0/free_size", databuf, sizeof(databuf));
    if (dataLen < 0)
        dataLen = readDataFile("/sys/devices/virtual/misc/nvmap/heap-generic-0/free_size", databuf, sizeof(databuf));
    if (dataLen > 3 && dataLen < SYSCAPS_NUMBER_FILE_MAX)
    {
        int size = atoi(databuf);
        syscaps->gpu_mem_free_mb = (size < SYSCAPS_BYTES_PER_MB) ? 0 : size / SYSCAPS_BYTES_PER_MB;
    }
}
