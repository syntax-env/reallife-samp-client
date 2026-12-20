/*
	MPG123.c: libmpg123 as one unit. Our reconstruction of the game's Code/Android/MPG123.c, which the DWARF only knows
	by name: it includes the 24 sources that define the original's functions (the synth*.c ones through synth.h and its
	siblings), in alphabetical order, which gives the original's function order (layer3.c is mpg123 1.25.x's; see
	VENDOR.md).

	The original included each as "MPG123/mpg123-1.13.3/src/libmpg123/<file>.c" through the include directory
	C:/Projects/OSWrapper, so the library's error and warning messages carry that path ("[" __FILE__ ":%i] error: ..."
	in debug.h), with the backslash clang.exe put between the include directory and the name. Here __FILE__ is set to
	that path before each file instead (clang warns about redefining it; the build passes -w).
*/

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/compat.c"
#include "src/libmpg123/compat.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/dct64.c"
#include "src/libmpg123/dct64.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/equalizer.c"
#include "src/libmpg123/equalizer.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/feature.c"
#include "src/libmpg123/feature.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/format.c"
#include "src/libmpg123/format.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/frame.c"
#include "src/libmpg123/frame.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/icy.c"
#include "src/libmpg123/icy.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/icy2utf8.c"
#include "src/libmpg123/icy2utf8.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/id3.c"
#include "src/libmpg123/id3.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/index.c"
#include "src/libmpg123/index.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/layer1.c"
#include "src/libmpg123/layer1.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/layer2.c"
#include "src/libmpg123/layer2.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/layer3.c"
#include "src/libmpg123/layer3.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/libmpg123.c"
#include "src/libmpg123/libmpg123.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/ntom.c"
#include "src/libmpg123/ntom.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/optimize.c"
#include "src/libmpg123/optimize.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/parse.c"
#include "src/libmpg123/parse.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/readers.c"
#include "src/libmpg123/readers.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/stringbuf.c"
#include "src/libmpg123/stringbuf.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/synth.c"
#include "src/libmpg123/synth.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/synth_8bit.c"
#include "src/libmpg123/synth_8bit.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/synth_real.c"
#include "src/libmpg123/synth_real.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/synth_s32.c"
#include "src/libmpg123/synth_s32.c"

#undef __FILE__
#define __FILE__ "C:/Projects/OSWrapper\\MPG123/mpg123-1.13.3/src/libmpg123/tabinit.c"
#include "src/libmpg123/tabinit.c"
