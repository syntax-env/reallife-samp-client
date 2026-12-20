// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class COneSheet;
class CVehicle;

class CRubbish
{
public:
    static COneSheet aSheets[48];
    static COneSheet StartEmptyList;
    static COneSheet EndEmptyList;
    static COneSheet StartStaticsList;
    static COneSheet EndStaticsList;
    static COneSheet StartMoversList;
    static COneSheet EndMoversList;
    static bool bRubbishInvisible;
    static Int32 RubbishVisibility;
    static Int32 EmptyOnes;
    static Int32 DesiredRubbishNumber;

    static void Init();
    static void Shutdown();
    static void Update();
    static void Render();
    static Int16 ListSize(COneSheet *);
    static void StirUp(CVehicle *);
    static void SetVisibility(bool bRubbishVisible);
    static void DoOneVortex();
};
