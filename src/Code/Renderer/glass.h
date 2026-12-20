#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"

class CEntity;
class CFallingGlassPane;
class CPtrList;
class CVector;
class CVehicle;

// CGlass's pools: the glass entities to render this frame and the falling panes
// names ours, not the original's (unconfirmed)
#define MAX_GLASS_ENTITIES 32
#define MAX_FALLING_GLASS_PANES 45

class CFallingGlassPane
{
public:
    CMatrix Matrix;
    CVector MoveSpeed;
    CVector Spin;
    uint32 TimeOfActivation;
    float GroundZ;
    float ScaleShatteredTexture;
    uint8 TriangleType;
    bool Active;
    bool bShattered;
    bool bWindScreen;
    void Update();
    void Render();
};

class CGlass
{
public:
    // GeneratePanesForWindow's TypeOfAccident: the DWARF's anonymous enum in the class (glass.h:93)
    enum
    {
        ALL_AT_ONCE,
        SLOWLY_FROM_POINT,
        SMASH_CAR_WINDSCREEN,
    };

    static UInt32 NumGlassEntities;
    static CEntity *apEntitiesToBeRendered[MAX_GLASS_ENTITIES];
    static CFallingGlassPane aGlassPanes[MAX_FALLING_GLASS_PANES];
    static void Init();
    static void Update();
    static CFallingGlassPane *FindFreePane();
    static void Render();
    static void GeneratePanesForWindow(UInt32 TypeOfAccident, CVector BaseCoors, CVector UpVec, CVector SideVec,
                                       CVector InitialSpeed, CVector CollisionPoint, float ExplodingForce,
                                       bool bShattered, bool bExplosion, Int32 NumberMultiplier, bool bArgWindScreen);
    static void AskForObjectToBeRenderedInGlass(CEntity *pEntity);
    static void RenderEntityInGlass(CEntity *);
    static UInt8 CalcAlphaWithNormal(CVector *pNormal);
    static void RenderHiLightPolys();
    static void RenderShatteredPolys();
    static void RenderReflectionPolys();
    static bool IsObjectGlass(CEntity *pEntity);
    static bool GlassObjectKeepsOwnModel(CEntity *pEntity);
    static void WindowRespondsToCollision(CEntity *pEntity, float ImpulsMagnitude, CVector OtherGuysSpeed,
                                          CVector CollisionCoors, bool bExplosion);
    static void WindowRespondsToSoftCollision(CEntity *pEntity, float ImpulsMagnitude);
    static void WasGlassHitByBullet(CEntity *pEntity, CVector CoorsOfImpact);
    static void WindowRespondsToExplosion(CEntity *pEntity, CVector CoorsOfExplosion);
    static void CarWindscreenShatters(CVehicle *pVehicle, bool bExplosion);
    static bool HasGlassBeenShatteredAtCoors(float CoorsX, float CoorsY, float CoorsZ);
    static void FindWindowSectorList(CPtrList &list, float *pClosestDist, CEntity **ppNearestGlassEnt, float CoorsX,
                                     float CoorsY, float CoorsZ);
    static void BreakGlassPhysically(CVector Coors, float Radius);
};

#include "../Core/Entity.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/AtomicModelInfo.h"

inline bool CGlass::IsObjectGlass(CEntity *pEntity)
{
    if (!pEntity->GetIsTypeObject())
        return false;
    CAtomicModelInfo *pModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->AsAtomicModelInfoPtr();
    if (!pModel)
        return false;
    return pModel->GetIsCodeGlass() || pModel->GetIsArtistGlass();
}

inline bool CGlass::GlassObjectKeepsOwnModel(CEntity *pEntity)
{
    CAtomicModelInfo *pModel = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    return pModel->GetIsArtistGlass();
}
