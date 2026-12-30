// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stdlib.h>
#include <string.h>
#include "../../../../OSWrapper/OS_BASE/OS/OSFile.h"
#include "../../rq/RQTexture.h"
#include "../baimage.h"
#include "../baraster.h"
#include "../batextur.h"

struct TextureCategory;
struct TextureDatabase;
struct TextureDatabaseEntry;
struct TextureDatabaseRuntime;
struct TextureListingContainer;

enum TDBFormat
{
    F_PNG,
    F_U32,
    F_CMPHIGH,
    F_CMPMED,
    F_CMPLOW,
    F_L8,
    F_LA16,
    F_RUNTIME,
    F_U565,
};

enum TDBAlphaFormat
{
    AF_None,
    AF_OneBit,
    AF_Full,
};

enum TDBStreamingMode
{
    SM_Streamed,
    SM_Immediate,
    SM_PriorityStreamed,
};

enum TDBStatus
{
    S_Inactive,
    S_StreamingInUnrendered,
    S_StreamingIn,
    S_FullyLoaded,
    S_Stopped,
    S_LoadedCanDelete,
};

enum TextureDatabaseFormat
{
    DF_UNC,
    DF_DXT,
    DF_360,
    DF_PS3,
    DF_PVR,
    DF_ETC,
    DF_Default,
    DF_ALL,
};

template <typename T>
struct TDBArray
{
    unsigned int numAlloced;  // 0x0
    unsigned int numEntries;  // 0x4
    T *dataPtr;  // 0x8

    TDBArray()
        : numAlloced(0),
          numEntries(0),
          dataPtr(NULL)
    {
    }
    TDBArray(int allocate)
        : numAlloced(0),
          numEntries(0),
          dataPtr(NULL)
    {
        Preallocate(allocate);
    }
    ~TDBArray() { Dealloc(); }

    void Preallocate(unsigned int additionalAmount) { Reserve(numEntries + additionalAmount); }

    void Reserve(unsigned int numItems)
    {
        if (numItems > numAlloced)
            Realloc(numItems, false);
    }

    unsigned int Add(const T &Item)
    {
        if (numAlloced < numEntries + 1)
            Realloc(numEntries + 1, true);

        dataPtr[numEntries] = Item;
        numEntries++;

        return numEntries - 1;
    }

    unsigned int AddZeroed(unsigned int numToAdd)
    {
        if (numAlloced < numEntries + numToAdd)
            Realloc(numEntries + numToAdd, true);

        memset(&dataPtr[numEntries], 0, numToAdd * sizeof(T));
        numEntries += numToAdd;

        return numEntries - numToAdd;
    }

    void AddArray(const T *Items, unsigned int num)
    {
        if (!num)
            return;

        if (numAlloced < numEntries + num)
            Realloc(numEntries + num, true);

        memmove(&dataPtr[numEntries], Items, num * sizeof(T));
        numEntries += num;
    }

    unsigned int Insert(const T &Item, unsigned int index)
    {
        if (numAlloced < numEntries + 1)
            Realloc(numEntries + 1, true);

        memmove(&dataPtr[index + 1], &dataPtr[index], (numEntries - index) * sizeof(T));
        numEntries++;
        memset(&dataPtr[index], 0, sizeof(T));
        dataPtr[index] = Item;

        return index;
    }

    void Remove(unsigned int index)
    {
        memmove(&dataPtr[index], &dataPtr[index] + 1, (numEntries - 1 - index) * sizeof(T));
        numEntries--;
    }

    void RemoveItemUnordered(const T &Item)
    {
        int index = Find(Item);

        if (index != -1)
            RemoveUnordered(index);
    }

    void RemoveUnordered(unsigned int index)
    {
        dataPtr[index] = *(dataPtr + numEntries - 1);
        numEntries--;
    }

    T &Last() { return dataPtr[numEntries - 1]; }

    void Clear()
    {
        for (unsigned int i = 0; i < numEntries; i++)
            dataPtr[i].~T();

        numEntries = 0;
    }

    void Dealloc()
    {
        Clear();

        if (dataPtr)
        {
            free(dataPtr);
            dataPtr = NULL;
        }

        numAlloced = 0;
    }

    int Find(const T &Item)
    {
        for (unsigned int i = 0; i < numEntries; i++)
        {
            if (dataPtr[i] == Item)
                return i;
        }

        return -1;
    }

    int FindPointer(const T *Item)
    {
        if (Item < dataPtr || Item >= &dataPtr[numEntries])
            return -1;

        return Item - dataPtr;
    }

    unsigned int n() const { return numEntries; }
    T &operator[](unsigned int index) { return dataPtr[index]; }

    void Shrink() { Realloc(numEntries, false); }

protected:
    void Realloc(unsigned int minSize, bool expand)
    {
        unsigned int newSize = expand ? minSize * 3 / 2 + 3 : minSize;

        if (newSize != numAlloced)
        {
            const unsigned int mallocSize = newSize * sizeof(T);
            T *newPtr = (T *)malloc(mallocSize);

            if (dataPtr)
            {
                memmove(newPtr, dataPtr, numEntries * sizeof(T));
                free(dataPtr);
            }

            numAlloced = newSize;
            dataPtr = newPtr;
        }
    }
};

