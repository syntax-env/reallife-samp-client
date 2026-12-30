#include "batexdb.h"

#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// names ours, not the original's (unconfirmed)
// The size of the buffers the listing and thumbnail file paths are formatted into
#define TEXDB_PATH_SIZE 256
// The detail texture tiling an entry starts with, before its options
#define TEXDB_DEFAULT_DETAIL_TILING 80
// Names this long or longer also get an affiliate entry under their first 31 characters
#define TEXDB_HASHED_NAME_LENGTH 32

unsigned int HashMem(const unsigned char *mem, unsigned int size)
{
    // end and p are the DWARF's locals (end on the line after the signature, h and p three and four lines later);
    // the arm64 loop counts a 64-bit trip count down, from the pointer compare
    const unsigned char *end = mem + size;

    unsigned int h = 0;
    for (const unsigned char *p = mem; p != end; p++)
    {
        h = h * 33 + *p;
    }

    return h + (h >> 5);
}

unsigned int HashString(const char *name)
{
    return HashMem((const unsigned char *)name, strlen(name));
}

void MakeUpper(char *str)
{
    for (; *str; str++)
    {
        if (*str >= 'a' && *str <= 'z')
        {
            *str -= 'a' - 'A';
        }
    }
}

unsigned int HashStringNoCase(const char *str)
{
    static char buffer[128];

    strcpy(buffer, str);
    MakeUpper(buffer);

    return HashString(buffer);
}

unsigned int HashFile(const char *filename)
{
    OSFile file;
    OSFileError err = OS_FileOpen(OSFDA_Storage, &file, filename, OSFAT_Read);

    int size = OS_FileSize(file);
    void *buffer = malloc(size);

    OS_FileRead(file, buffer, size);
    OS_FileClose(file);

    unsigned int hash = HashMem((const unsigned char *)buffer, size);

    free(buffer);

    return hash;
}

void RLEDecompress(unsigned char *dest, unsigned int destSize, const unsigned char *source, unsigned int segSize,
                   unsigned int token)
{
#ifdef SAMP_BUILD
    if (!dest || !source || segSize == 0 || destSize == 0)
        return;
#endif
    unsigned char *end = dest + destSize;

    while (dest < end)
    {
        const unsigned char tokenChar = *source;

        if (tokenChar == token)
        {
            const unsigned int runs = source[1];

            for (unsigned int i = 0; i < runs; i++)
            {
#ifdef SAMP_BUILD
                if ((size_t)(end - dest) < (size_t)segSize)
                    return;
#endif
                memcpy(dest, source + 2, segSize);
                dest += segSize;
            }

            source += segSize + 2;
        }
        else
        {
#ifdef SAMP_BUILD
            if ((size_t)(end - dest) < (size_t)segSize)
                return;
#endif
            memcpy(dest, source, segSize);
            dest += segSize;
            source += segSize;
        }
    }
}

#ifdef SAMP_BUILD
void RLEDecompressSafe(unsigned char *dest, unsigned int destSize, const unsigned char *source,
                       unsigned int sourceSize, unsigned int segSize, unsigned int token)
{
    if (!dest || !source || segSize == 0 || destSize == 0 || sourceSize == 0)
        return;

    unsigned char *end = dest + destSize;
    const unsigned char *srcEnd = source + sourceSize;

    while (dest < end && source < srcEnd)
    {
        const unsigned char tokenChar = *source;

        if (tokenChar == token)
        {
            if ((size_t)(srcEnd - source) < (size_t)segSize + 2)
                break;

            const unsigned int runs = source[1];

            for (unsigned int i = 0; i < runs; i++)
            {
                if ((size_t)(end - dest) < (size_t)segSize)
                    return;
                memcpy(dest, source + 2, segSize);
                dest += segSize;
            }

            source += segSize + 2;
        }
        else
        {
            if ((size_t)(srcEnd - source) < (size_t)segSize || (size_t)(end - dest) < (size_t)segSize)
                break;
            memcpy(dest, source, segSize);
            dest += segSize;
            source += segSize;
        }
    }
}
#endif

