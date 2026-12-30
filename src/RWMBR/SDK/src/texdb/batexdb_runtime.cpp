#include "batexdb.h"
#include "../../../../Code/FrontEnd/loadingscreen.h"
#include "../../../../OSWrapper/OS_BASE/OS/OSTime.h"
#include "../../driver/mbr/baintogl.h"
#include "../../rq/RenderQueue.h"
#include "../../tool/png/rtpng.h"
#include "../baimras.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// defined in Main.cpp
extern "C" bool pumpHack;
// defined in MobileMenu.cpp
bool UseHiDetailPlayer();

void StartTexdbThread()
{
}

void StopTexdbThread()
{
}

inline int GetTexelsPerSecond()
{
    if (RQHasCap(RQC_SlowGPU))
        return 225280;

    if (RQHasCap(RQC_IsMali))
        return 768000;

    return 512000;
}

bool IsLowSpecDevice()
{
    return false;
}

int GetMaxStorage()
{
    return 0x2D00000;
}

void CheckForPump()
{
    static unsigned int lastPump = OS_TimeMS();
    int currentTime = OS_TimeMS();

    if (currentTime - lastPump > 33)
    {
        CLoadingScreen::Pump();
        lastPump = currentTime;
    }
}

RwRaster *TextureListingContainer::CreateRaster(const TextureDatabaseEntry &forEntry) const
{
    // the pixel format is chosen after the alpha and format tests: this unit's DWARF meets RwRasterFormat only after
    // TDBAlphaFormat and TDBFormat (the line table has the test on its own line, with no code from the declaration)
    unsigned int flags = rwRASTERTYPETEXTURE;

    if (forEntry.alphaFormat == AF_None && forEntry.format != F_RUNTIME)
        flags |= rwRASTERFORMAT888;
    else
        flags |= rwRASTERFORMAT8888;

    if (forEntry.flags & TDBFLAG_MIPMAPS)
        flags |= rwRASTERFORMATMIPMAP;

    RwRaster *raster = RwRasterCreate(forEntry.width, forEntry.height, 32, flags);
    _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(raster);

    rasExt->dxtFormat = forEntry.alphaFormat != AF_None ? 5 : 1;  // DXT5 with alpha, else DXT1
    rasExt->alpha = forEntry.alphaFormat != AF_None;
    rasExt->cube = 0;

    RQTextureFormat destFormat = listing.GetRQFormat();
    const RwUInt32 numMips = listing.GetMipCount();

    rasExt->tex = RQTexture::Create(destFormat, listing.width, listing.height, numMips > 1);

    if (RQIsPowerOf2(listing.width) && RQIsPowerOf2(listing.height))
        rasExt->tex->SetWrap(WM_Repeat, WM_Repeat);
    else
        rasExt->tex->SetWrap(WM_Clamp, WM_Clamp);

    RwUInt32 curWidth = listing.width;
    RwUInt32 curHeight = listing.height;
    RwUInt32 curMip = 0;
    RwUInt8 *curData = (RwUInt8 *)data;

    if (forEntry.format == F_RUNTIME)
    {
        raster->cpPixels = (RwUInt8 *)malloc(curWidth * curHeight * 4);
        raster->privateFlags |= rwRASTERMAINTAINCPU;
        RQTexture::ConvertToRaw32(raster->cpPixels, (unsigned char *)data, curWidth, curHeight, destFormat);
    }

    do
    {
        int mipSize = listing.GetMipSize(curMip);

        rasExt->tex->UploadMip(curMip, curData);

        if (mipSize > listing.GetMipSize(curMip + 1))
            curData += listing.GetMipSize(curMip);
    } while (++curMip < numMips);

    rasExt->tex->SetMipMode(numMips == 1 ? MM_None : MM_LinearLinear);
    raster->dbEntry = (TextureDatabaseEntry *)&forEntry;

    return raster;
}

RwTexture *TextureDatabaseEntry::LoadInstance(const TextureListingContainer &container)
{
    RwRaster *raster = container.CreateRaster(*this);

    if (instance)
    {
        RwRasterDestroy(instance->raster);
        instance->raster = NULL;
        RwTextureSetRaster(instance, raster);
    }
    else
    {
        instance = RwTextureCreate(raster);
        RwTextureSetName(instance, name);
    }

    if (HasMipBias())
    {
        raster->privateFlags |= rwRASTERENHANCEDDETAIL;

        _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(raster);
        rasExt->tex->SetAniso(AM_High);
    }

    if (HasDetailTexture())
        raster->privateFlags |= rwRASTERDETAILTEXTURE;

    if (flags & TDBFLAG_CAMNORMALS)
        raster->privateFlags |= rwRASTERCAMERANORMALS;

    if (flags & TDBFLAG_FORCEZOFF)
        raster->privateFlags |= rwRASTERFORCEZOFF;

    if (flags & TDBFLAG_DECALZ)
        raster->privateFlags |= rwRASTERDECALZ;

    if (flags & TDBFLAG_NOALPHATEST)
        raster->privateFlags |= rwRASTERNOALPHATEST;

    return instance;
}