struct TextureListing
{
    unsigned short nameHash;  // 0x0
    unsigned short format;  // 0x2
    unsigned short width;  // 0x4
    unsigned short height : 15;  // 0x6
    unsigned short hasMipChain : 1;  // 0x6

    unsigned int GetTotalSize() const;
    unsigned int GetMipCount() const;
    unsigned int GetMipSize(unsigned int mip) const;
    RQTextureFormat GetRQFormat() const;
    unsigned int GetRLESegSize() const;
};

#pragma pack(push, 1)
struct TextureListingContainer
{
    TextureListing listing;  // 0x0
    void *data;  // 0x8
    unsigned int dataSize;  // 0xc
    bool ownsData;  // 0x10

    ~TextureListingContainer();
    // the tool side's: no definition in the original
    static TextureListingContainer *Create(unsigned int, const TDBArray<RwImage *> &, unsigned short, bool, void *);
    void Write(OSFile, bool, bool);
    RwRaster *CreateRaster(const TextureDatabaseEntry &forEntry) const;
};
#pragma pack(pop)

// packed: the original copies it with __aeabi_memmove and never pairs its stores
#pragma pack(push, 1)
struct TextureCategory
{
    const char *name;  // 0x0
    unsigned int onFootPriority;  // 0x4
    unsigned int slowCarPriority;  // 0x8
    unsigned int fastCarPriority;  // 0xc
    unsigned short defaultFormat;  // 0x10
    unsigned short defaultStreamMode;  // 0x12

    void WriteListEntry(unsigned int, OSFile);  // the tool side's: no definition in the original
};
#pragma pack(pop)

// TextureDatabaseEntry::flags, the entry's options from its list line (LoadEntry's option names in the comments).
// Names ours, not the original's (unconfirmed): the DWARF has none, and only the accessors below name a few.
#define TDBFLAG_MIPMAPS 0x1  // mipmode=
#define TDBFLAG_HASSIBLING 0x2  // hassibling=
#define TDBFLAG_AFFILIATE 0x4  // affiliate=: matchingName names the entry this one shares its texture with
#define TDBFLAG_MIPBIAS 0x8  // hasbias=
#define TDBFLAG_ISDETAIL 0x10  // isdetail=: detailTexture is its 1-based slot in detailTextures
#define TDBFLAG_HASDETAIL 0x20  // hasdetail=: detailTexture is the detail texture's slot
#define TDBFLAG_CAMNORMALS 0x40  // camnorm=
#define TDBFLAG_FORCEZOFF 0x80  // forcez=: z test off
#define TDBFLAG_DECALZ 0x100  // decalz=
#define TDBFLAG_NOALPHATEST 0x200  // noalphatest=

// packed: the DWARF puts width at 0xf and the instance at 0x13
#pragma pack(push, 1)
struct TextureDatabaseEntry
{
    const char *name;
    unsigned int nameHash;
    unsigned short format : 4;
    unsigned short alphaFormat : 4;
    unsigned short streamMode : 4;
    unsigned short status : 4;
    unsigned short flags;  // TDBFLAG_*
    unsigned char category;
    unsigned char detailTexture;
    unsigned char detailTiling;
    unsigned short width;
    unsigned short height;
    union
    {
        RwTexture *instance;
        const char *matchingName;
    };

    // every method the original declares, in its order (its DWARF): the ones without a body are tool-side or
    // unused, with no definition or caller in this library, and only give the units that include this header the
    // DWARF the original's have (TextureDatabaseFormat's enumerators among it)
    void CalculateAlphaFormat(RwImage *);
    unsigned short GetThumbFormat(TextureDatabaseFormat) const;
    unsigned short GetDataFormat(TextureDatabaseFormat) const;
    void WriteListEntry(OSFile, const TextureCategory &);
    TextureListingContainer *CreateThumb(const TDBArray<RwImage *> &, TextureDatabaseFormat, void *) const;
    TextureListingContainer *CreateImage(const TDBArray<RwImage *> &, TextureDatabaseFormat, void *) const;
    RwTexture *GetInstance() const { return instance; }
    RwTexture *LoadInstance(const TextureListingContainer &container);
    RwTexture *LoadPNG(const char *filename);
    void SetMatching(TextureDatabase *, const TextureDatabaseEntry &);
    bool IsAffiliate() const { return (flags & TDBFLAG_AFFILIATE) != 0; }
    bool HasSiblings() const { return (flags & TDBFLAG_HASSIBLING) != 0; }
    bool HasCameraNormals() const;
    bool HasForceZOff() const;
    bool HasMipBias() const { return (flags & TDBFLAG_MIPBIAS) != 0; }
    unsigned int HasDetailTexture() const { return (flags & TDBFLAG_HASDETAIL) ? detailTexture : 0; }
    unsigned int IsDetailTexture() const { return (flags & TDBFLAG_ISDETAIL) ? detailTexture : 0; }
    bool IsDecalZ() const;
    bool IsNoAlphaTest() const;
    unsigned int Delete();
    bool operator==(const TextureDatabaseEntry &other) const;
    bool operator!=(const TextureDatabaseEntry &) const;
};
#pragma pack(pop)

