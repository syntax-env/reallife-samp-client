/*
	config.h for the game's build of libmpg123 1.13.3 (Mobile/, next to its mpg123.h): our reconstruction, after
	ports/MSVC++/config.h. The original left no trace of this file in the DWARF; what each setting is based on is in
	docs/third-party.md#mpg123-1133-configuration.

	Not defined, from the original's code: REAL_IS_FLOAT (real is double: mpg123_handle's layout), FRAME_INDEX,
	ACCURATE_ROUNDING and TIMEOUT_READ (mpg123_feature's table), GAPLESS, HAVE_STRDUP (compat.c's strdup is in the
	library), NO_WARNING and NO_ERROR (the messages are), OPT_MULTI (check_decoders is empty), any NO_* decoder or
	format switch (all synths, layers, ICY and ID3v2 are in).
*/

/* the original has no strerror() of its own (compat.c's fallback would conflict with bionic's) */
#define HAVE_STRERROR 1

/* which headers compat.h includes: unconfirmed, they change no code (bionic's headers include each other) */
#define HAVE_SYS_TYPES_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_UNISTD_H 1
#define HAVE_LIMITS_H 1
#define HAVE_INTTYPES_H 1

/* the generic C decoder only */
#define OPT_GENERIC