void FileWriteEndian(OSFile file, unsigned char *data, unsigned int size, unsigned int swapSize)
{
    switch (swapSize)
    {
    case 2:
        while (size)
        {
            OS_FileWrite(file, data + 1, 1);
            OS_FileWrite(file, data, 1);
            size -= 2;
            data += 2;
        }
        break;
    case 4:
        while (size)
        {
            OS_FileWrite(file, data + 3, 1);
            OS_FileWrite(file, data + 2, 1);
            OS_FileWrite(file, data + 1, 1);
            OS_FileWrite(file, data, 1);
            size -= 4;
            data += 4;
        }
        break;
    }
}

bool TextureDatabaseEntry::operator==(const TextureDatabaseEntry &other) const
{
    if (strcmp(name, other.name))
        return false;

    if (format != other.format || alphaFormat != other.alphaFormat || streamMode != other.streamMode)
        return false;

    if (flags != other.flags)
        return false;

    if (width != other.width)
        return false;

    if (height != other.height)
        return false;

    if (IsAffiliate() && strcmp(matchingName, other.matchingName))
        return false;

    return true;
}

unsigned int TextureListing::GetTotalSize() const
{
    unsigned int mipCount = GetMipCount();
    unsigned int ret = 0;

    for (unsigned int i = 0; i < mipCount; i++)
    {
        ret += GetMipSize(i);
    }

    return ret;
}

unsigned int TextureListing::GetMipCount() const
{
    if (!hasMipChain)
        return 1;

    unsigned int curMipCount = 1;
    int curWidth = width;
    int curHeight = height;

    while (curWidth + curHeight > 2)
    {
        curWidth = (curWidth >> 1) > 1 ? (curWidth >> 1) : 1;
        curHeight = (curHeight >> 1) > 1 ? (curHeight >> 1) : 1;

        curMipCount++;
    }

    return curMipCount;
}

#define TEXDB_MAX(a, b) ((a) > (b) ? (a) : (b))

unsigned int TextureListing::GetMipSize(unsigned int mip) const
{
    const int mipWidth = TEXDB_MAX(width >> mip, 1);
    const int mipHeight = TEXDB_MAX(height >> mip, 1);

    switch (format)
    {
    case GL_UNSIGNED_BYTE:
        return mipWidth * mipHeight * 4;
    case GL_LUMINANCE:
        return mipHeight * mipWidth;
    case GL_LUMINANCE_ALPHA:
    case GL_UNSIGNED_SHORT_4_4_4_4:
    case GL_UNSIGNED_SHORT_5_5_5_1:
    case GL_UNSIGNED_SHORT_5_6_5:
        return mipWidth * mipHeight * 2;
    case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
    case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
    case GL_ETC1_RGB8_OES:
        return TEXDB_MAX(mipWidth, 4) * TEXDB_MAX(mipHeight, 4) / 2u;
    case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
    case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
        return TEXDB_MAX(mipWidth, 4) * TEXDB_MAX(mipHeight, 4);
    case GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG:
    case GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG:
        return (TEXDB_MAX(mipWidth, 8) * TEXDB_MAX(mipHeight, 8) * 4 + 7) / 8u;
    case GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG:
    case GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG:
        return (TEXDB_MAX(mipWidth, 16) * TEXDB_MAX(mipHeight, 8) * 2 + 7) / 8u;
    }

    return 0;
}

// The four 16-byte formats are one case group: with two (DXT3/5 and PVRTC 4bpp), the inlined copies in LoadDataFile
// have one more block before register allocation (branch folding merges the two `16` blocks later, so the code is
// the same). Its slots lengthen the container pointer's live range (the first copy's `ldrh [x19, #2]!` to the
// second copy's `ldrh [x19]`) to tie inlined RLEDecompress's `end` and outlast its `segSize + 2`, so the greedy
// allocator's longest-first queue took the container before them: on arm64 it got x25 instead of x19, and
// `dataPos + 16` x9 instead of x20 (an AArch64 debug clang's -debug-only=regalloc). armv7 is the same either way.
unsigned int TextureListing::GetRLESegSize() const
{
    switch (format)
    {
    case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
    case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
        return 8;
    case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
    case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
    case GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG:
    case GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG:
        return 16;
    case GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG:
    case GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG:
        return 32;
    case GL_ETC1_RGB8_OES:
        return 8;
    }

    return 4;
}

