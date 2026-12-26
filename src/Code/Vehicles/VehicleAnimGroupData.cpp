#include "VehicleAnimGroupData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendHierarchy.h"
#include "../Animation/AnimManager.h"
#include "../Maths/Maths.h"
CVehicleAnimGroup CVehicleAnimGroupData::m_vehicleAnimGroups[30];

int CVehicleAnimGroup::GetGroup(const int index)
{
    int compressedIndex;
    switch (index)
    {
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
        compressedIndex = 1;
        break;
    case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
        compressedIndex = 2;
        break;
    case ANIM_VEH_GETIN_FRONT_LHS:
    case ANIM_VEH_GETIN_FRONT_RHS:
    case ANIM_VEH_GETIN_WINDOW:
        compressedIndex = 3;
        break;
    case ANIM_VEH_GETIN_REAR_LHS:
    case ANIM_VEH_GETIN_REAR_RHS:
        compressedIndex = 4;
        break;
    case ANIM_VEH_PULLOUT_LHS:
    case ANIM_VEH_PULLOUT_RHS:
    case ANIM_VEH_PULLOUT_WINDOW:
        compressedIndex = 5;
        break;
    case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
        compressedIndex = 6;
        break;
    case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
        compressedIndex = 7;
        break;
    case ANIM_VEH_SHUFFLE_LHS:
    case ANIM_VEH_SHUFFLE_RHS:
        compressedIndex = 8;
        break;
    case ANIM_VEH_GETOUT_FRONT_LHS:
    case ANIM_VEH_GETOUT_FRONT_RHS:
        compressedIndex = 9;
        break;
    case ANIM_VEH_GETOUT_REAR_LHS:
    case ANIM_VEH_GETOUT_REAR_RHS:
        compressedIndex = 10;
        break;
    case ANIM_VEH_JACKED_LHS:
    case ANIM_VEH_JACKED_RHS:
        compressedIndex = 11;
        break;
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
        compressedIndex = 12;
        break;
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
        compressedIndex = 13;
        break;
    case ANIM_VEH_JUMPOUT_LHS:
    case ANIM_VEH_JUMPOUT_RHS:
        compressedIndex = 14;
        break;
    case ANIM_VEH_CLOSE_DOOR_ROLLING:
        compressedIndex = 15;
        break;
    case ANIM_VEH_FALL_OUT_LHS:
    case ANIM_VEH_FALL_OUT_RHS:
        compressedIndex = 16;
        break;
    case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
        compressedIndex = 17;
        break;
    default:
        compressedIndex = 0;
        break;
    }

    // k is the animation's bit in m_flags (compressedIndex 0 for those without one): a set bit takes it from the
    // second group
    const int k = (int)CMaths::Pow(2.0f, compressedIndex);
    return (m_flags & k) ? m_secondGroup : m_firstGroup;
}

float CVehicleAnimGroup::ComputeCriticalBlendTime(const int index)
{
    switch (index)
    {
    // An empty case (the function spans lines 101-175 in the original): SimplifyCFG drops it and moves the last case
    // into its slot. The first case in the list fills the holes of arm64's lookup table (its bit mask skips them), and
    // the original's holes hold 4; unconfirmed which value it was
    case ANIM_VEH_PULLOUT_LHS:
        break;
    case ANIM_VEH_JUMPOUT_LHS:
    case ANIM_VEH_JUMPOUT_RHS:
        return m_criticalBlendTimes[JUMP_OUT];
    case ANIM_VEH_ALIGN_LHS:
    case ANIM_VEH_ALIGN_RHS:
    case ANIM_VEH_ALIGNHI_LHS:
    case ANIM_VEH_ALIGNHI_RHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
    case ANIM_VEH_GETIN_FRONT_LHS:
    case ANIM_VEH_GETIN_FRONT_RHS:
    case ANIM_VEH_GETIN_REAR_LHS:
    case ANIM_VEH_GETIN_REAR_RHS:
    case ANIM_VEH_GETIN_WINDOW:
        return m_criticalBlendTimes[GET_IN];
    case ANIM_VEH_GETOUT_FRONT_LHS:
    case ANIM_VEH_GETOUT_FRONT_RHS:
    case ANIM_VEH_GETOUT_REAR_LHS:
    case ANIM_VEH_GETOUT_REAR_RHS:
        return m_criticalBlendTimes[GET_OUT];
    case ANIM_VEH_JACKED_LHS:
    case ANIM_VEH_JACKED_RHS:
        return m_criticalBlendTimes[JACKED_OUT];
    case ANIM_VEH_FALL_OUT_LHS:
    case ANIM_VEH_FALL_OUT_RHS:
        return m_criticalBlendTimes[FALL_OUT];
    }

    return 0.0f;
}

CVector CVehicleAnimGroup::ComputeAnimDoorOffsets(const int offsetType)
{
    if (m_offsets[offsetType].MagnitudeSqr() == 0.0f)
    {
        int animID;
        switch (offsetType)
        {
        case ANIM_OFFSET_GET_IN_REAR_DOOR:
            animID = ANIM_VEH_GETIN_REAR_LHS;
            break;
        case ANIM_OFFSET_GET_IN_WINDOW:
            animID = ANIM_VEH_GETIN_WINDOW;
            break;
        case ANIM_OFFSET_GET_OUT_FRONT_DOOR:
            animID = ANIM_VEH_GETOUT_FRONT_LHS;
            break;
        case ANIM_OFFSET_GET_OUT_REAR_DOOR:
            animID = ANIM_VEH_GETOUT_REAR_LHS;
            break;
        case ANIM_OFFSET_JACKED_LHS:
            animID = ANIM_VEH_JACKED_LHS;
            break;
        case ANIM_OFFSET_JACKED_RHS:
            animID = ANIM_VEH_JACKED_RHS;
            break;
        case ANIM_OFFSET_GET_IN_FRONT_DOOR:
        default:
            animID = ANIM_VEH_GETIN_FRONT_LHS;
            break;
        }

        const int animGroup = GetGroup(animID);
        CAnimBlendStaticAssociation *pAnim =
            CAnimManager::GetAnimAssociation((AssocGroupId)animGroup, (AnimationId)animID);
#ifdef SAMP_BUILD
        if (!pAnim)
            return m_offsets[offsetType];
#endif
        CAnimBlendHierarchy *pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
#ifdef SAMP_BUILD
        if (!pAnimBlendHierarchy)
            return m_offsets[offsetType];
#endif
        CAnimBlendSequence *pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
#ifdef SAMP_BUILD
        if (!pAnimBlendSequence)
            return m_offsets[offsetType];
#endif
        CAnimManager::UncompressAnimation(pAnimBlendHierarchy);

        if (pAnimBlendSequence->GetNumKeyFrames() > 0)
        {
            CAnimBlendKeyFrame *pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
            m_offsets[offsetType] = pKF->m_vecTranslation;
        }
    }

    return m_offsets[offsetType];
}
