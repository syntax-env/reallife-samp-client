#pragma once

#include "pathfind.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CEntity;

class CAutoPilot
{
public:
    // DrivingMode's values (the iDrivingStyle parameters of CCarAI::GetCarToGoToCoors and friends), the DWARF's
    // anonymous enum (AutoPilot.h:30; DrivingMode is a plain Int8). The comments say what CCarCtrl does with each:
    // FindMaximumSpeedForThisCarInTraffic (stop for, slow down for or ignore cars, peds and objects),
    // SteerAICarWithPhysicsFollowPath and friends (weave round traffic, stop at traffic lights).
    enum
    {
        DRIVINGMODE_STOPFORCARS,  // stops for cars, peds and objects; stops at lights
        DRIVINGMODE_SLOWDOWNFORCARS,  // slows down for cars, peds and objects; stops at lights
        DRIVINGMODE_AVOIDCARS,  // weaves round cars and peds at cruise speed; ignores lights
        DRIVINGMODE_PLOUGHTHROUGH,  // drives at cruise speed, round nothing; ignores lights
        DRIVINGMODE_STOPFORCARS_IGNORELIGHTS,  // as DRIVINGMODE_STOPFORCARS, but ignores lights
        DRIVINGMODE_AVOIDCARS_OBEYLIGHTS,  // as DRIVINGMODE_AVOIDCARS, but stops at lights
        // weaves round cars, slows down for peds and objects; stops at lights
        DRIVINGMODE_AVOIDCARS_STOPFORPEDS_OBEYLIGHTS,
    };

