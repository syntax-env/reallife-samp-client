#include "inifile.h"
#include "Debug.h"
#include "fileMgr.h"
#include "../Control/carctrl.h"
#include "../Maths/Maths.h"
#include "../Peds/population.h"
#include <stdio.h>

float CIniFile::PedNumberMultiplier = 1.0f;
float CIniFile::CarNumberMultiplier = 1.0f;

void CIniFile::LoadIniFile()
{
    u_native fid;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile("gta3.ini", "r");

    if (fid)
    {
        CFileMgr::ReadLine(fid, gString, 200);
        sscanf(gString, "%f", &PedNumberMultiplier);

        PedNumberMultiplier = MAX(PedNumberMultiplier, 0.5f);
        PedNumberMultiplier = MIN(PedNumberMultiplier, 3.0f);

        CFileMgr::ReadLine(fid, gString, 200);
        sscanf(gString, "%f", &CarNumberMultiplier);

        CarNumberMultiplier = MAX(CarNumberMultiplier, 0.5f);
        CarNumberMultiplier = MIN(CarNumberMultiplier, 3.0f);

        CFileMgr::CloseFile(fid);
    }

    CPopulation::MaxNumberOfPedsInUse = 25;

    CCarCtrl::MaxNumberOfCarsInUse = 12;
}
