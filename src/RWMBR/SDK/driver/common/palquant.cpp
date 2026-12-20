// Octree palette quantiser shared by the drivers. Shapes that mattered: AllocateToLeaf is tail-recursive (TRE turns
// it into a loop that inlines and unrolls); assignindex/addvolume test depth in a nested if (in the && chain it merges
// with the da test in the first SimplifyCFG and Reassociate moves it ahead); ResolvePalette's declaration order (k
// before next) sets the maxvar loop's registers; InitBranch isn't part of CreateCube; nVol clears origin before
// InitLeaf; the splice table is a 32-entry loop with a shifting mask that clang folds into constants.
// _rwPalQuantMatchImage walks the source rows with a pointer (`*srcLinePixels++`, which leaves srcLinePixels without
// a location in the packed loops, as in the DWARF); the unpacked loops count `while (width--)` with no x (the DWARF's
// x only has locations in the packed loops, and their increment is at the width column); dstLinePixels is set before
// the width (its location list starts in dstpixels' spill slot). The packed loops' bodies are written out, not a
// macro (the line table gives the `if` and each arm's `&=` and `|=` rows of their own, as at 975-984).
#include "palquant.h"
#include "../../src/plcore/badevice.h"
#include "../../src/plcore/balibtyp.h"
#include "../../src/plcore/batypes.h"

typedef unsigned long OctantMap;

// The tree splits on one bit of each of the 4 channels per level (16 children), 5 levels deep: the colours' top 5
// bits. splice[v] spreads v's 5 bits one per nibble, most significant bit in the lowest nibble, so GetOctAdr's OR of
// the four channels' gives each level's child index in turn (Octs & 15, then Octs >> 4)
static OctantMap splice[256];

static void InitLeaf(LeafNode *Leaf)
{
    Leaf->palIndex = 0xff;
    Leaf->weight = 0.0f;
    Leaf->ac.red = Leaf->ac.green = Leaf->ac.blue = Leaf->ac.alpha = 0.0f;
    Leaf->m2 = 0.0f;
}

static void InitBranch(BranchNode *node)
{
    int i;

    for (i = 0; i < 16; i++)
        node->dir[i] = NULL;
}

static OctNode *CreateCube(RwFreeList *fl)
{
    OctNode *cube = (OctNode *)RwFreeListAlloc(fl, 0);

    return cube;
}

static OctantMap GetOctAdr(RwRGBA *c)
{
    int cs = 8 - 5;

    return (splice[c->red >> cs] << 3) | (splice[c->green >> cs] << 2) | (splice[c->blue >> cs] << 1) |
           splice[c->alpha >> cs];
}

static OctNode *AllocateToLeaf(rwPalQuant *pq, OctNode *root, OctantMap Octs, int depth)
{
    if (depth == 0)
        return root;

    if (!root->Branch.dir[Octs & 15])
    {
        OctNode *node;

        node = CreateCube(pq->cubefreelist);
        root->Branch.dir[Octs & 15] = node;
        if (depth == 1)
            InitLeaf(&node->Leaf);
        else
            InitBranch(&node->Branch);
    }

    return AllocateToLeaf(pq, root->Branch.dir[Octs & 15], Octs >> 4, depth - 1);
}

void _rwPalQuantAddImage(rwPalQuant *pq, RwImage *img, RwReal weight)
{
    RwInt32 ColShift;
    RwInt32 width, height, stride;
    RwUInt8 *pixels;
    RwRGBA *palette;

    stride = img->stride;
    pixels = img->cpPixels;
    palette = img->palette;
    height = img->height;

    switch (img->depth)
    {
    case 4:
    case 8:
    {
        while (height--)
        {
            RwUInt8 *linePixels = pixels;

            width = img->width;
            while (width--)
            {
                RwRGBA *color = &palette[*linePixels++];
                RwRGBAReal rColor;
                OctNode *leaf;
                OctantMap Octs;

                Octs = GetOctAdr(color);
                leaf = AllocateToLeaf(pq, pq->root, Octs, 5);

                RwRGBARealFromRwRGBA(&rColor, color);
                leaf->Leaf.weight += weight;
                RwRGBARealScale(&rColor, &rColor, weight);
                RwRGBARealAdd(&leaf->Leaf.ac, &leaf->Leaf.ac, &rColor);

                leaf->Leaf.m2 += weight * (rColor.red * rColor.red + rColor.green * rColor.green +
                                           rColor.blue * rColor.blue + rColor.alpha * rColor.alpha);
            }

            pixels += stride;
        }
        break;
    }
    case 32:
    {
        while (height--)
        {
            RwRGBA *color = (RwRGBA *)pixels;

            width = img->width;
            while (width--)
            {
                RwRGBAReal rColor;
                OctNode *leaf;
                OctantMap Octs;

                Octs = GetOctAdr(color);
                leaf = AllocateToLeaf(pq, pq->root, Octs, 5);

                RwRGBARealFromRwRGBA(&rColor, color);
                leaf->Leaf.weight += weight;
                RwRGBARealScale(&rColor, &rColor, weight);
                RwRGBARealAdd(&leaf->Leaf.ac, &leaf->Leaf.ac, &rColor);

                leaf->Leaf.m2 += weight * (rColor.red * rColor.red + rColor.green * rColor.green +
                                           rColor.blue * rColor.blue + rColor.alpha * rColor.alpha);
                color++;
            }

            pixels += stride;
        }
        break;
    }
    }
}