// The case order isn't in the line table; this one is tools/permuter.py --cases's, the order that gives the
// original's compare tree and its three separate TF_RGBA_8888 blocks.
RQTextureFormat TextureListing::GetRQFormat() const
{
    switch (format)
    {
    case GL_LUMINANCE:
        return TF_L_8;
    case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
        return TF_DXT5;
    case GL_UNSIGNED_SHORT_5_5_5_1:
        return TF_RGBA_5551;
    case GL_LUMINANCE_ALPHA:
        return TF_LA_88;
    case GL_UNSIGNED_SHORT_4_4_4_4:
        return TF_RGBA_4444;
    case GL_UNSIGNED_SHORT_5_6_5:
        return TF_RGB_565;
    case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
        return TF_DXT3;
    case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
        return TF_DXT1A;
    case GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG:
        return TF_PVR_4BPP_RGBA;
    case GL_COMPRESSED_RGB_PVRTC_2BPPV1_IMG:
        return TF_PVR_2BPP_RGB;
    case GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG:
        return TF_PVR_2BPP_RGBA;
    default:
        return TF_RGBA_8888;
    case GL_UNSIGNED_BYTE:
        return TF_RGBA_8888;
    case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
        return TF_DXT1;
    case GL_ETC1_RGB8_OES:
        return TF_ETC1;
    case GL_COMPRESSED_RGB_PVRTC_4BPPV1_IMG:
        return TF_PVR_4BPP_RGB;
    }
}

TextureListingContainer::~TextureListingContainer()
{
    if (ownsData)
        free(data);

    data = NULL;
    dataSize = 0;
}

inline bool ParseIntParam(const char *str, const char *start, unsigned int *var)
{
    const int length = strlen(start);

    if (!strncmp(str, start, length))
    {
        *var = atoi(str + length);
        return true;
    }

    return false;
}

TextureDatabase::~TextureDatabase()
{
    for (unsigned int i = 0; i < entries.n(); i++)
    {
        free((void *)entries[i].name);

        // the flag itself, not IsAffiliate(): the original inlines no accessor here (its DWARF)
        if (entries[i].flags & TDBFLAG_AFFILIATE)
            free((void *)entries[i].matchingName);
    }

    for (unsigned int i = 0; i < categories.n(); i++)
    {
        free((void *)categories[i].name);
    }

    for (unsigned int i = 0; i < toFree.n(); i++)
    {
        free(toFree[i]);
    }

    free((void *)name);
}

