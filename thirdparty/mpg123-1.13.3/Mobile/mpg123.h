/*
	mpg123.h for the game's mobile build of libmpg123 1.13.3: our reconstruction, after ports/MSVC++/mpg123.h, which
	includes the configure template mpg123.h.in itself (the original's DWARF has Mobile/mpg123.h.in, line for line
	upstream's).
*/
#ifndef MPG123_MOBILE_H
#define MPG123_MOBILE_H

#include <stdlib.h>
#include <sys/types.h>

#define MPG123_NO_CONFIGURE
#include "mpg123.h.in"

#endif