    // The DWARF's anonymous enums for Mission and TempAction (the original's AutoPilot.h, lines 46 and 121); both
    // fields are Int8
    enum
    {
        MISSION_NONE,
        MISSION_CRUISE,
        MISSION_RAMPLAYER_FARAWAY,
        MISSION_RAMPLAYER_CLOSE,
        MISSION_BLOCKPLAYER_FARAWAY,
        MISSION_BLOCKPLAYER_CLOSE,
        MISSION_BLOCKPLAYER_HANDBRAKESTOP,
        MISSION_WAITFORDELETION,
        MISSION_GOTOCOORDINATES,
        MISSION_GOTOCOORDINATES_STRAIGHTLINE,
        MISSION_EMERGENCYVEHICLE_STOP,
        MISSION_STOP_FOREVER,
        MISSION_GOTOCOORDINATES_ACCURATE,
        MISSION_GOTOCOORDINATES_STRAIGHTLINE_ACCURATE,
        MISSION_GOTOCOORDINATES_ASTHECROWSWIMS,
        MISSION_RAMCAR_FARAWAY,
        MISSION_RAMCAR_CLOSE,
        MISSION_BLOCKCAR_FARAWAY,
        MISSION_BLOCKCAR_CLOSE,
        MISSION_BLOCKCAR_HANDBRAKESTOP,
        MISSION_HELI_FLYTOCOORS,
        MISSION_BOAT_ATTACKPLAYER,
        MISSION_PLANE_FLYTOCOORS,
        MISSION_HELI_ATTACK_PLAYER,
        MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_1,
        MISSION_SLOWLY_DRIVE_TOWARDS_PLAYER_2,
        MISSION_BLOCKPLAYER_FORWARDANDBACK,
        MISSION_PROTECTION_REAR,
        MISSION_PROTECTION_FRONT,
        MISSION_ESCORT_LEFT,
        MISSION_ESCORT_RIGHT,
        MISSION_ESCORT_REAR,
        MISSION_ESCORT_FRONT,
        MISSION_GOTOCOORDINATES_RACING,
        MISSION_FOLLOW_RECORDED_PATH,
        MISSION_PLANE_ATTACK_PLAYER,
        MISSION_PLANE_FLYINDIRECTION,
        MISSION_PLANE_FOLLOW_ENTITY,
        MISSION_HELI_FLYINDIRECTION,
        MISSION_HELI_FOLLOW_ENTITY,
        MISSION_HELI_POLICE_BEHAVIOUR,
        MISSION_HELI_NEWS_BEHAVIOUR,
        MISSION_HELI_FLY_AWAY_FROM_PLAYER,
        MISSION_APPROACHPLAYER_FARAWAY,
        MISSION_APPROACHPLAYER_CLOSE,
        MISSION_PARK_PERPENDICULAR,
        MISSION_PARK_PARALLEL,
        MISSION_HELI_LAND,
        MISSION_HELI_LAND_TOUCHING_DOWN,
        MISSION_PARK_PERPENDICULAR_2,
        MISSION_PARK_PARALLEL_2,
        MISSION_HELI_KEEP_ENTITY_IN_VIEW,
        MISSION_FOLLOWCAR_FARAWAY,
        MISSION_FOLLOWCAR_CLOSE,
        MISSION_KILLPED_FARAWAY,
        MISSION_KILLPED_CLOSE,
        MISSION_HELI_ATTACK_PLAYER_FLY_AWAY,
        MISSION_PLANE_CRASH_AND_BURN,
        MISSION_HELI_CRASH_AND_BURN,
        MISSION_PLANE_ATTACK_PLAYER_POLICE,
        MISSION_DO_DRIVEBY_CLOSE,
        MISSION_DO_DRIVEBY_FARAWAY,
        MISSION_PLANE_DOG_FIGHT_ENTITY,
        MISSION_PLANE_DOG_FIGHT_PLAYER,
        MISSION_BOAT_CIRCLEPLAYER,
        MISSION_ESCORT_LEFT_FARAWAY,
        MISSION_ESCORT_RIGHT_FARAWAY,
        MISSION_ESCORT_REAR_FARAWAY,
        MISSION_ESCORT_FRONT_FARAWAY,
    };
    enum
    {
        TEMPACT_NONE,
        TEMPACT_WAIT,
        TEMPACT_EMPTYTOBEREUSED,
        TEMPACT_REVERSE,
        TEMPACT_HANDBRAKETURNLEFT,
        TEMPACT_HANDBRAKETURNRIGHT,
        TEMPACT_HANDBRAKESTRAIGHT,
        TEMPACT_TURNLEFT,
        TEMPACT_TURNRIGHT,
        TEMPACT_GOFORWARD,
        TEMPACT_SWIRVELEFT,
        TEMPACT_SWIRVERIGHT,
        TEMPACT_STUCKINTRAFFIC,
        TEMPACT_REVERSE_LEFT,
        TEMPACT_REVERSE_RIGHT,
        TEMPACT_PLANE_FLY_UP,
        TEMPACT_PLANE_FLY_STRAIGHT,
        TEMPACT_PLANE_SHARP_LEFT,
        TEMPACT_PLANE_SHARP_RIGHT,
        TEMPACT_HEADON_COLLISION,
        TEMPACT_SWIRVELEFT_STOP,
        TEMPACT_SWIRVERIGHT_STOP,
        TEMPACT_REVERSE_STRAIGHT,
        TEMPACT_BOOST_USE_STEERING_ANGLE,
        TEMPACT_BRAKE,
    };

    // the DWARF's anonymous enum (AutoPilot.h:149): aPathNodeList's size
    enum
    {
        CAR_NUM_PATHNODES_LOOKAHEAD = 8,
    };

