/* OpenAL Soft 1.15.1's config.h for the game's build (Code/Android/OpenALSoftInt.c). Upstream makes it from
 * config.h.in with CMake; this is ours, each choice from the original's code (docs/third-party.md#openal-soft). */

/* API declaration export attribute: every OpenAL function is in the original's .dynsym */
#define AL_API  __attribute__((visibility("default")))
#define ALC_API __attribute__((visibility("default")))

/* Define to the library version */
#define ALSOFT_VERSION "1.15.1"

/* Define any available alignment declaration */
#define ALIGN(x) __attribute__((aligned(x)))

/* Define to the appropriate 'restrict' keyword */
#define RESTRICT __restrict

/* al_malloc aligns by hand (malloc and a 0x55 fill): no aligned_alloc, posix_memalign or _aligned_malloc */

/* Apportable's AudioTrack backend (android.c, audiotrack.c) and OpenSL */
#define HAVE_AUDIOTRACK
#define HAVE_OPENSL

/* Define if we have the stat function */
#define HAVE_STAT

/* Define if we have the strtof function */
#define HAVE_STRTOF

/* Define to the size of a long int type */
#define SIZEOF_LONG 4

/* Define to the size of a long long int type */
#define SIZEOF_LONG_LONG 8

/* Define if we have GCC's destructor attribute */
#define HAVE_GCC_DESTRUCTOR

/* Define if we have GCC's format attribute */
#define HAVE_GCC_FORMAT

/* Define if we have stdint.h */
#define HAVE_STDINT_H

/* Define if we have malloc.h */
#define HAVE_MALLOC_H

/* Define if we have float.h */
#define HAVE_FLOAT_H

/* Define if we have fenv.h */
#define HAVE_FENV_H

/* Define if we have fesetround() */
#define HAVE_FESETROUND

/* Define if we have pthread_setschedparam() */
#define HAVE_PTHREAD_SETSCHEDPARAM