static void assignindex(OctNode *root, RwRGBA *origin, int depth, box *region, RwInt32 palIndex)
{
    int dr, dg, db, da, width, dR, dG, dB, dA;
    int i;

    if (!root)
        return;

    width = 1 << depth;

    dr = origin->red - region->col1.red;
    dg = origin->green - region->col1.green;
    db = origin->blue - region->col1.blue;
    da = origin->alpha - region->col1.alpha;
    if (dr >= 0 || dg >= 0 || db >= 0 || da >= 0)
        return;

    dR = region->col0.red - origin->red;
    dG = region->col0.green - origin->green;
    dB = region->col0.blue - origin->blue;
    dA = region->col0.alpha - origin->alpha;
    if (dR >= width || dG >= width || dB >= width || dA >= width)
        return;

    if (dr <= -width && dg <= -width && db <= -width && da <= -width)
    {
        if (depth == 0 && dR <= 0 && dG <= 0 && dB <= 0 && dA <= 0)
        {
            root->Leaf.palIndex = (RwUInt8)palIndex;
            return;
        }
    }

    depth--;
    for (i = 0; i < 16; i++)
    {
        RwRGBA suborigin;

        suborigin.red = origin->red + (((i >> 3) & 1) << depth);
        suborigin.green = origin->green + (((i >> 2) & 1) << depth);
        suborigin.blue = origin->blue + (((i >> 1) & 1) << depth);
        suborigin.alpha = origin->alpha + (((i >> 0) & 1) << depth);

        assignindex(root->Branch.dir[i], &suborigin, depth, region, palIndex);
    }
}

static void nAssign(int i, OctNode *root, box *cube)
{
    RwRGBA origin;

    origin.red = origin.green = origin.blue = origin.alpha = 0;

    assignindex(root, &origin, 5, cube, i);
}

static void addvolume(OctNode *root, RwRGBA *origin, int depth, box *region, LeafNode *volume)
{
    int dr, dg, db, da, width, dR, dG, dB, dA;
    int i;

    if (!root)
        return;

    width = 1 << depth;

    dr = origin->red - region->col1.red;
    dg = origin->green - region->col1.green;
    db = origin->blue - region->col1.blue;
    da = origin->alpha - region->col1.alpha;
    if (dr >= 0 || dg >= 0 || db >= 0 || da >= 0)
        return;

    dR = region->col0.red - origin->red;
    dG = region->col0.green - origin->green;
    dB = region->col0.blue - origin->blue;
    dA = region->col0.alpha - origin->alpha;
    if (dR >= width || dG >= width || dB >= width || dA >= width)
        return;

    if (dr <= -width && dg <= -width && db <= -width && da <= -width)
    {
        if (depth == 0 && dR <= 0 && dG <= 0 && dB <= 0 && dA <= 0)
        {
            volume->weight += root->Leaf.weight;
            RwRGBARealAdd(&volume->ac, &volume->ac, &root->Leaf.ac);
            volume->m2 += root->Leaf.m2;
            return;
        }
    }

    depth--;
    for (i = 0; i < 16; i++)
    {
        RwRGBA suborigin;

        suborigin.red = origin->red + (((i >> 3) & 1) << depth);
        suborigin.green = origin->green + (((i >> 2) & 1) << depth);
        suborigin.blue = origin->blue + (((i >> 1) & 1) << depth);
        suborigin.alpha = origin->alpha + (((i >> 0) & 1) << depth);

        addvolume(root->Branch.dir[i], &suborigin, depth, region, volume);
    }
}

static void nVol(LeafNode *Node, OctNode *root, box *cube)
{
    RwRGBA origin;

    origin.red = origin.green = origin.blue = origin.alpha = 0;
    InitLeaf(Node);

    addvolume(root, &origin, 5, cube, Node);
}

