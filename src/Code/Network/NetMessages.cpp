#include "../Animation/AnimBlendAssociation.h"
#include "../Control/phones.h"
#include "../Peds/Ped.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCollisionResponse.h"
#include "../Task/TaskEmergencyServices.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskPolice.h"
#include "../Task/TaskSecondary.h"
#include "../Vehicles/Automobile.h"
#include "../Renderer/specialfx.h"

// a panel's 4-bit status in CDamageManager::m_Panels; name ours, not the original's (unconfirmed)
#define PANEL_STATUS_MASK 0xf

// The animation callbacks a network message can name, by index (0 is none)
#define NUM_CB_FUNCTIONS 45  // name ours, not the original's (unconfirmed)

CAnimBlendAssocationCallback CBArray[NUM_CB_FUNCTIONS] = {
    NULL,
    PhonePutDownCB,
    PhonePickUpCB,
    CPed::FinishJumpCB,
    CPed::RestoreHeadingRateCB,
    CDefaultAnimCallback::DefaultAnimCB,
    CTaskSimpleAnim::FinishRunAnimCB,
    CTaskSimpleThrowProjectile::FinishAnimThrowProjectileCB,
    CTaskSimpleBeKickedOnGround::FinishAnimBeKickedOnGroundCB,
    CTaskSimpleBeHitWhileMoving::FinishAnimBeHitWhileMovingCB,
    CTaskSimpleBeHit::FinishAnimBeHitCB,
    CTaskSimpleGetUp::FinishAnimGetUpCB,
    CTaskSimpleFall::FinishAnimFallCB,
    CTaskSimpleJump::FinishAnimLaunchCB,
    CTaskSimpleDie::FinishAnimDieCB,
    CTaskSimpleSitDown::FinishAnimSitDownCB,
    CTaskSimpleStandUp::FinishAnimStandUpCB,
    CTaskSimpleTurn180::FinishAnimTurn180CB,
    CTaskSimpleCarDrive::FinishAnimCloseDoorRollingCB,
    CTaskSimpleCarAlign::FinishAnimCarAlignCB,
    CTaskSimpleCarOpenDoorFromOutside::FinishAnimCarOpenDoorFromOutsideCB,
    CTaskSimpleCarOpenLockedDoorFromOutside::FinishAnimCarOpenLockedDoorFromOutsideCB,
    CTaskSimplePickUpBike::FinishAnimPickUpBikeCB,
    CTaskSimpleCarCloseDoorFromInside::FinishAnimCarCloseDoorFromInsideCB,
    CTaskSimpleCarCloseDoorFromOutside::FinishAnimCarCloseDoorFromOutsideCB,
    CTaskSimpleCarGetIn::FinishAnimCarGetInCB,
    CTaskSimpleCarShuffle::FinishAnimCarShuffleCB,
    CTaskSimpleCarGetOut::FinishAnimCarGetOutCB,
    CTaskSimpleCarJumpOut::FinishAnimCarJumpOutCB,
    CTaskSimpleCarSlowDragPedOut::FinishAnimCarSlowDragPedOutCB,
    CTaskSimpleCarSlowBeDraggedOut::FinishAnimCarSlowBeDraggedOutCB,
    CTaskSimpleBikeJacked::FinishAnimBikeHitCB,
    CTaskSimpleHitHead::FinishAnimHitHeadCB,
    CTaskSimpleEvasiveStep::FinishAnimEvasiveStepCB,
    CTaskSimpleEvasiveDive::FinishAnimEvasiveDiveCB,
    CTaskSimpleGiveCPR::FinishGiveCPRAnimCB,
    CTaskSimpleArrestPed::FinishAnimArrestPedCB,
    CTaskSimpleShakeFist::FinishAnimShakeFistCB,
    CTaskSimpleInAir::DeleteInAirAnimCB,
    CTaskSimpleLand::FinishAnimLandCB,
    CTaskSimpleFight::FinishMeleeAnimCB,
    CTaskSimpleHoldEntity::FinishAnimHoldEntityCB,
    CTaskSimpleUseGun::FinishGunAnimCB,
    NULL,
    NULL,
};

