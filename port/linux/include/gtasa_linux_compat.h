// Force-included (-include) into every unit of the Linux build. The original build got these through the NDK's headers
// transitively; src/ stays as it is so that the matching build isn't affected.
#pragma once

#include <float.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