void TextureDatabase::LoadEntry(char *line, bool hashName)
{
    TextureCategory newCategory;
    TextureDatabaseEntry newEntry;

    memset(&newEntry, 0, sizeof(newEntry));
    newEntry.format = F_CMPHIGH;
    newEntry.flags = TDBFLAG_MIPMAPS;
    newEntry.detailTiling = TEXDB_DEFAULT_DETAIL_TILING;

    bool isCategory = false;

    newCategory.name = NULL;
    newCategory.onFootPriority = 0;
    newCategory.slowCarPriority = 0;
    newCategory.fastCarPriority = 0;
    newCategory.defaultFormat = F_CMPHIGH;
    newCategory.defaultStreamMode = SM_Streamed;

    const char *optionStart = line;
    const char *nextSpace;
    bool formatSpecified = false;
    bool streamSpecified = false;

    do
    {
        if (*optionStart == '"')
        {
            optionStart++;
            const char *endQuote = strchr(optionStart, '"');
            nextSpace = strchr(endQuote, ' ');
            *(char *)endQuote = '\0';
        }
        else
        {
            nextSpace = strchr(optionStart, ' ');
        }

        if (nextSpace)
            *(char *)nextSpace = '\0';

        const char *equals = strchr(optionStart, '=');
        unsigned int var;

        if (isCategory)
        {
            if (!strncmp(optionStart, "name=", 5))
                newCategory.name = strdup(optionStart + 5);
            else if (ParseIntParam(optionStart, "onfoot=", &var))
                newCategory.onFootPriority = var;
            else if (ParseIntParam(optionStart, "slow=", &var))
                newCategory.slowCarPriority = var;
            else if (ParseIntParam(optionStart, "fast=", &var))
                newCategory.fastCarPriority = var;
            else if (ParseIntParam(optionStart, "defaultformat=", &var))
                newCategory.defaultFormat = var;
            else if (ParseIntParam(optionStart, "defaultstream=", &var))
                newCategory.defaultStreamMode = var;
        }
        else if (!equals)
        {
            newEntry.name = strdup(optionStart);
            newEntry.nameHash = HashString(optionStart);
        }
        else if (ParseIntParam(optionStart, "cat=", &var))
        {
            if (newEntry.name)
                newEntry.category = var;
            else
                isCategory = true;
        }
        else if (ParseIntParam(optionStart, "format=", &var))
        {
            newEntry.format = var;
            formatSpecified = true;

            if (newEntry.format == F_RUNTIME)
                newEntry.streamMode = SM_Immediate;
        }
        else if (ParseIntParam(optionStart, "mipmode=", &var))
        {
            if (var)
                newEntry.flags |= TDBFLAG_MIPMAPS;
            else
                newEntry.flags &= ~TDBFLAG_MIPMAPS;
        }
        else if (ParseIntParam(optionStart, "hassibling=", &var))
        {
            if (var)
                newEntry.flags |= TDBFLAG_HASSIBLING;
            else
                newEntry.flags &= ~TDBFLAG_HASSIBLING;
        }
        else if (ParseIntParam(optionStart, "hasbias=", &var))
        {
            if (var)
                newEntry.flags |= TDBFLAG_MIPBIAS;
            else
                newEntry.flags &= ~TDBFLAG_MIPBIAS;
        }
        else if (ParseIntParam(optionStart, "camnorm=", &var))
        {
            if (var)
                newEntry.flags |= TDBFLAG_CAMNORMALS;
            else
                newEntry.flags &= ~TDBFLAG_CAMNORMALS;
        }
        else if (ParseIntParam(optionStart, "forcez=", &var))
        {
            if (var)
                newEntry.flags |= TDBFLAG_FORCEZOFF;
            else
                newEntry.flags &= ~TDBFLAG_FORCEZOFF;
        }
        else if (ParseIntParam(optionStart, "decalz=", &var))
        {
            if (var)
                newEntry.flags |= TDBFLAG_DECALZ;
            else
                newEntry.flags &= ~TDBFLAG_DECALZ;
        }
        else if (ParseIntParam(optionStart, "noalphatest=", &var))
        {
            if (var)
                newEntry.flags |= TDBFLAG_NOALPHATEST;
            else
                newEntry.flags &= ~TDBFLAG_NOALPHATEST;
        }
        else if (ParseIntParam(optionStart, "hasdetail=", &var))
        {
            if (var)
            {
                newEntry.flags |= TDBFLAG_HASDETAIL;
                newEntry.detailTexture = var;
            }
            else
            {
                newEntry.flags &= ~TDBFLAG_HASDETAIL;
            }
        }
        else if (ParseIntParam(optionStart, "isdetail=", &var))
        {
            if (var)
            {
                newEntry.flags |= TDBFLAG_ISDETAIL;
                newEntry.detailTexture = var;
            }
            else
            {
                newEntry.flags &= ~TDBFLAG_ISDETAIL;
            }
        }
        else if (ParseIntParam(optionStart, "detailtile=", &var))
        {
            if (var)
                newEntry.detailTiling = var;
        }
        else if (ParseIntParam(optionStart, "alphamode=", &var))
        {
            newEntry.alphaFormat = (TDBAlphaFormat)var;
        }
        else if (ParseIntParam(optionStart, "streammode=", &var))
        {
            newEntry.streamMode = var;
            streamSpecified = true;
        }
        else if (ParseIntParam(optionStart, "width=", &var))
        {
            newEntry.width = var;
        }
        else if (ParseIntParam(optionStart, "height=", &var))
        {
            newEntry.height = var;
        }
        else if (!strncmp(optionStart, "affiliate=", 10))
        {
            newEntry.flags |= TDBFLAG_AFFILIATE;
            newEntry.matchingName = strdup(optionStart + 10);
        }

        optionStart = nextSpace + 1;
    } while (nextSpace);

    if (isCategory)
    {
        categories.Add(newCategory);
    }
    else
    {
        if (!formatSpecified)
            newEntry.format = categories[newEntry.category].defaultFormat;

        if (!streamSpecified)
            newEntry.streamMode = categories[newEntry.category].defaultStreamMode;

        if (newEntry.flags & TDBFLAG_ISDETAIL)
            newEntry.streamMode = SM_Immediate;

        entries.Add(newEntry);
    }
}