RwTexture *TextureDatabaseEntry::LoadPNG(const char *filename)
{
    RwImage *pImage = RtPNGImageRead(filename);
    int w, h, d, f;

    RwImageFindRasterFormat(pImage, rwRASTERTYPETEXTURE, &w, &h, &d, &f);

    RwRaster *raster = RwRasterCreate(w, h, d, f);

    RwRasterSetFromImage(raster, pImage);
    raster->dbEntry = this;

    if (instance)
    {
        RwRasterDestroy(instance->raster);
        instance->raster = NULL;
        RwTextureSetRaster(instance, raster);
    }
    else
    {
        instance = RwTextureCreate(raster);
        RwTextureSetName(instance, name);
    }

    RwImageDestroy(pImage);

    return instance;
}

unsigned int TextureDatabaseEntry::Delete()
{
    if (instance->refCount == 1)
    {
        _rwGlRasterExt *ext = RASTEREXTFROMRASTER(instance->raster);
        unsigned int amt = ext->tex->GetWidth() * ext->tex->GetHeight();

        instance->refCount = 0;
        TextureAnnihilate(instance);
        instance = NULL;

        return amt;
    }

    return 0;
}

TDBArray<TextureDatabaseRuntime *> TextureDatabaseRuntime::registered;
TDBArray<TextureDatabaseRuntime *> TextureDatabaseRuntime::loaded;
unsigned int TextureDatabaseRuntime::storedTexels;
char TextureDatabaseRuntime::curParentName[64];
TDBArray<RwTexture *> TextureDatabaseRuntime::detailTextures;
bool TextureDatabaseRuntime::isWriteMode;

int TextureDatabaseRuntime::GetEntry(const char *name, bool &hasSibling)
{
#ifdef SAMP_BUILD
    if (!name || numHashes == 0 || hashOffsets.n() == 0)
        return -1;
#endif
    unsigned int nameHash = HashString(name);
    unsigned int hashEntry = nameHash % numHashes;
    unsigned int startSearch = hashOffsets[hashEntry];
    unsigned int endSearch = hashOffsets[hashEntry + 1];

    for (unsigned int i = startSearch; i < endSearch; i++)
    {
        if (entries[i].nameHash == nameHash)
        {
            hasSibling |= entries[i].HasSiblings();

            if (entries[i].IsAffiliate())
                return GetEntry(entries[i].matchingName, hasSibling);

            return i;
        }
    }

    return -1;
}

RwTexture *TextureDatabaseRuntime::GetRWTexture(int entryNum)
{
    if (entryNum == -1)
        return NULL;

    {
        TextureDatabaseEntry &entry = entries[entryNum];

        if (!entry.GetInstance())
        {
            if (entry.streamMode == SM_Immediate)
            {
                storedTexels += LoadFullTexture(entryNum);
            }
            else
            {
                entry.LoadInstance(thumbs[loadedFormat][entryNum]);
                StreamFullTexture(entryNum);
            }
        }
        else if (entry.status == S_Stopped)
            StreamFullTexture(entryNum);
        else if (entry.status == S_LoadedCanDelete)
            CancelDeletion(entryNum);

        return entry.GetInstance();
    }
}