static RwReal nVar(OctNode *root, box *cube)
{
    LeafNode Node;

    nVol(&Node, root, cube);

    return Node.m2 - (Node.ac.red * Node.ac.red + Node.ac.green * Node.ac.green + Node.ac.blue * Node.ac.blue +
                      Node.ac.alpha * Node.ac.alpha) /
                         Node.weight;
}

#define NMAXIMIZECASE(_comp) \
    for (i = cube->col0._comp; i < cube->col1._comp; i++) \
    { \
        infcube.col1._comp = (RwUInt8)i; \
        nVol(&left, root, &infcube); \
        RwRGBARealSub(&right.ac, &whole->ac, &left.ac); \
        right.weight = whole->weight - left.weight; \
        if (left.weight > 0.0f && right.weight > 0.0f) \
        { \
            val = (left.ac.red * left.ac.red + left.ac.green * left.ac.green + left.ac.blue * left.ac.blue + \
                   left.ac.alpha * left.ac.alpha) / \
                  left.weight; \
            val += (right.ac.red * right.ac.red + right.ac.green * right.ac.green + right.ac.blue * right.ac.blue + \
                    right.ac.alpha * right.ac.alpha) / \
                   right.weight; \
            if (val > maxsum) \
            { \
                maxsum = val; \
                *cut = i; \
            } \
            else if (val < lastval) \
            { \
                return maxsum; \
            } \
            lastval = val; \
        } \
    }

static RwReal nMaximize(OctNode *root, box *cube, RwInt32 dir, RwInt32 *cut, LeafNode *whole)
{
    box infcube;
    LeafNode left, right;
    RwReal maxsum, val, lastval;
    RwInt32 i;

    *cut = -1;
    infcube = *cube;
    maxsum = 0.0f;
    lastval = 0.0f;

    switch (dir)
    {
    case 1:
        NMAXIMIZECASE(red);
        break;
    case 2:
        NMAXIMIZECASE(green);
        break;
    case 3:
        NMAXIMIZECASE(blue);
        break;
    case 4:
        NMAXIMIZECASE(alpha);
        break;
    }

    return maxsum;
}

static RwBool nCut(OctNode *root, box *set1, box *set2)
{
    LeafNode whole;
    RwInt32 cutr, cutg, cutb, cuta;
    RwReal maxr, maxg, maxb, maxa;

    nVol(&whole, root, set1);
    maxr = nMaximize(root, set1, 1, &cutr, &whole);
    maxg = nMaximize(root, set1, 2, &cutg, &whole);
    maxb = nMaximize(root, set1, 3, &cutb, &whole);
    maxa = nMaximize(root, set1, 4, &cuta, &whole);

    if (maxr <= 0.0f && maxg <= 0.0f && maxb <= 0.0f && maxa <= 0.0f)
        return FALSE;

    *set2 = *set1;

    if (maxr >= maxg)
    {
        if (maxr >= maxb)
        {
            if (maxr >= maxa)
                set1->col1.red = set2->col0.red = (RwUInt8)cutr;
            else
                set1->col1.alpha = set2->col0.alpha = (RwUInt8)cuta;
        }
        else if (maxb >= maxa)
            set1->col1.blue = set2->col0.blue = (RwUInt8)cutb;
        else
            set1->col1.alpha = set2->col0.alpha = (RwUInt8)cuta;
    }
    else
    {
        if (maxg >= maxb)
        {
            if (maxg >= maxa)
                set1->col1.green = set2->col0.green = (RwUInt8)cutg;
            else
                set1->col1.alpha = set2->col0.alpha = (RwUInt8)cuta;
        }
        else if (maxb >= maxa)
            set1->col1.blue = set2->col0.blue = (RwUInt8)cutb;
        else
            set1->col1.alpha = set2->col0.alpha = (RwUInt8)cuta;
    }

    return TRUE;
}

// One return: the original's three epilogues are all at `return n;` (column 5), not the closing brace (#2632)
static int CountLeafs(OctNode *root, int depth)
{
    int n = 0, i;

    if (root)
    {
        if (depth > 0)
        {
            for (i = 0; i < 16; i++)
                n += CountLeafs(root->Branch.dir[i], depth - 1);
        }
        else
            n = 1;
    }

    return n;
}