bool TextureDatabase::LoadEntries(bool hashNames, bool fromBackup)
{
    char buff[TEXDB_PATH_SIZE];

    if (!fromBackup)
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.txt", name, name);
    else
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.txt.bak", name, name);

    OSFile listFile;
    OSFileError err = OS_FileOpen(OSFDA_Storage, &listFile, buff, OSFAT_Read);

    if (err != OSFE_NoError)
        return false;

    unsigned int fileSize = OS_FileSize(listFile);
    char *totalBuffer = (char *)malloc(fileSize);

    if (OS_FileRead(listFile, totalBuffer, fileSize) != OSFE_NoError)
    {
        free(totalBuffer);
        return false;
    }

    OS_FileClose(listFile);

    unsigned int curChar = 0;
    char *curByte = totalBuffer;
    char curLine[512];

    while (fileSize--)
    {
        const char readMe = *curByte++;

        if (readMe == '\n')
        {
            curLine[curChar] = '\0';

            if (curChar >= 2)
            {
                LoadEntry(curLine, false);
                curChar = 0;
            }
        }
        else if (readMe != '\r')
        {
            curLine[curChar++] = readMe;
        }
    }

    if (curChar >= 2)
    {
        curLine[curChar] = '\0';
        LoadEntry(curLine, false);
    }

    free(totalBuffer);

    if (categories.n() == 0)
    {
        TextureCategory defaultCategory;

        defaultCategory.name = strdup("Default");
        defaultCategory.onFootPriority = 5;
        defaultCategory.slowCarPriority = 5;
        defaultCategory.fastCarPriority = 5;

        categories.Add(defaultCategory);
    }

    if (hashNames)
    {
        for (unsigned int i = 0; i < entries.n(); i++)
        {
            const TextureDatabaseEntry &curEntry = entries[i];

            if (strlen(curEntry.name) >= TEXDB_HASHED_NAME_LENGTH)
            {
                TextureDatabaseEntry newEntry;

                memset(&newEntry, 0, sizeof(newEntry));
                newEntry.name = strdup(curEntry.name);
                ((char *)newEntry.name)[TEXDB_HASHED_NAME_LENGTH - 1] = '\0';
                newEntry.nameHash = HashString(newEntry.name);
                newEntry.flags = TDBFLAG_AFFILIATE;
                newEntry.matchingName = strdup(curEntry.IsAffiliate() ? curEntry.matchingName : curEntry.name);

                entries.Add(newEntry);
            }
        }
    }

    return true;
}

