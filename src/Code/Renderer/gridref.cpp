#include "gridref.h"
#include "../Core/fileMgr.h"
#include "../Core/FileLoader.h"
#include "../Core/player.h"
#include "../Maths/Vector.h"
#include "../../RWMBR/SDK/src/plcore/rwstring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

sGridRefList GridRefList[10];

bool8 CGridRef::displayWalls;
bool8 CGridRef::displayAllTheWalls;
bool8 CGridRef::displayCamCords;
bool8 CGridRef::displayGridRef;

void CGridRef::Init()
{
    char name[32];
    char NewGridX = 0;
    int32 NewGridY = 0;
    char *pLine;

    CFileMgr::SetDir("");

    u_native fid = CFileMgr::OpenFile("DATA\\GRIDREF.DAT", "rb");

    while ((pLine = CFileLoader::LoadLine(fid)))
    {
        if (*pLine == '\0' || *pLine == '#')
        {
            continue;
        }

        sscanf(pLine, "%c%d %s", &NewGridX, &NewGridY, name);

        strcpy(GridRefList[NewGridX - 'A'].grid[NewGridY - 1].Name, rwstrlwr(name));
    }

    CFileMgr::CloseFile(fid);
}

// The map (-3000 to 3000 on both axes) as a 10 by 10 grid of 600-unit squares: columns from the west, rows from the
// north (GRIDREF.DAT's lines name a square as a letter and a row number, "A1" its first)
void CGridRef::GetGridRefPositions(CVector Coors, uint8 *pGridX, uint8 *pGridY)
{
    *pGridX = (Coors.x + 3000.0f) / 600.0f;
    *pGridY = 9 - (uint8)((Coors.y + 3000.0f) / 600.0f);
}

void CGridRef::GetGridRefPositions(uint8 *pGridX, uint8 *pGridY)
{
    CVector posn = FindPlayerCoors(-1);

    GetGridRefPositions(FindPlayerCoors(-1), pGridX, pGridY);
}

char *CGridRef::GetAreaName(uint8 grid_pos_x, uint8 grid_pos_y)
{
    if (grid_pos_x > 9 || grid_pos_y > 9)
    {
        return NULL;
    }

    if (grid_pos_x == 255 || grid_pos_y == 255)
    {
        return NULL;
    }

    return "";
}

int CGridRef::GetArtistBugstarID(uint8 grid_pos_x, uint8 grid_pos_y)
{
    if (grid_pos_x > 9 || grid_pos_y > 9)
    {
        return 0;
    }

    if (grid_pos_x == 255 || grid_pos_y == 255)
    {
        return 0;
    }

    return atoi(GridRefList[grid_pos_x].grid[grid_pos_y].Name);
}
