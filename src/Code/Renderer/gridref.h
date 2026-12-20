#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"

class CVector;

typedef struct
{
    char Name[32];
} sgrid;

typedef struct
{
    sgrid grid[10];
} sGridRefList;

class CGridRef
{
public:
    static bool8 displayWalls;
    static bool8 displayAllTheWalls;
    static bool8 displayCamCords;
    static bool8 displayGridRef;
    static void Init();
    static void GetGridRefPositions(CVector Coors, uint8 *pGridX, uint8 *pGridY);
    static void GetGridRefPositions(uint8 *pGridX, uint8 *pGridY);
    static char *GetAreaName(uint8 grid_pos_x, uint8 grid_pos_y);
    static int GetArtistBugstarID(uint8 grid_pos_x, uint8 grid_pos_y);
};