struct TextureDatabase
{
    const char *name;  // 0x4
    TDBArray<TextureCategory> categories;  // 0x8
    TDBArray<TextureDatabaseEntry> entries;  // 0x14
    TDBArray<TextureListingContainer> thumbs[6];  // 0x20
    TDBArray<void *> toFree;  // 0x68
    TextureDatabaseFormat loadedFormat;  // 0x74

    // in the original's order (its DWARF); GetEntry has no definition or caller in the original
    TextureDatabase(const char *withName) { name = strdup(withName); }
    virtual ~TextureDatabase();  // vtable 0
    bool LoadDataOffsets(TextureDatabaseFormat forFormat, TDBArray<unsigned int> &offsets, OSFile &filePointer,
                         bool createTOC);
    int GetEntry(const char *);
    const char *GetName() const { return name; }
    void LoadEntry(char *line, bool hashName);
    bool LoadEntries(bool hashNames, bool fromBackup);
    bool LoadDataFile(const char *filename, TDBArray<TextureListingContainer> &intoArray);
    bool LoadThumbs(TextureDatabaseFormat forFormat, bool setEntries);
    int GetEntryIndex(const TextureDatabaseEntry *entry) { return entries.FindPointer(entry); }
    void GetPNGFilename(char *pngBuffer, const char *entryName);
};

struct TextureDatabaseRuntime : public TextureDatabase
{
    static TDBArray<TextureDatabaseRuntime *> registered;
    static TDBArray<TextureDatabaseRuntime *> loaded;
    static char curParentName[64];
    static TDBArray<RwTexture *> detailTextures;
    static bool isWriteMode;
    TDBArray<unsigned int> priorityStreamingQueue;  // 0x78
    TDBArray<unsigned int> renderedStreamingQueue;  // 0x84
    TDBArray<unsigned int> unrenderedStreamingQueue;  // 0x90
    TDBArray<unsigned int> deletionQueue;  // 0x9c
    OSFile streamFile;  // 0xa8
    static unsigned int storedTexels;
    TDBArray<unsigned int> fullDataOffsets;  // 0xac
    TDBArray<unsigned int> hashOffsets;  // 0xb8
    unsigned int numHashes;  // 0xc4

    TextureDatabaseRuntime(const char *withName)
        : TextureDatabase(withName)
#ifdef SAMP_BUILD
          , streamFile(NULL),
          numHashes(0)
#endif
    {
    }
    virtual ~TextureDatabaseRuntime();  // vtable 0

    int GetEntry(const char *name, bool &hasSibling);
    RwTexture *GetRWTexture(int entryNum);
    unsigned int UpdateTextureStreaming(unsigned int toStream, unsigned int priorityClass);
    unsigned int DeleteTextures(unsigned int toDelete);
    void MarkTexturesAsUnrendered();
    void SetAsRendered(unsigned int index);
    void StopStreaming(unsigned int index);
    void QueueForDeletion(unsigned int index);
    void CancelDeletion(unsigned int index);
    static void UpdateStreaming(float deltaTime, bool flush);
    unsigned int LoadFullTexture(unsigned int entryIndex);
    void StreamFullTexture(unsigned int entryIndex);
    void SortEntries(bool justEntries);
    void ReloadEntries();
    void FullyLoad();
    void Unload();
    static TextureDatabaseRuntime *Load(const char *withName, bool fullyLoad, TextureDatabaseFormat forcedFormat);
    static TextureDatabaseRuntime *GetDatabase(const char *withName);
    static void SetParentName(const char *with) { strcpy(curParentName, with); }
    static void ListOverrun();
    static void Register(TextureDatabaseRuntime *toRegister);
    static void Unregister(TextureDatabaseRuntime *toUnregister);
    static bool IsRegistered(TextureDatabaseRuntime *toCheck) { return registered.Find(toCheck) != -1; }
    static RwTexture *GetTexture(const char *name);
    static TextureDatabaseRuntime *GetDatabaseFor(TextureDatabaseEntry *entry, unsigned int *intoIndex);
    static void RenderingTextureEntry(TextureDatabaseEntry *entry);
    static void CanUnloadTextureEntry(TextureDatabaseEntry *entry);
    static void SetWriteMode(bool withValue);
};

// defined in batexdb.cpp
unsigned int HashString(const char *name);
void RLEDecompress(unsigned char *dest, unsigned int destSize, const unsigned char *source, unsigned int segSize,
                   unsigned int token);
#ifdef SAMP_BUILD
void RLEDecompressSafe(unsigned char *dest, unsigned int destSize, const unsigned char *source,
                       unsigned int sourceSize, unsigned int segSize, unsigned int token);
#endif