    CNodeAddress OldNode;
    CNodeAddress NewNode;
    CNodeAddress VeryOldNode;
    Int32 TimeToLeaveLink;
    Int32 TimeToGetToNextLink;
    CLinkAddress OldLink;
    CLinkAddress NewLink;
    CLinkAddress VeryOldLink;
    UInt32 LastTimeNotStuck;
    UInt32 LastTimeMoving;
    Int8 InvertDirVeryOldLink;
    Int8 InvertDirOldLink;
    Int8 InvertDirNewLink;
    Int8 OldLane;
    Int8 NewLane;
    Int8 DrivingMode;
    Int8 Mission;
    Int8 TempAction;
    UInt32 TempActionFinish;
    UInt32 LastTimeWeStartedTempActReverse;
    UInt8 WhatToTryForReverse;
    UInt8 NumTimesWantingToChangeNodes;
    float ActualSpeed;
    float MaxSpeedBuffer;
    UInt8 CruiseSpeed;
    Int8 SpeedFromNodes;
    float SpeedMultiplier;
    UInt8 HooverDistFromTarget;
    Int8 SpeedCheat;
    Int8 AimAheadOfTarget;
    UInt8 SlowingDownForCar : 1;
    UInt8 SlowingDownForPed : 1;
    UInt8 AvoidLevelTransitions : 1;
    UInt8 bAlwaysInFastLane : 1;
    UInt8 bAlwaysInSlowLane : 1;
    UInt8 bWarnTargetEntity : 1;
    UInt8 bDontGoAgainstTraffic : 1;
    UInt8 bLeaveAfterAWhile : 1;
    UInt8 bWaitForValidNodes : 1;
    UInt8 bCarHasToReverseFirst : 1;
    UInt8 AISwitchToStraightLineDistance;
    UInt8 FollowCarDistance;
    UInt8 TargetReachedDist;
    Int8 LaneChangeCounter;
    Int8 FramesFloating;
    Int16 ConstrainAreaMinX;
    Int16 ConstrainAreaMaxX;
    Int16 ConstrainAreaMinY;
    Int16 ConstrainAreaMaxY;
    CVector TargetCoors;
    CNodeAddress aPathNodeList[CAR_NUM_PATHNODES_LOOKAHEAD];
    Int16 NumPathNodes;
    CEntity *pTargetEntity;
    CEntity *pObstructingEntity;
    Int8 RecordingNumber;
    Int8 Diversion;
    CAutoPilot()
    {
        TimeToLeaveLink = 0;
        TimeToGetToNextLink = 1000;
        InvertDirOldLink = InvertDirNewLink = 1;
        OldLane = 0;
        NewLane = 0;
        DrivingMode = DRIVINGMODE_STOPFORCARS;
        Mission = MISSION_NONE;
        TempAction = TEMPACT_NONE;
        CruiseSpeed = 10;
        ActualSpeed = CruiseSpeed;
        SlowingDownForCar = false;
        NumPathNodes = 0;
        pTargetEntity = NULL;
        LastTimeMoving = LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        SlowingDownForPed = false;
        bAlwaysInFastLane = false;
        bAlwaysInSlowLane = false;
        SpeedFromNodes = 0;
        SpeedMultiplier = 1.0f;
        RecordingNumber = -1;
        bWarnTargetEntity = false;
        AISwitchToStraightLineDistance = 20;
        LastTimeWeStartedTempActReverse = 0;
        WhatToTryForReverse = 0;
        NumTimesWantingToChangeNodes = 0;
        SpeedCheat = 0;
        AimAheadOfTarget = 0;
        FollowCarDistance = 10;
        TargetReachedDist = 10;
        Diversion = 0;
        bDontGoAgainstTraffic = false;
        bLeaveAfterAWhile = false;
        bWaitForValidNodes = false;
        bCarHasToReverseFirst = false;
        LaneChangeCounter = (CGeneral::GetRandomNumber() & 7) + 2;
        pObstructingEntity = NULL;
        MaxSpeedBuffer = 0.0f;
    }
    ~CAutoPilot() {}
    void ModifySpeed(float NewSpeed);
    void RemoveOnePathNode();
    void SetMission(Int8 NewMission)
    {
        // missions 57 and 58 can't be replaced (every inlined copy compares (uint8)(Mission - 57) with 2)
        if (Mission != 57 && Mission != 58)
            Mission = NewMission;
    }
};