// The columns put a few statements in another shape, written so here with the same bytes on both builds: line 655's
// `cont.data = dataPos` (depth 3, before the segSize block at 657) is the first arm of the rleToken test; the listing,
// entrySize and rleToken reads have the statement's column (633:3, 641:3, 642:3: memcpy calls, not loads, which take
// the `*`'s column); toMalloc stops before the `+ 64`, which goes in malloc's argument (659:31, the add, after
// malloc's 659:16); OS_FileRead's result is cast away (613:8; err's location list has no second range).
// On arm64 its two x19/x20 registers depend on GetRLESegSize's case groups (see there).
bool TextureDatabase::LoadDataFile(const char *filename, TDBArray<TextureListingContainer> &intoArray)
{
    OSFile file;
    OSFileError err = OS_FileOpen(OSFDA_Storage, &file, filename, OSFAT_Read);

    if (err != OSFE_NoError)
        return false;

    unsigned int size = OS_FileSize(file);
    void *fileData = malloc(size);

    (void)OS_FileRead(file, fileData, size);
    OS_FileClose(file);

    RwUInt8 *dataPos = (RwUInt8 *)fileData;
    unsigned int sizeLeft = size;

    for (unsigned int i = 0; i < entries.n(); i++)
    {
        TextureListingContainer &cont = intoArray[intoArray.AddZeroed(1)];

        if (entries[i].IsAffiliate())
            continue;

        if (sizeLeft < 8)
        {
            intoArray.Dealloc();
            free(fileData);
            return false;
        }

        memcpy(&cont.listing, dataPos, sizeof(TextureListing));
        cont.dataSize = cont.listing.GetTotalSize();

        unsigned int entrySize;
        unsigned int rleToken = 0;

        memcpy(&entrySize, dataPos + 8, sizeof(entrySize));
        memcpy(&rleToken, dataPos + 12, sizeof(rleToken));

        dataPos += 16;
        sizeLeft -= 16;

#ifdef SAMP_BUILD
        if (entrySize < 4 || sizeLeft < entrySize - 4)
#else
        if (sizeLeft < entrySize - 4)
#endif
        {
            intoArray.Dealloc();
            free(fileData);
            return false;
        }

        if (!rleToken)
        {
            cont.data = dataPos;
        }
        else
        {
            const unsigned int segSize = cont.listing.GetRLESegSize();
#ifdef SAMP_BUILD
            if (segSize == 0 || cont.dataSize == 0 || cont.dataSize > 64u * 1024u * 1024u)
            {
                intoArray.Dealloc();
                free(fileData);
                return false;
            }
            const unsigned int toMalloc = (cont.dataSize + segSize - 1) & -segSize;

            cont.data = malloc(toMalloc + 64);
            if (!cont.data)
            {
                intoArray.Dealloc();
                free(fileData);
                return false;
            }
            memset(cont.data, 0, toMalloc + 64);
            cont.ownsData = true;

            RLEDecompressSafe((unsigned char *)cont.data, cont.dataSize, dataPos, entrySize - 4, segSize, rleToken);
#else
            const unsigned int toMalloc = (cont.dataSize + segSize - 1) & -segSize;

            cont.data = malloc(toMalloc + 64);
            cont.ownsData = true;

            RLEDecompress((unsigned char *)cont.data, cont.dataSize, dataPos, cont.listing.GetRLESegSize(), rleToken);
#endif
        }

        dataPos += entrySize - 4;
        sizeLeft -= entrySize - 4;
    }

    toFree.Add(fileData);

    return true;
}

bool TextureDatabase::LoadThumbs(TextureDatabaseFormat forFormat, bool setEntries)
{
    char buff[TEXDB_PATH_SIZE];

    switch (forFormat)
    {
    case DF_UNC:
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.unc.tmb", name, name);
        break;
    case DF_DXT:
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.dxt.tmb", name, name);
        break;
    case DF_360:
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.360.tmb", name, name);
        break;
    case DF_PS3:
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.ps3.tmb", name, name);
        break;
    case DF_PVR:
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.pvr.tmb", name, name);
        break;
    case DF_ETC:
        snprintf(buff, TEXDB_PATH_SIZE, "texdb/%s/%s.etc.tmb", name, name);
        break;
    }

    return LoadDataFile(buff, thumbs[forFormat]);
}