unsigned int TextureDatabaseRuntime::LoadFullTexture(unsigned int entryIndex)
{
#ifdef SAMP_BUILD
    if (loadedFormat != DF_UNC && (!streamFile || entryIndex >= fullDataOffsets.n()))
    {
        entries[entryIndex].status = S_FullyLoaded;
        if (entries[entryIndex].instance && entries[entryIndex].instance->raster)
        {
            _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(entries[entryIndex].instance->raster);
            if (rasExt && rasExt->tex)
                return rasExt->tex->GetWidth() * rasExt->tex->GetHeight();
        }
        return 0;
    }
#endif
    if (loadedFormat != DF_UNC)
    {
        TextureListingContainer cont;

#ifdef SAMP_BUILD
        if (OS_FileSetPosition(streamFile, fullDataOffsets[entryIndex]) != OSFE_NoError ||
            OS_FileRead(streamFile, &cont.listing, sizeof(TextureListing)) != OSFE_NoError)
        {
            entries[entryIndex].status = S_FullyLoaded;
            return 0;
        }

        cont.dataSize = cont.listing.GetTotalSize();
        cont.ownsData = true;

        unsigned int size = 0;
        unsigned int rleToken = 0;

        if (OS_FileRead(streamFile, &size, sizeof(size)) != OSFE_NoError ||
            OS_FileRead(streamFile, &rleToken, sizeof(rleToken)) != OSFE_NoError ||
            cont.dataSize == 0 || cont.dataSize > 64u * 1024u * 1024u)
        {
            entries[entryIndex].status = S_FullyLoaded;
            return 0;
        }

        if (!rleToken)
        {
            int mallocSize = (cont.dataSize + sizeof(void *) - 1) & ~(sizeof(void *) - 1);

            cont.data = malloc(mallocSize + 64);
            if (!cont.data)
            {
                entries[entryIndex].status = S_FullyLoaded;
                return 0;
            }
            memset(cont.data, 0, mallocSize + 64);
            OS_FileRead(streamFile, cont.data, cont.dataSize);
        }
        else
        {
            const unsigned int segSize = cont.listing.GetRLESegSize();
            if (size <= 4 || size > 64u * 1024u * 1024u || segSize == 0 || segSize > 64)
            {
                entries[entryIndex].status = S_FullyLoaded;
                return 0;
            }

            const unsigned int srcSize = size - 4;
            void *srcData = malloc(srcSize);
            if (!srcData)
            {
                entries[entryIndex].status = S_FullyLoaded;
                return 0;
            }
            memset(srcData, 0, srcSize);
            OS_FileRead(streamFile, srcData, srcSize);

            const unsigned int toMalloc = (cont.dataSize + segSize - 1) & -segSize;
            int mallocSize = (toMalloc + sizeof(void *) - 1) & ~(sizeof(void *) - 1);

            cont.data = malloc(mallocSize + 64);
            if (!cont.data)
            {
                free(srcData);
                entries[entryIndex].status = S_FullyLoaded;
                return 0;
            }
            memset(cont.data, 0, mallocSize + 64);

            RLEDecompressSafe((unsigned char *)cont.data, cont.dataSize, (const unsigned char *)srcData, srcSize,
                              segSize, rleToken);
            free(srcData);
        }
#else
        OS_FileSetPosition(streamFile, fullDataOffsets[entryIndex]);
        OS_FileRead(streamFile, &cont.listing, sizeof(TextureListing));

        cont.dataSize = cont.listing.GetTotalSize();
        cont.ownsData = true;

        unsigned int size = 0;
        unsigned int rleToken = 0;

        OS_FileRead(streamFile, &size, sizeof(size));
        OS_FileRead(streamFile, &rleToken, sizeof(rleToken));

        if (!rleToken)
        {
            int mallocSize = (cont.dataSize + sizeof(void *) - 1) & ~(sizeof(void *) - 1);

            cont.data = malloc(mallocSize + 64);
            memset(cont.data, 0, mallocSize + 64);
            OS_FileRead(streamFile, cont.data, cont.dataSize);
        }
        else
        {
            void *srcData = malloc(size - 4);

            OS_FileRead(streamFile, srcData, size - 4);

            const unsigned int segSize = cont.listing.GetRLESegSize();
            const unsigned int toMalloc = (cont.dataSize + segSize - 1) & -segSize;
            int mallocSize = (toMalloc + sizeof(void *) - 1) & ~(sizeof(void *) - 1);

            cont.data = malloc(mallocSize + 64);
            memset(cont.data, 0, mallocSize + 64);

            RLEDecompress((unsigned char *)cont.data, cont.dataSize, (const unsigned char *)srcData,
                          cont.listing.GetRLESegSize(), rleToken);
            free(srcData);
        }
#endif

        // low-memory devices drop the top mip, except for a category with on-foot priority 10 and runtime-format
        // entries
        if (cont.listing.hasMipChain && RQHasCap(RQC_LowMemory) && cont.listing.width > 4 &&
            categories[entries[entryIndex].category].onFootPriority != 10 && entries[entryIndex].format != F_RUNTIME)
        {
            TextureListingContainer droppedMip;
            memcpy(&droppedMip, &cont, sizeof(TextureListingContainer));
            droppedMip.ownsData = false;

            droppedMip.listing.width /= 2;
            droppedMip.listing.height /= 2;

            unsigned int newSize = droppedMip.listing.GetTotalSize();
            droppedMip.data = (RwUInt8 *)droppedMip.data + cont.dataSize - newSize;
            droppedMip.dataSize = newSize;

            entries[entryIndex].LoadInstance(droppedMip);
        }
        else
        {
            entries[entryIndex].LoadInstance(cont);
        }
    }
    else
    {
        char buff[256];

        GetPNGFilename(buff, entries[entryIndex].name);
        entries[entryIndex].LoadPNG(buff);
    }

    entries[entryIndex].status = S_FullyLoaded;
#ifdef SAMP_BUILD
    if (!entries[entryIndex].instance || !entries[entryIndex].instance->raster)
        return 0;
    _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(entries[entryIndex].instance->raster);
    if (!rasExt || !rasExt->tex)
        return 0;
    return rasExt->tex->GetWidth() * rasExt->tex->GetHeight();
#else
    _rwGlRasterExt *rasExt = RASTEREXTFROMRASTER(entries[entryIndex].instance->raster);

    return rasExt->tex->GetWidth() * rasExt->tex->GetHeight();
#endif
}

