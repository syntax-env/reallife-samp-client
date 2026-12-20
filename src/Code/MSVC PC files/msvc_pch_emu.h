#pragma once

// DWORD is per architecture: the arm64 DWARF declares it unsigned int on line 245, armv7's long unsigned int on line
// 247 (the other typedefs share their lines), so the original chose with a conditional, 64-bit first; which macro it
// tested is unconfirmed
#if defined(__aarch64__) || defined(__x86_64__)
typedef unsigned int DWORD;
#else
typedef long unsigned int DWORD;
#endif

typedef unsigned int UINT;

typedef void *LPVOID;

typedef unsigned short WORD;

typedef unsigned char BYTE;
