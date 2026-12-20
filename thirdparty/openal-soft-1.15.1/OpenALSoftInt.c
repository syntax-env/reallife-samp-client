/* Code/Android/OpenALSoftInt.c: OpenAL Soft's unity build, reconstructed (docs/third-party.md#openal-soft).
 *
 * The original compiled OpenAL Soft 1.15.1, Apportable's Android AudioTrack backend (android.c, audiotrack.c) and
 * War Drum's alConfigMob.c as this one file, which included each source from C:/Projects/OSWrapper/OAL/Soft/, a
 * flattened copy (the sources in one directory, OpenAL32/Include as Include/, include/AL as AL/; the DWARF's file
 * table). Here they're upstream's layout under thirdparty/openal-soft-1.15.1/, and alConfigMob.c is the decompiled
 * one under src/OSWrapper (config/thirdparty.csv gives the include directories, -DANDROID as ndk-build passes it and
 * the game's -ffinite-math-only).
 *
 * The order of the includes is the order of the functions in the original's .text: clang places a function where it
 * is first defined or referenced, so a file's first function nothing referenced before places it. mixer.c's place is
 * a guess (its only function, MixSource, is called before). mixer_inc.c is included once more after mixer_c.c, by
 * the wrapper itself, without SUFFIX: that's the original's MixDirect_Hrtf_SUFFIX (and its file table names
 * mixer_inc.c twice).
 *
 * __FILE__ (assert messages: alAuxEffectSlot.c, mixer_c.c, helpers.c) is the original's, as clang.exe wrote it: the
 * include directory, a backslash, then the name as included.
 */

/* the library build: the extensions' prototypes (upstream's CMakeLists.txt adds the same) */
#define AL_ALEXT_PROTOTYPES
#include "config.h"

#define OAL_FILE(name) "C:/Projects/OSWrapper\\OAL/Soft/" name
#undef __FILE__

#define __FILE__ OAL_FILE("alAuxEffectSlot.c")
#include "OpenAL32/alAuxEffectSlot.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alBuffer.c")
#include "OpenAL32/alBuffer.c"
#undef __FILE__

#define __FILE__ OAL_FILE("ALc.c")
#include "Alc/ALc.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alcConfig.c")
#include "Alc/alcConfig.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alcEcho.c")
#include "Alc/alcEcho.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alcModulator.c")
#include "Alc/alcModulator.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alcReverb.c")
#include "Alc/alcReverb.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alcRing.c")
#include "Alc/alcRing.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alcThread.c")
#include "Alc/alcThread.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alEffect.c")
#include "OpenAL32/alEffect.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alError.c")
#include "OpenAL32/alError.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alExtension.c")
#include "OpenAL32/alExtension.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alFilter.c")
#include "OpenAL32/alFilter.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alListener.c")
#include "OpenAL32/alListener.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alSource.c")
#include "OpenAL32/alSource.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alState.c")
#include "OpenAL32/alState.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alThunk.c")
#include "OpenAL32/alThunk.c"
#undef __FILE__

#define __FILE__ OAL_FILE("ALu.c")
#include "Alc/ALu.c"
#undef __FILE__

#define __FILE__ OAL_FILE("android.c")
#include "Alc/backends/android.c"
#undef __FILE__

#define __FILE__ OAL_FILE("bs2b.c")
#include "Alc/bs2b.c"
#undef __FILE__

#define __FILE__ OAL_FILE("mixer.c")
#include "Alc/mixer.c"
#undef __FILE__

#define __FILE__ OAL_FILE("null.c")
#include "Alc/backends/null.c"
#undef __FILE__

#define __FILE__ OAL_FILE("panning.c")
#include "Alc/panning.c"
#undef __FILE__

#define __FILE__ OAL_FILE("audiotrack.c")
#include "Alc/backends/audiotrack.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alcDedicated.c")
#include "Alc/alcDedicated.c"
#undef __FILE__

#define __FILE__ OAL_FILE("mixer_c.c")
#include "Alc/mixer_c.c"
#undef __FILE__

#define __FILE__ OAL_FILE("mixer_inc.c")
#include "Alc/mixer_inc.c"
#undef __FILE__

#define __FILE__ OAL_FILE("helpers.c")
#include "Alc/helpers.c"
#undef __FILE__

#define __FILE__ OAL_FILE("alConfigMob.c")
#include "OAL/Soft/alConfigMob.c"
#undef __FILE__

#define __FILE__ OAL_FILE("hrtf.c")
#include "Alc/hrtf.c"
#undef __FILE__

#define __FILE__ OAL_FILE("loopback.c")
#include "Alc/backends/loopback.c"
#undef __FILE__

#define __FILE__ OAL_FILE("opensl.c")
#include "Alc/backends/opensl.c"
#undef __FILE__