void TextureDatabaseRuntime::FullyLoad()
{
    for (unsigned int i = 0; i < entries.n(); i++)
    {
        if (entries[i].IsAffiliate())
            continue;

        if (entries[i].status != S_FullyLoaded)
            storedTexels += LoadFullTexture(i);

        entries[i].instance->refCount++;
    }
}

void TextureDatabaseRuntime::StreamFullTexture(unsigned int entryIndex)
{
#ifdef SAMP_BUILD
    if (loadedFormat != DF_UNC && (!streamFile || entryIndex >= fullDataOffsets.n()))
        return;
#endif
    if (entries[entryIndex].streamMode == SM_PriorityStreamed)
    {
        priorityStreamingQueue.Insert(entryIndex, 0);
        entries[entryIndex].status = S_StreamingIn;
    }
    else
    {
        unrenderedStreamingQueue.Add(entryIndex);
        entries[entryIndex].status = S_StreamingInUnrendered;
    }
}

void TextureDatabaseRuntime::UpdateStreaming(float deltaTime, bool flush)
{
    static int texelOverrun;
    int texelsToStream = (int)(GetTexelsPerSecond() * deltaTime) + texelOverrun;

    if ((int)storedTexels > GetMaxStorage() || flush)
    {
        int desiredAmt = storedTexels - GetMaxStorage();

        if (texelsToStream > 0)
            desiredAmt += texelsToStream * 2;

        for (int i = loaded.n() - 1; i >= 0 && (flush || desiredAmt > 0); i--)
        {
            unsigned int deleted = loaded[i]->DeleteTextures(flush ? GetMaxStorage() : desiredAmt);

            storedTexels -= deleted;
            desiredAmt -= deleted;
        }
    }

    if (!loaded.n())
        return;

    for (unsigned int priority = 0; priority < 3; priority++)
    {
        for (int i = loaded.n() - 1; i >= 0 && (flush || texelsToStream > 0); i--)
        {
            unsigned int streamed =
                loaded[i]->UpdateTextureStreaming(flush ? GetMaxStorage() : texelsToStream, priority);

            storedTexels += streamed;
            texelsToStream -= streamed;
        }
    }

    for (unsigned int i = 0; i < loaded.n(); i++)
        loaded[i]->MarkTexturesAsUnrendered();

    if (texelsToStream < 0 && !flush)
        texelOverrun = texelsToStream;
}

static TDBArray<unsigned int> *compareArray;

int textureCompare(const void *a, const void *b)
{
    return (*compareArray)[*(const unsigned int *)a] < (*compareArray)[*(const unsigned int *)b] ? -1 : 1;
}

unsigned int TextureDatabaseRuntime::UpdateTextureStreaming(unsigned int toStream, unsigned int priorityClass)
{
    unsigned int texelCount = 0;
    TDBArray<unsigned int> *workArray;

    // UpdateStreaming's classes, in its order: priority-streamed entries, those rendered while streaming in, those
    // not rendered yet (newest first)
    switch (priorityClass)
    {
    case 0:
        workArray = &priorityStreamingQueue;
        break;
    case 1:
        workArray = &renderedStreamingQueue;
        break;
    case 2:
        workArray = &unrenderedStreamingQueue;
        break;
    default:
        workArray = NULL;
        break;
    }

    const bool flushing = toStream == GetMaxStorage();
    unsigned int startTime = OS_TimeMS();

    while (true)
    {
        int index = -1;

        if (!workArray->n())
            break;

        if (priorityClass == 2)
        {
            index = workArray->Last();
            workArray->Remove(workArray->n() - 1);
        }
        else
        {
            index = (*workArray)[0];
            workArray->Remove(0);
        }

        texelCount += LoadFullTexture(index);

        if (!flushing && texelCount > toStream)
            break;

        CheckForPump();
    }

    return texelCount;
}

