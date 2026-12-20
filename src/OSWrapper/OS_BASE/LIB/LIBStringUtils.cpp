// OSWrapper/OS_BASE/LIB/LIBStringUtils.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).

// The 3-byte case's lead and middle bytes are narrowed to 8 bits through a (char) cast (the line table puts their
// or at 20:18 and 21:18, the right-hand side's start, where instcombine's narrowed copies take the implicit
// conversion's location, and the middle byte's shift at 21:31, the cast operand's parenthesis): the casts make
// instcombine fold trunc(lshr(zext x)) into an i16 shift, so the bytes are or-ed in i8 (the bfi with 0x3FFFFFE).
// Unexplained: the original's retVal has no location at all (ours: constant 1, then 0 after the break), so it may never
// be assigned; the loop line's 9:27 (the null test) and 9:30 (the load) put "&&" at column 27.
int OS_ConvertUTF16toUTF8(unsigned short *utf16, unsigned char *utf8, int bufferLen)
{
    bool retVal = true;
    int i = 0;
    int dest = 0, src = 0, charWidth;
    while (utf16 && utf16[src] != 0)
    {
        unsigned char smallbuf[3];
        if (utf16[src] < 0x80)
        {
            charWidth = 1;
            // `% 256` works on the promoted value, so the loop's zext still has this user when instcombine visits the
            // 2-byte block (it visits this block last, and only then folds the `% 256` into a plain truncation): the
            // 2-byte lead's and isn't narrowed to 16 bits and its shift reads the 32-bit value (lsrs r4, r2, #6) as in
            // the original. With a plain `utf16[src]` (a direct truncation, no zext) the lead only matched when written
            // as `(utf16[src] >> 6) & 0x1F`, against its column (16:51, a `>>` 28 characters after the `|`); `& 0xFF`,
            // `& 0x7F`, `| 0`, `+ 0` and casts don't match. This form matches both armv7 and arm64 (#1266).
            smallbuf[0] = utf16[src] % 256;
        }
        else if (utf16[src] < 0x800)
        {
            charWidth = 2;
            smallbuf[0] = 0xC0 | ((utf16[src] & 0x1F << 6) >> 6);
            smallbuf[1] = (utf16[src] & 0x3F) | 0x80;
        }
        else
        {
            charWidth = 3;
            smallbuf[0] = 0xE0 | (char)(utf16[src] >> 12);
            smallbuf[1] = 0x80 | (char)(utf16[src] >> 6) & 0x3F;
            smallbuf[2] = (utf16[src] & 0x3F) | 0x80;
        }
        if (dest + charWidth >= bufferLen)
        {
            retVal = false;
            break;
        }
        for (int i = 0; i < charWidth; i++)
            utf8[dest + i] = smallbuf[i];
        dest += charWidth;
        src++;
    }
    utf8[dest] = 0;
    return retVal;
}