static int ExtractNodes(OctNode *root, RwRGBA *palette, int nodeIndex, int depth)
{
    if (root)
    {
        if (depth > 0)
        {
            int i;

            for (i = 0; i < 16; i++)
                nodeIndex = ExtractNodes(root->Branch.dir[i], palette, nodeIndex, depth - 1);
        }
        else
        {
            const RwReal scale = (root->Leaf.weight > 0.0f) ? (255.9999f / root->Leaf.weight) : 0.0f;
            RwInt32 quantize;

            quantize = (RwInt32)(root->Leaf.ac.red * scale);
            palette[nodeIndex].red = (RwUInt8)quantize;
            quantize = (RwInt32)(scale * root->Leaf.ac.green);
            palette[nodeIndex].green = (RwUInt8)quantize;
            quantize = (RwInt32)(scale * root->Leaf.ac.blue);
            palette[nodeIndex].blue = (RwUInt8)quantize;
            quantize = (RwInt32)(scale * root->Leaf.ac.alpha);
            palette[nodeIndex].alpha = (RwUInt8)quantize;

            root->Leaf.palIndex = (RwUInt8)nodeIndex;
            nodeIndex++;
        }
    }

    return nodeIndex;
}

RwInt32 _rwPalQuantResolvePalette(RwRGBA *palette, RwInt32 maxcols, rwPalQuant *pq)
{
    RwInt32 numcols, uniquecols, i, k, next;

    uniquecols = CountLeafs(pq->root, 5);
    if (uniquecols <= maxcols)
    {
        int kk;

        kk = ExtractNodes(pq->root, palette, 0, 5);
        for (; kk < maxcols; kk++)
        {
            palette[kk].red = 0;
            palette[kk].green = 0;
            palette[kk].blue = 0;
            palette[kk].alpha = 0;
        }

        numcols = uniquecols;
    }
    else
    {
        pq->Mcube[0].col0.red = 0;
        pq->Mcube[0].col0.green = 0;
        pq->Mcube[0].col0.blue = 0;
        pq->Mcube[0].col0.alpha = 0;
        pq->Mcube[0].col1.red = 32;
        pq->Mcube[0].col1.green = 32;
        pq->Mcube[0].col1.blue = 32;
        pq->Mcube[0].col1.alpha = 32;
        pq->Mvv[0] = nVar(pq->root, &pq->Mcube[0]);
        for (i = 1; i < maxcols; i++)
        {
            float maxvar;

            next = -1;
            maxvar = 0.0f;
            for (k = 0; k < i; k++)
            {
                if (pq->Mvv[k] > maxvar)
                {
                    maxvar = pq->Mvv[k];
                    next = k;
                }
            }

            if (next == -1)
                break;

            if (nCut(pq->root, &pq->Mcube[next], &pq->Mcube[i]))
            {
                pq->Mvv[next] = nVar(pq->root, &pq->Mcube[next]);
                pq->Mvv[i] = nVar(pq->root, &pq->Mcube[i]);
            }
            else
            {
                pq->Mvv[next] = 0.0f;
                i--;
            }
        }

        for (k = 0; k < maxcols; k++)
        {
            LeafNode Node;

            nAssign(k, pq->root, &pq->Mcube[k]);
            nVol(&Node, pq->root, &pq->Mcube[k]);

            {
                const RwReal scale = (Node.weight > 0.0f) ? (255.9999f / Node.weight) : 0.0f;
                RwInt32 quantize;

                quantize = (RwInt32)(Node.ac.red * scale);
                palette[k].red = (RwUInt8)quantize;
                quantize = (RwInt32)(scale * Node.ac.green);
                palette[k].green = (RwUInt8)quantize;
                quantize = (RwInt32)(scale * Node.ac.blue);
                palette[k].blue = (RwUInt8)quantize;
                quantize = (RwInt32)(scale * Node.ac.alpha);
                palette[k].alpha = (RwUInt8)quantize;
            }
        }

        numcols = maxcols;
    }

    return numcols;
}

// GetIndex keeps the DWARF's `result` local (line 913; the leaf case at 920, the recursion at 924); the code is the
// same as with two returns.
static RwUInt8 GetIndex(OctNode *root, OctantMap Octs, int depth)
{
    RwUInt8 result;

    if (depth == 0)
    {
        result = root->Leaf.palIndex;
    }
    else
    {
        result = GetIndex(root->Branch.dir[Octs & 15], Octs >> 4, depth - 1);
    }

    return result;
}