unsigned int TextureDatabaseRuntime::DeleteTextures(unsigned int toDelete)
{
    unsigned int deleted = 0;

    while (deletionQueue.n() && deleted < toDelete)
    {
        unsigned int index = deletionQueue.Last();

        deletionQueue.Remove(deletionQueue.n() - 1);

        unsigned int deletedAmt = entries[index].Delete();

        if (deletedAmt)
        {
            deleted += deletedAmt;
            entries[index].status = S_Inactive;
        }
        else
        {
            entries[index].status = S_FullyLoaded;
        }
    }

    return deleted;
}

void TextureDatabaseRuntime::MarkTexturesAsUnrendered()
{
    if (!renderedStreamingQueue.n())
        return;

    for (unsigned int i = 0; i < renderedStreamingQueue.n(); i++)
        entries[renderedStreamingQueue[i]].status = S_StreamingInUnrendered;

    unrenderedStreamingQueue.AddArray(&renderedStreamingQueue[0], renderedStreamingQueue.n());
    renderedStreamingQueue.Clear();
}

void TextureDatabaseRuntime::SetAsRendered(unsigned int index)
{
    int queueIndex = unrenderedStreamingQueue.Find(index);

    if (queueIndex >= 0)
        unrenderedStreamingQueue.RemoveUnordered(queueIndex);

    renderedStreamingQueue.Add(index);
}

void TextureDatabaseRuntime::StopStreaming(unsigned int index)
{
    unrenderedStreamingQueue.RemoveItemUnordered(index);
    renderedStreamingQueue.RemoveItemUnordered(index);
    priorityStreamingQueue.RemoveItemUnordered(index);
}

void TextureDatabaseRuntime::QueueForDeletion(unsigned int index)
{
    deletionQueue.Add(index);
}

void TextureDatabaseRuntime::CancelDeletion(unsigned int index)
{
    deletionQueue.RemoveItemUnordered(index);
}

void TextureDatabaseRuntime::Register(TextureDatabaseRuntime *toRegister)
{
    if (registered.Find(toRegister) == -1)
        registered.Add(toRegister);
}

void TextureDatabaseRuntime::Unregister(TextureDatabaseRuntime *toUnregister)
{
    int result = registered.Find(toUnregister);

    if (result != -1)
        registered.Remove(result);
}

RwTexture *TextureDatabaseRuntime::GetTexture(const char *name)
{
    if (!registered.n())
        return NULL;

    // a constant false (its DWARF): it and the block below, its declaration 28 lines before the block's in the
    // original, look like a texture dump this build leaves out
    bool dumpTextures = false;

    {
        bool hasSibling = false;
        // the original declares foundDatabase first (its DWARF's lines), but in that order (initialised or not)
        // the registers come out swapped
        int foundIndex = -1;
        int foundDatabase = -1;

        for (unsigned int i = 0; i < registered.n(); i++)
        {
#ifdef SAMP_BUILD
            if (!registered[i])
                continue;
#endif
            int entryNum = registered[i]->GetEntry(name, hasSibling);

            if (entryNum != -1)
            {
                foundIndex = entryNum;
                foundDatabase = i;
            }
        }

        if (hasSibling && curParentName[0])
        {
            char parentedName[128];

            snprintf(parentedName, 128, "%s_%s", name, curParentName);

            for (unsigned int i = 0; i < registered.n(); i++)
            {
#ifdef SAMP_BUILD
                if (!registered[i])
                    continue;
#endif
                int entryNum = registered[i]->GetEntry(parentedName, hasSibling);

                if (entryNum != -1)
                {
                    foundIndex = entryNum;
                    foundDatabase = i;
                }
            }
        }

        if (foundDatabase == -1)
            return NULL;

        return registered[foundDatabase]->GetRWTexture(foundIndex);
    }
}

TextureDatabaseRuntime *TextureDatabaseRuntime::GetDatabaseFor(TextureDatabaseEntry *entry, unsigned int *intoIndex)
{
    for (unsigned int i = 0; i < loaded.n(); i++)
    {
        int index = loaded[i]->GetEntryIndex(entry);

        if (index != -1)
        {
            if (intoIndex)
                *intoIndex = index;

            return loaded[i];
        }
    }

    return NULL;
}

void TextureDatabaseRuntime::RenderingTextureEntry(TextureDatabaseEntry *entry)
{
    if (pumpHack)
        return;

    unsigned int index;
    TextureDatabaseRuntime *db = GetDatabaseFor(entry, &index);

    if (entry->status == S_StreamingInUnrendered)
    {
        entry->status = S_StreamingIn;
        db->SetAsRendered(index);
    }
}