UInt8 FindCBFunctionID(CAnimBlendAssocationCallback F)
{
    Int32 C;

    for (C = 0; C < NUM_CB_FUNCTIONS; C++)
    {
        if (CBArray[C] == F)
            return C;
    }

    return 0;
}

CAnimBlendAssocationCallback FindCBFunction(UInt8 ID)
{
    return CBArray[ID];
}

// PanelDamage is a CDamageManager::m_Panels: a 4-bit status per panel (ePanels) at bit 4 * panel. Copy each panel's
// status that differs and let the car show it; the rear panels have no SetPanelDamage
void ApplyPanelDamageToCar(UInt32 PanelDamage, CAutomobile *pVeh, bool bDontSpawnStuff)
{
    UInt32 Mask;

    Mask = PANEL_STATUS_MASK << 0;  // FRONT_LEFT_PANEL
    if ((pVeh->Damage.m_Panels & Mask) != (PanelDamage & Mask))
    {
        pVeh->Damage.m_Panels = (pVeh->Damage.m_Panels & ~Mask) | (((PanelDamage >> 0) & PANEL_STATUS_MASK) << 0);
        pVeh->SetPanelDamage(FRONT_LEFT_PANEL, bDontSpawnStuff);
    }

    Mask = PANEL_STATUS_MASK << 4;  // FRONT_RIGHT_PANEL
    if ((pVeh->Damage.m_Panels & Mask) != (PanelDamage & Mask))
    {
        pVeh->Damage.m_Panels = (pVeh->Damage.m_Panels & ~Mask) | (((PanelDamage >> 4) & PANEL_STATUS_MASK) << 4);
        pVeh->SetPanelDamage(FRONT_RIGHT_PANEL, bDontSpawnStuff);
    }

    Mask = PANEL_STATUS_MASK << 8;  // REAR_LEFT_PANEL
    if ((pVeh->Damage.m_Panels & Mask) != (PanelDamage & Mask))
    {
        pVeh->Damage.m_Panels = (pVeh->Damage.m_Panels & ~Mask) | (((PanelDamage >> 8) & PANEL_STATUS_MASK) << 8);
    }

    Mask = PANEL_STATUS_MASK << 12;  // REAR_RIGHT_PANEL
    if ((pVeh->Damage.m_Panels & Mask) != (PanelDamage & Mask))
    {
        pVeh->Damage.m_Panels = (pVeh->Damage.m_Panels & ~Mask) | (((PanelDamage >> 12) & PANEL_STATUS_MASK) << 12);
    }

    Mask = PANEL_STATUS_MASK << 16;  // WINDSCREEN_PANEL
    if ((pVeh->Damage.m_Panels & Mask) != (PanelDamage & Mask))
    {
        pVeh->Damage.m_Panels = (pVeh->Damage.m_Panels & ~Mask) | (((PanelDamage >> 16) & PANEL_STATUS_MASK) << 16);
        pVeh->SetPanelDamage(WINDSCREEN_PANEL, bDontSpawnStuff);
    }

    Mask = PANEL_STATUS_MASK << 20;  // FRONT_BUMPER
    if ((pVeh->Damage.m_Panels & Mask) != (PanelDamage & Mask))
    {
        pVeh->Damage.m_Panels = (pVeh->Damage.m_Panels & ~Mask) | (((PanelDamage >> 20) & PANEL_STATUS_MASK) << 20);
        pVeh->SetBumperDamage(FRONT_BUMPER, bDontSpawnStuff);
    }

    Mask = PANEL_STATUS_MASK << 24;  // REAR_BUMPER
    if ((pVeh->Damage.m_Panels & Mask) != (PanelDamage & Mask))
    {
        pVeh->Damage.m_Panels = (pVeh->Damage.m_Panels & ~Mask) | (((PanelDamage >> 24) & PANEL_STATUS_MASK) << 24);
        pVeh->SetBumperDamage(REAR_BUMPER, bDontSpawnStuff);
    }
}