void _rwPalQuantMatchImage(RwUInt8 *dstpixels, RwInt32 dststride, RwInt32 dstdepth, RwBool dstPacked, rwPalQuant *pq,
                           RwImage *img)
{
    RwUInt32 maxcol, x, width, height, stride;
    RwUInt8 *pixels, *dstLinePixels;
    RwUInt8 nodeIndex;
    OctantMap Octs;

    stride = img->stride;
    pixels = img->cpPixels;

    if (dstdepth == 4 && dstPacked)
    {
        switch (img->depth)
        {
        case 4:
        case 8:
        {
            RwRGBA *palette = img->palette;

            height = img->height;
            while (height--)
            {
                RwUInt8 *srcLinePixels = pixels;

                dstLinePixels = dstpixels;
                width = img->width;
                for (x = 0; x < width; x++)
                {
                    RwRGBA *color = &palette[*srcLinePixels++];

                    Octs = GetOctAdr(color);
                    nodeIndex = GetIndex(pq->root, Octs, 5);
                    if (x & 1)
                    {
                        *dstLinePixels &= 0x0f;
                        *dstLinePixels |= nodeIndex << 4;
                        dstLinePixels++;
                    }
                    else
                    {
                        *dstLinePixels &= 0xf0;
                        *dstLinePixels |= nodeIndex & 0x0f;
                    }
                }

                pixels += stride;
                dstpixels += dststride;
            }
            break;
        }
        case 32:
        {
            height = img->height;
            while (height--)
            {
                RwRGBA *srcLinePixels = (RwRGBA *)pixels;

                dstLinePixels = dstpixels;
                width = img->width;
                for (x = 0; x < width; x++)
                {
                    RwRGBA *color = srcLinePixels++;

                    Octs = GetOctAdr(color);
                    nodeIndex = GetIndex(pq->root, Octs, 5);
                    if (x & 1)
                    {
                        *dstLinePixels &= 0x0f;
                        *dstLinePixels |= nodeIndex << 4;
                        dstLinePixels++;
                    }
                    else
                    {
                        *dstLinePixels &= 0xf0;
                        *dstLinePixels |= nodeIndex & 0x0f;
                    }
                }

                pixels += stride;
                dstpixels += dststride;
            }
            break;
        }
        }
    }
    else
    {
        switch (img->depth)
        {
        case 4:
        case 8:
        {
            RwRGBA *palette = img->palette;

            height = img->height;
            while (height--)
            {
                RwUInt8 *srcLinePixels = pixels;

                dstLinePixels = dstpixels;
                width = img->width;
                while (width--)
                {
                    RwRGBA *color = &palette[*srcLinePixels++];

                    Octs = GetOctAdr(color);
                    nodeIndex = GetIndex(pq->root, Octs, 5);
                    *dstLinePixels++ = nodeIndex;
                }

                pixels += stride;
                dstpixels += dststride;
            }
            break;
        }
        case 32:
        {
            height = img->height;
            while (height--)
            {
                RwRGBA *srcLinePixels = (RwRGBA *)pixels;

                dstLinePixels = dstpixels;
                width = img->width;
                while (width--)
                {
                    RwRGBA *color = srcLinePixels++;

                    Octs = GetOctAdr(color);
                    nodeIndex = GetIndex(pq->root, Octs, 5);
                    *dstLinePixels++ = nodeIndex;
                }

                pixels += stride;
                dstpixels += dststride;
            }
            break;
        }
        }
    }
}

RwBool _rwPalQuantInit(rwPalQuant *pq)
{
    int i, maxval, j;

    maxval = 32;
    for (i = 0; i < maxval; i++)
    {
        OctantMap mask = 0x10000;

        splice[i] = 0;
        for (j = 1; j < maxval; j <<= 1)
        {
            splice[i] |= (i & j) ? mask : 0;
            mask >>= 4;
        }
    }

    pq->Mcube = (box *)RwCalloc(sizeof(box), 256, 0);
    pq->Mvv = (float *)RwCalloc(sizeof(float), 256, 0);
    pq->cubefreelist = RwFreeListCreate(sizeof(OctNode), 64, 4);
    pq->root = CreateCube(pq->cubefreelist);
    InitBranch(&pq->root->Branch);

    return TRUE;
}

static void DeleteOctTree(rwPalQuant *pq, OctNode *root, int depth)
{
    int i;

    if (root)
    {
        if (depth > 0)
        {
            for (i = 0; i < 16; i++)
                DeleteOctTree(pq, root->Branch.dir[i], depth - 1);
        }
        RwFreeListFree(pq->cubefreelist, root);
    }
}

void _rwPalQuantTerm(rwPalQuant *pq)
{
    DeleteOctTree(pq, pq->root, 5);
    pq->root = NULL;
    RwFreeListDestroy(pq->cubefreelist);
    RwFree(pq->Mvv);
    RwFree(pq->Mcube);
}