void TextureDatabaseRuntime::CanUnloadTextureEntry(TextureDatabaseEntry *entry)
{
    unsigned int index;
    TextureDatabaseRuntime *db = GetDatabaseFor(entry, &index);

    if (entry->status == S_StreamingInUnrendered || entry->status == S_StreamingIn)
    {
        entry->status = S_Stopped;
        db->StopStreaming(index);
    }
    else if (entry->status == S_FullyLoaded)
    {
        entry->status = S_LoadedCanDelete;
        db->QueueForDeletion(index);
    }
}

void TextureDatabaseRuntime::SetWriteMode(bool withValue)
{
    isWriteMode = withValue;
}

struct EntryIndex
{
    unsigned int index;
    int hash;

    static int sort(const void *a, const void *b)
    {
        const EntryIndex *A = (const EntryIndex *)a;
        const EntryIndex *B = (const EntryIndex *)b;

        return A->hash - B->hash;
    }
};

void TextureDatabaseRuntime::SortEntries(bool justEntries)
{
#ifdef SAMP_BUILD
    if (entries.n() == 0)
        return;
    const bool copyThumbs = !justEntries && thumbs[loadedFormat].n() >= entries.n();
    const bool copyOffsets = !justEntries && fullDataOffsets.n() >= entries.n();
#endif
    numHashes = 1;

    unsigned int sizeCrawl = entries.n() >> 4;

    while (sizeCrawl)
    {
        numHashes <<= 1;
        sizeCrawl >>= 1;
    }

    if (numHashes < 8)
        numHashes = 8;

    TDBArray<EntryIndex> sortedArray(entries.n());
    sortedArray.AddZeroed(entries.n());

    for (unsigned int i = 0; i < entries.n(); i++)
    {
        sortedArray[i].index = i;
        sortedArray[i].hash = entries[i].nameHash % numHashes;
    }

    qsort(&sortedArray[0], sortedArray.n(), sizeof(EntryIndex), EntryIndex::sort);

    TDBArray<TextureDatabaseEntry> newEntries(entries.n());
    TDBArray<TextureListingContainer> newThumbs(entries.n());
    TDBArray<unsigned int> newDataOffsets(entries.n());

    newEntries.AddZeroed(entries.n());
    newThumbs.AddZeroed(entries.n());
    newDataOffsets.AddZeroed(entries.n());

    for (unsigned int i = 0; i < sortedArray.n(); i++)
    {
        memcpy(&newEntries[i], &entries[sortedArray[i].index], sizeof(TextureDatabaseEntry));

        if (!justEntries)
        {
#ifdef SAMP_BUILD
            if (copyThumbs)
                memcpy(&newThumbs[i], &thumbs[loadedFormat][sortedArray[i].index], sizeof(TextureListingContainer));
            if (copyOffsets)
                memcpy(&newDataOffsets[i], &fullDataOffsets[sortedArray[i].index], sizeof(unsigned int));
#else
            memcpy(&newThumbs[i], &thumbs[loadedFormat][sortedArray[i].index], sizeof(TextureListingContainer));
            memcpy(&newDataOffsets[i], &fullDataOffsets[sortedArray[i].index], sizeof(unsigned int));
#endif
        }
    }

    memcpy(&entries[0], &newEntries[0], sizeof(TextureDatabaseEntry) * entries.n());

    if (!justEntries)
    {
#ifdef SAMP_BUILD
        if (copyThumbs)
            memcpy(&thumbs[loadedFormat][0], &newThumbs[0], sizeof(TextureListingContainer) * entries.n());
        if (copyOffsets)
            memcpy(&fullDataOffsets[0], &newDataOffsets[0], sizeof(unsigned int) * entries.n());
#else
        memcpy(&thumbs[loadedFormat][0], &newThumbs[0], sizeof(TextureListingContainer) * entries.n());
        memcpy(&fullDataOffsets[0], &newDataOffsets[0], sizeof(unsigned int) * entries.n());
#endif
    }

    hashOffsets.Clear();
    hashOffsets.Reserve(numHashes + 1);

    for (unsigned int i = 0; i <= numHashes; i++)
        hashOffsets.Add(entries.n());

    for (unsigned int i = 0; i < entries.n(); i++)
    {
        if (hashOffsets[entries[i].nameHash % numHashes] > i)
            hashOffsets[entries[i].nameHash % numHashes] = i;
    }

    entries.Shrink();
    hashOffsets.Shrink();

    if (!justEntries)
    {
#ifdef SAMP_BUILD
        if (copyThumbs)
            thumbs[loadedFormat].Shrink();
        if (copyOffsets)
            fullDataOffsets.Shrink();
#else
        thumbs[loadedFormat].Shrink();
        fullDataOffsets.Shrink();
#endif
    }

    for (unsigned int i = 0; i < sortedArray.n(); i++)
    {
        newThumbs[i].data = NULL;
        newThumbs[i].ownsData = false;
    }
}

