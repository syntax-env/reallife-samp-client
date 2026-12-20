#include "OctTree.h"
#include "../Core/dma.h"
#include "../Templates/Pool.h"

static COctTree *octReducible;
static Int32 octNumber;

Int32 COctTree::ms_level;
bool COctTree::ms_bFailed;

static CPool<COctTree, COctTree> gOctTreePool("OctTree");

COctTree::COctTree()
{
    cc = 0;
    red = 0;
    green = 0;
    blue = 0;
    for (Int32 i = 0; i < OCTTREE_NUM_CHILDREN; i++)
        nextIndex[i] = -1;
    leaf = false;
}

COctTree::~COctTree()
{
    empty();
}

void *COctTree::operator new(size_t nSize)
{
    return gOctTreePool.New();
}

void COctTree::operator delete(void *pMem)
{
    gOctTreePool.Delete((COctTree *)pMem);
}

void COctTree::InitPool(void *pMem, int32 size)
{
    int32 num = size / (sizeof(COctTree) + 1);

    gOctTreePool.Init(num, (COctTree *)pMem, (UInt8 *)pMem + num * sizeof(COctTree));
    gOctTreePool.SetCanDealWithNoMemory(true);
}

void COctTree::ShutdownPool()
{
    gOctTreePool.Flush();
}

void COctTree::empty()
{
    cc = 0;
    red = 0;
    green = 0;
    blue = 0;
    for (Int32 i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
        {
            delete gOctTreePool.GetSlot(nextIndex[i]);
            nextIndex[i] = -1;
        }
    }
    leaf = false;
}

void COctTree::RemoveChildren()
{
    for (Int32 i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
        {
            delete gOctTreePool.GetSlot(nextIndex[i]);
            nextIndex[i] = -1;
        }
    }
}

Int32 COctTree::NoOfChildren()
{
    Int32 no = 0, i;

    for (i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
            no++;
    }

    return no;
}

void COctTree::ReduceTree()
{
    Int32 branches = 0, children = 0, i;

    if (leaf)
        return;

    ms_level++;

    for (i = 0; i < OCTTREE_NUM_CHILDREN; i++)
    {
        if (nextIndex[i] >= 0)
        {
            branches++;
            COctTree *pNext = gOctTreePool.GetSlot(nextIndex[i]);
            pNext->ReduceTree();
            children += pNext->cc;
        }
    }

    // an empty first branch: lines 169-176 of the original leave no code (compiled out?); what was there is
    // unconfirmed, but written as `if (branches >= 2)` the compare comes out differently
    if (branches < 2)
    {
    }
    else
    {
        if (children < octNumber || octReducible == NULL)
        {
            octNumber = children;
            octReducible = this;
        }
    }

    ms_level--;
}

// Each level takes the next bit down of r, g and b (from the top) as a 3-bit child index
bool COctTree::InsertTree(UInt8 r, UInt8 g, UInt8 b)
{
    Int32 branch = (((r << ms_level) >> (OCTTREE_COLOUR_BITS - 3)) & 4) |
                   (((g << ms_level) >> (OCTTREE_COLOUR_BITS - 2)) & 2) |
                   (((b << ms_level) >> (OCTTREE_COLOUR_BITS - 1)) & 1);

    ms_level++;

    // red/green/blue are the sums of every colour inserted below this node and cc their count
    red += r;
    green += g;
    blue += b;
    cc++;

    if (ms_level == OCTTREE_COLOUR_BITS || leaf)
    {
        ms_level = 0;
        Chop();
        return cc == 1;
    }
    else
    {
        COctTree *pNext;

        if (nextIndex[branch] < 0)
        {
            pNext = new COctTree;
            if (pNext == NULL)
            {
                ms_bFailed = true;
                return false;
            }
            nextIndex[branch] = gOctTreePool.GetJustIndex(pNext);
        }
        else
            pNext = gOctTreePool.GetSlot(nextIndex[branch]);

        bool rt = pNext->InsertTree(r, g, b);
        if (ms_bFailed && pNext->cc <= 1)
        {
            delete pNext;
            nextIndex[branch] = -1;
            return false;
        }

        return rt;
    }
}

// Write each leaf's average colour as an RGBA palette entry. ms_level is the next free entry while filling, and a
// leaf's cc becomes its entry's index (what FindNearestColour returns). The entries stay pointer sums:
// pPalette[ms_level * 4 + n] compiles differently
void COctTree::FillPalette(UInt8 *pPalette)
{
    Int32 i;

    if (leaf)
    {
        *(pPalette + ms_level * 4 + 0) = red / (float)cc;
        *(pPalette + ms_level * 4 + 1) = green / (float)cc;
        *(pPalette + ms_level * 4 + 2) = blue / (float)cc;
        *(pPalette + ms_level * 4 + 3) = 128;
        cc = ms_level;
        ms_level++;
    }
    else
    {
        for (i = 0; i < OCTTREE_NUM_CHILDREN; i++)
        {
            if (nextIndex[i] >= 0)
                gOctTreePool.GetSlot(nextIndex[i])->FillPalette(pPalette);
        }
    }
}

int32 COctTree::FindNearestColour(UInt8 r, UInt8 g, UInt8 b)
{
    COctTree *pNode = this;

    while (!pNode->leaf)
    {
        int32 branch = ((r >> (OCTTREE_COLOUR_BITS - 3)) & 4) | ((g >> (OCTTREE_COLOUR_BITS - 2)) & 2) |
                       (b >> (OCTTREE_COLOUR_BITS - 1));

        pNode = gOctTreePool.GetSlot(pNode->nextIndex[branch]);
        r <<= 1;
        g <<= 1;
        b <<= 1;
    }

    return pNode->cc;
}

COctTreeBase::COctTreeBase()
{
}

void COctTreeBase::Init(int32 numColours)
{
    ms_level = 0;
    noOfColsLeft = numColours;
    includeAlpha = false;
    empty();
}

bool COctTreeBase::InsertTree(UInt8 r, UInt8 g, UInt8 b)
{
    ms_level = 0;
    if (COctTree::InsertTree(r, g, b))
    {
        noOfColsLeft--;
        return true;
    }
    return false;
}

bool COctTreeBase::Insert(UInt8 r, UInt8 g, UInt8 b)
{
    do
    {
        ms_bFailed = false;
        if (InsertTree(r, g, b))
        {
            if (noOfColsLeft <= 0)
            {
                octReducible = NULL;
                ReduceTree();
                noOfColsLeft += octReducible->NoOfChildren() - 1;
                octReducible->Chop();
            }
            return true;
        }

        if (!ms_bFailed)
            return false;

        octReducible = NULL;
        ReduceTree();
        noOfColsLeft += octReducible->NoOfChildren() - 1;
        octReducible->Chop();
    } while (ms_bFailed);

    return false;
}

// Merge the tree's smallest reducible nodes until it fits in num colours (one more with the transparent entry)
void COctTreeBase::ReduceBranches(int32 num)
{
    if (includeAlpha)
        num++;

    while (noOfColsLeft < num)
    {
        octReducible = NULL;
        ReduceTree();
        noOfColsLeft += octReducible->NoOfChildren() - 1;
        octReducible->Chop();
    }
}

void COctTreeBase::FillPalette(UInt8 *pPalette)
{
    ms_level = 0;
    if (includeAlpha)
    {
        // entry 0 is kept for the fully transparent colour
        *(UInt32 *)pPalette = 0;
        ms_level = 1;
    }
    COctTree::FillPalette(pPalette);
}