void TextureDatabase::GetPNGFilename(char *pngBuffer, const char *entryName)
{
    snprintf(pngBuffer, 256, "texdb/%s/src/%s.png", name, entryName);
}

bool TextureDatabase::LoadDataOffsets(TextureDatabaseFormat forFormat, TDBArray<unsigned int> &offsets,
                                      OSFile &filePointer, bool createTOC)
{
    char filename[256];
    char datFilename[256];
    char tocFilename[256];

    switch (forFormat)
    {
    case DF_UNC:
        return true;
    case DF_DXT:
        snprintf(filename, 256, "texdb/%s/%s.dxt", name, name);
        break;
    case DF_360:
        snprintf(filename, 256, "texdb/%s/%s.360", name, name);
        break;
    case DF_PS3:
        snprintf(filename, 256, "texdb/%s/%s.ps3", name, name);
        break;
    case DF_PVR:
        snprintf(filename, 256, "texdb/%s/%s.pvr", name, name);
        break;
    case DF_ETC:
        snprintf(filename, 256, "texdb/%s/%s.etc", name, name);
        break;
    }

    snprintf(datFilename, 256, "%s.dat", filename);
    snprintf(tocFilename, 256, "%s.toc", filename);

    OSFileError err = OS_FileOpen(OSFDA_Storage, &filePointer, datFilename, OSFAT_Read);

    if (err != OSFE_NoError)
        return false;

    unsigned int dataSize = OS_FileSize(filePointer);

    offsets.Clear();

    if (!createTOC)
    {
        OSFile tocFile;

        if (OS_FileOpen(OSFDA_Storage, &tocFile, tocFilename, OSFAT_Read) == OSFE_NoError)
        {
            unsigned int tocSize;

            OS_FileRead(tocFile, &tocSize, sizeof(tocSize));

            if (tocSize == dataSize)
            {
                offsets.AddZeroed(entries.n());
                OS_FileRead(tocFile, &offsets[0], entries.n() * sizeof(unsigned int));
                OS_FileClose(tocFile);
                offsets.Shrink();
                return true;
            }

            OS_FileClose(tocFile);
        }
    }

    unsigned int curPosition = 0;
    unsigned int curSize = 0;
    TextureListing curListing;

    for (unsigned int i = 0; i < entries.n(); i++)
    {
        if (entries[i].IsAffiliate())
        {
            offsets.Add(0xFFFFFFFF);
            continue;
        }

        offsets.Add(curPosition);
        OS_FileSetPosition(filePointer, curPosition);

        OSFileError err = OS_FileRead(filePointer, &curListing, sizeof(TextureListing));

        if (err == OSFE_NoError)
        {
            err = OS_FileRead(filePointer, &curSize, sizeof(curSize));

            if (forFormat == DF_360 || forFormat == DF_PS3)
                curSize = __builtin_bswap32(curSize);
        }

        if (err != OSFE_NoError)
        {
            offsets.Dealloc();
            OS_FileClose(filePointer);
#ifdef SAMP_BUILD
            filePointer = NULL;
#endif
            return false;
        }

        curPosition += curSize + 12;  // the listing and the size before the data
    }

    if (createTOC)
    {
        OSFile tocFile;

        OS_FileOpen(OSFDA_Storage, &tocFile, tocFilename, OSFAT_Write);

        // the consoles' tables are big-endian
        if (forFormat == DF_360 || forFormat == DF_PS3)
        {
            FileWriteEndian(tocFile, (unsigned char *)&dataSize, sizeof(dataSize), 4);
            FileWriteEndian(tocFile, (unsigned char *)&offsets[0], entries.n() * sizeof(unsigned int), 4);
        }
        else
        {
            OS_FileWrite(tocFile, &dataSize, sizeof(dataSize));
            OS_FileWrite(tocFile, &offsets[0], entries.n() * sizeof(unsigned int));
        }

        OS_FileClose(tocFile);
    }

    offsets.Shrink();

    return true;
}