void TextureDatabaseRuntime::ReloadEntries()
{
    categories.Clear();

    TDBArray<TextureDatabaseEntry> oldEntries(entries.n());

    oldEntries.AddZeroed(entries.n());
    memcpy(&oldEntries[0], &entries[0], entries.n() * sizeof(TextureDatabaseEntry));
    entries.Clear();

    if (LoadEntries(true, false))
    {
        SortEntries(true);

        for (unsigned int i = 0; i < entries.n(); i++)
        {
            if (entries[i].nameHash != oldEntries[i].nameHash)
                return;
        }

        for (unsigned int i = 0; i < oldEntries.n(); i++)
        {
            entries[i].instance = oldEntries[i].instance;
            entries[i].status = oldEntries[i].status;

            if (!entries[i].IsAffiliate() && entries[i].instance)
            {
                RwRaster *inst = entries[i].instance->raster;

                inst->privateFlags &= ~(rwRASTERFORCEZOFF | rwRASTERCAMERANORMALS | rwRASTERDETAILTEXTURE |
                                        rwRASTERENHANCEDDETAIL | rwRASTERDECALZ | rwRASTERNOALPHATEST);

                if (entries[i].HasMipBias())
                    inst->privateFlags |= rwRASTERENHANCEDDETAIL;

                if (entries[i].HasDetailTexture())
                    inst->privateFlags |= rwRASTERDETAILTEXTURE;

                if (entries[i].flags & TDBFLAG_CAMNORMALS)
                    inst->privateFlags |= rwRASTERCAMERANORMALS;

                if (entries[i].flags & TDBFLAG_FORCEZOFF)
                    inst->privateFlags |= rwRASTERFORCEZOFF;

                if (entries[i].flags & TDBFLAG_DECALZ)
                    inst->privateFlags |= rwRASTERDECALZ;

                if (entries[i].flags & TDBFLAG_NOALPHATEST)
                    inst->privateFlags |= rwRASTERNOALPHATEST;
            }
        }
    }
}

TextureDatabaseRuntime::~TextureDatabaseRuntime()
{
    if (streamFile)
    {
        OS_FileClose(streamFile);
        streamFile = NULL;
    }

    for (unsigned int i = 0; i < entries.n(); i++)
    {
        if (entries[i].IsDetailTexture())
        {
            RwTextureDestroy(detailTextures[entries[i].IsDetailTexture() - 1]);
            detailTextures[entries[i].IsDetailTexture() - 1] = NULL;
        }
    }

    DeleteTextures(GetMaxStorage());

    int index = loaded.Find(this);

    if (index != -1)
        loaded.Remove(index);
}

TextureDatabaseRuntime *TextureDatabaseRuntime::Load(const char *withName, bool fullyLoad,
                                                     TextureDatabaseFormat forcedFormat)
{
    for (unsigned int i = 0; i < loaded.n(); i++)
    {
        if (!strcmp(loaded[i]->name, withName))
            return loaded[i];
    }

    TextureDatabaseRuntime *loadedDB = new TextureDatabaseRuntime(withName);

    if (forcedFormat == DF_Default)
    {
        if (RQHasCap(RQC_PVR))
            loadedDB->loadedFormat = DF_PVR;
        else if (RQHasCap(RQC_DXT) || RQHasCap(RQC_ATC))
            loadedDB->loadedFormat = DF_DXT;
        else
            loadedDB->loadedFormat = DF_ETC;
    }
    else
        loadedDB->loadedFormat = forcedFormat;

    if (!loadedDB->LoadEntries(true, false))
    {
#ifdef SAMP_BUILD
        printf("[TEXDB] Failed to load entries for '%s'\n", withName ? withName : "");
        delete loadedDB;
#endif
        return NULL;  // original bug: leaks loadedDB
    }

#ifdef SAMP_BUILD
    if (loadedDB->entries.n() == 0)
    {
        printf("[TEXDB] Empty entries list for '%s'\n", withName ? withName : "");
        delete loadedDB;
        return NULL;
    }

    {
        // Try preferred format first, then fallbacks, requiring BOTH thumbs and data offsets to succeed.
        // Without this check, a missing/truncated .dat leaves fullDataOffsets empty and crashes in SortEntries().
        TextureDatabaseFormat candidates[4];
        int numCandidates = 0;
        candidates[numCandidates++] = loadedDB->loadedFormat;
        auto addCandidate = [&](TextureDatabaseFormat fmt) {
            for (int i = 0; i < numCandidates; ++i)
                if (candidates[i] == fmt)
                    return;
            if (numCandidates < 4)
                candidates[numCandidates++] = fmt;
        };
        if (RQHasCap(RQC_PVR))
            addCandidate(DF_PVR);
        addCandidate(DF_ETC);
        if (RQHasCap(RQC_DXT) || RQHasCap(RQC_ATC))
            addCandidate(DF_DXT);
        addCandidate(DF_PVR);

        bool loadedOk = false;
        TextureDatabaseFormat initialFmt = loadedDB->loadedFormat;
        for (int i = 0; i < numCandidates; ++i)
        {
            TextureDatabaseFormat fmt = candidates[i];
            loadedDB->loadedFormat = fmt;
            bool thumbsOk = loadedDB->LoadThumbs(fmt, true);
            bool offsetsOk = false;
            if (thumbsOk)
            {
                offsetsOk = loadedDB->LoadDataOffsets(fmt, loadedDB->fullDataOffsets, loadedDB->streamFile, false);
            }
            if (thumbsOk && offsetsOk &&
                loadedDB->thumbs[fmt].n() >= loadedDB->entries.n() &&
                loadedDB->fullDataOffsets.n() >= loadedDB->entries.n())
            {
                if (fmt != initialFmt)
                {
                    printf("[TEXDB] '%s': fell back from fmt=%d to fmt=%d (entries=%u)\n",
                           withName ? withName : "", (int)initialFmt, (int)fmt, loadedDB->entries.n());
                }
                loadedOk = true;
                break;
            }
            printf("[TEXDB] '%s' fmt=%d incomplete (thumbsOk=%d[%u], offsetsOk=%d[%u], entries=%u)\n",
                   withName ? withName : "", (int)fmt,
                   thumbsOk ? 1 : 0, loadedDB->thumbs[fmt].n(),
                   offsetsOk ? 1 : 0, loadedDB->fullDataOffsets.n(),
                   loadedDB->entries.n());
            loadedDB->thumbs[fmt].Dealloc();
            loadedDB->fullDataOffsets.Dealloc();
            if (loadedDB->streamFile)
            {
                OS_FileClose(loadedDB->streamFile);
                loadedDB->streamFile = NULL;
            }
        }
        if (!loadedOk)
        {
            printf("[TEXDB] Failed to load '%s' in any format — skipping database\n",
                   withName ? withName : "");
            delete loadedDB;
            return NULL;
        }
    }
#else
    {
        bool ret = loadedDB->LoadThumbs(loadedDB->loadedFormat, true);
        if (ret)
            loadedDB->LoadDataOffsets(loadedDB->loadedFormat, loadedDB->fullDataOffsets, loadedDB->streamFile, false);
    }
#endif

    loadedDB->SortEntries(false);

    for (unsigned int i = 0; i < loadedDB->entries.n(); i++)
    {
        unsigned int detailIndex;

        if ((detailIndex = loadedDB->entries[i].IsDetailTexture()))
        {
            detailIndex--;

            if (detailIndex >= detailTextures.n())
                detailTextures.AddZeroed(detailIndex - detailTextures.n() + 1);

            detailTextures[detailIndex] = loadedDB->GetRWTexture(i);
            detailTextures[detailIndex]->refCount++;
        }
    }

    loaded.Add(loadedDB);

    if (fullyLoad)
        loadedDB->FullyLoad();

    return loadedDB;
}

void TextureDatabaseRuntime::Unload()
{
    for (unsigned int i = 0; i < entries.n(); i++)
    {
        if (!(entries[i].flags & TDBFLAG_AFFILIATE) && entries[i].instance)
            RwTextureDestroy(entries[i].instance);
    }
}

TextureDatabaseRuntime *TextureDatabaseRuntime::GetDatabase(const char *withName)
{
    if (!strcmp(withName, "player") && UseHiDetailPlayer())
        return GetDatabase("playerhi");

    for (unsigned int i = 0; i < loaded.n(); i++)
    {
        if (!strcmp(loaded[i]->GetName(), withName))
            return loaded[i];
    }

    return NULL;
}

void TextureDatabaseRuntime::ListOverrun()
{
    bool sibling;

    for (unsigned int i = 0; i < registered.n(); i++)
    {
        for (unsigned int tex = 0; tex < registered[i]->entries.n(); tex++)
        {
            TextureDatabaseEntry &entry = registered[i]->entries[tex];

            for (unsigned int j = i + 1; j < registered.n(); j++)
                registered[j]->GetEntry(entry.name, sibling);
        }
    }
}
