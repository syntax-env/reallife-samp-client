#pragma once

#include "../Core/Debug.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Renderer/color.h"
#include "../../OSWrapper/arch64define.h"
#include "../../RWMBR/SDK/src/plcore/bastream.h"
#include <string.h>

// names ours, not the original's (unconfirmed): the scripts' array sizes
#define MAX_MISSION_CLEANUP_ENTITIES 75  // CMissionCleanup::cleanup_entities
#define MAX_SCRIPT_BRAINS 70  // CScriptsForBrains::ScriptBrainArray
#define MAX_UPSIDEDOWN_CARS 6  // CUpsideDownCarCheck::Cars
#define MAX_STUCK_CARS 16  // CStuckCarCheck::Cars
#define MAX_GOSUB_STACK 8  // CRunningScript::PCStack
#define NUM_SCRIPT_LOCALS 42  // CRunningScript::Locals
#define SCRIPT_LOCAL_TIMERA 40  // the two locals that count up by the time step
#define SCRIPT_LOCAL_TIMERB 41
#define MAX_SCRIPT_RESOURCES 75  // CScriptResourceManager::ScriptResources
#define MAX_STREAMED_SCRIPTS 82  // CStreamedScripts::ScriptStructures
#define MAX_NUM_SCRIPTS 96  // CTheScripts::ScriptsArray
#define SIZE_SCRIPT_SPACE 339000  // CTheScripts::ScriptSpace
#define SIZE_MAIN_SCRIPT 270000  // the part of ScriptSpace main.scm is read into
#define NUM_MISSION_LOCALS 1024  // CTheScripts::LocalVariablesForCurrentMission
#define MAX_ENTITIES_WAITING_FOR_BRAIN 150  // CTheScripts::EntitiesWaitingForScriptBrain
#define MAX_USED_OBJECTS 395  // CTheScripts::UsedObjectArray
#define MAX_SCRIPT_SPHERES 16  // CTheScripts::ScriptSphereArray
#define MAX_INTRO_TEXT_LINES 96  // CTheScripts::IntroTextLines
#define MAX_INTRO_RECTANGLES 128  // CTheScripts::IntroRectangles
#define MAX_SCRIPT_SPRITES 128  // CTheScripts::ScriptSprites
#define MAX_BUILDING_SWAPS 25  // CTheScripts::BuildingSwapArray
#define MAX_INVISIBILITY_SETTINGS 20  // CTheScripts::InvisibilitySettingArray
#define MAX_SUPPRESSED_VEHICLE_MODELS 40  // CTheScripts::SuppressedVehicleModels
#define MAX_VEHICLE_MODELS_BLOCKED 20  // CTheScripts::VehicleModelsBlockedByScript
#define MAX_CONNECT_LODS_OBJECTS 10  // CTheScripts::ScriptConnectLodsObjects
#define MAX_ATTACHED_ANIM_GROUPS 8  // CTheScripts::ScriptAttachedAnimGroups
#define MAX_MULTI_SCRIPTS 200  // CTheScripts::MultiScriptArray
#define CARD_STACK_SIZE 312  // CTheScripts::CardStack
#define MAX_SCRIPT_EFFECT_SYSTEMS 32  // CTheScripts::ScriptEffectSystemArray
#define MAX_SCRIPT_SEARCHLIGHTS 8  // CTheScripts::ScriptSearchLightArray
#define MAX_SCRIPT_CHECKPOINTS 20  // CTheScripts::ScriptCheckpointArray
#define MAX_SCRIPT_SEQUENCE_TASKS 64  // CTheScripts::ScriptSequenceTaskArray
#define MAX_SWITCH_JUMP_TABLE_ENTRIES 75  // CTheScripts::SwitchJumpTable
#define NUM_SCRIPT_PARAMS 32  // ScriptParams
#define FIND_GROUND_Z_BELOW -100.0f  // a z at or below this asks for the ground's height

class CBuilding;
class CCheckpoint;
class CEntity;
class CMissionCleanup;
class CObject;
class CPed;
class CPedGenerator;
class CRunningScript;
class CScriptResourceManager;
class CScriptsForBrains;
class CSprite2d;
class CStreamedScripts;
class CStuckCarCheck;
class CTask;
class CUpsideDownCarCheck;
class CVector;
class CVehicle;
class FxSystem_c;
struct UsedObjects;
struct anim_group_attached_to_char;
struct building_swap_struct;
struct cleanup_entity_struct;
struct connect_lods_objects;
struct entity_waiting_for_script_brain;
struct intro_script_rectangle;
struct intro_text_line;
struct invisibility_setting_struct;
struct jump_table_entry;
struct multi_script_struct;
struct script_checkpoint_struct;
struct script_effect_struct;
struct script_searchlight_struct;
struct script_sphere_struct;
struct script_unique_thing_struct;

enum eSaveTypes
{
    eCheckpointSave,
    eAutoSave,
    eTeminateSave,
    eExitSave,
    eOddjobSave,
    eStartmissionSave,
    eNormalSave,
};

// the script's vehicle mod slots (GET_VEHICLE_MOD_TYPE...): the DWARF's anonymous enum of script.h (line 92)
enum
{
    VEHICLE_UPGRADE_BONNET,
    VEHICLE_UPGRADE_BONNET_LEFT_RIGHT,
    VEHICLE_UPGRADE_SPOILER,
    VEHICLE_UPGRADE_WING,
    VEHICLE_UPGRADE_FRONT_BULLBAR,
    VEHICLE_UPGRADE_REAR_BULLBAR,
    VEHICLE_UPGRADE_FRONT_LIGHTS,
    VEHICLE_UPGRADE_ROOF,
    VEHICLE_UPGRADE_NITRO,
    VEHICLE_UPGRADE_HYDRAULICS,
    VEHICLE_UPGRADE_STEREO,
    VEHICLE_REPLACEMENT_CHASSIS,
    VEHICLE_REPLACEMENT_WHEEL,
    VEHICLE_REPLACEMENT_EXHAUST,
    VEHICLE_REPLACEMENT_FRONT_BUMPER,
    VEHICLE_REPLACEMENT_REAR_BUMPER,
    VEHICLE_REPLACEMENT_MISC,
};

// cleanup_entity_struct::Type values: the DWARF's anonymous enum of script.h (line 125)
enum
{
    CLEANUP_UNUSED,
    CLEANUP_CAR,
    CLEANUP_CHAR,
    CLEANUP_OBJECT,
    CLEANUP_EFFECT_SYSTEM,
    CLEANUP_PEDGROUP,
    CLEANUP_THREAT_LIST,
    CLEANUP_ATTRACTOR,
    CLEANUP_SEQUENCE_TASK,
    CLEANUP_DECISION_MAKER,
    CLEANUP_FRIEND_LIST,
    CLEANUP_SEARCHLIGHT,
    CLEANUP_CHECKPOINT,
    CLEANUP_TEXTURE_DICTIONARY,
};

struct cleanup_entity_struct
{
    UInt8 Type;
    Int32 Id;
};

enum EScriptCrossHair
{
    SCRIPT_CROSSHAIR_OFF,
    SCRIPT_CROSSHAIR_NORMAL,
    SCRIPT_CROSSHAIR_CAMERA,
};

class CMissionCleanup
{
    cleanup_entity_struct cleanup_entities[MAX_MISSION_CLEANUP_ENTITIES];
    UInt8 Count;
    cleanup_entity_struct *FindFree();
public:
    CMissionCleanup();
    void Init();
    void Process();
    void CheckIfCollisionHasLoadedForMissionObjects();
    void AddEntityToList(Int32 Id, UInt8 Type);
    void RemoveEntityFromList(Int32 Id, UInt8 Type);
    cleanup_entity_struct *GetMissionEntities() { return cleanup_entities; }
    void DoFadeScrewUpCheck();
};

struct script_brain_struct
{
    Int16 StreamedScriptIndex;
    Int8 TypeOfBrain;
    Int8 ObjectGroupingID;
    Bool8 bBrainActive;
    float ObjectBrainActivationRange;
    union
    {
        struct
        {
            int16 PedModelOrPedGeneratorIndex;
            UInt16 PercentageChance;
            UInt32 Pad;
        } RandomPedData;
        Char ScriptName[8];
    };
};

class CScriptsForBrains
{
public:
    // script_brain_struct::TypeOfBrain (the BrainType arguments): the DWARF's anonymous enum of script.h (line 264)
    enum
    {
        PED_STREAMED,
        OBJECT_STREAMED,
        PED_GENERATOR_STREAMED,
        CODE_PED,
        CODE_OBJECT,
        CODE_ATTRACTOR_PED,
    };

    script_brain_struct ScriptBrainArray[MAX_SCRIPT_BRAINS];
    CScriptsForBrains();
    void Init();
    void SwitchAllObjectBrainsWithThisID(Int8 object_grouping_id, bool bBrainOn);
    void AddNewScriptBrain(Int16 StreamedScriptIndex, Int16 PedModelOrPedGeneratorIndex, UInt16 Percentage,
                           Int8 BrainType, Int8 object_grouping_id, float ObjectActivationRange);
    void AddNewStreamedScriptBrainForCodeUse(Int16 StreamedScriptIndex, Char *pScriptName, Int8 BrainType);
    void StartOrRequestNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity, Int8 BrainType,
                                              Bool8 bFirstTime);
    void StartNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity, Bool8 bPedCreatedAtAttractor);
    void CheckIfNewEntityNeedsScript(CEntity *pNewEntity, Int8 BrainType, CPedGenerator *pPedGen);
    Int16 GetIndexOfScriptBrainWithThisName(const Char *pScriptName, const Int8 BrainType);
    void StartOrRequestNewStreamedScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity, Int8 BrainType);
    void RequestAttractorScriptBrainWithThisName(const Char *pScriptName);
    void MarkAttractorScriptBrainWithThisNameAsNoLongerNeeded(const Char *pScriptName);
    Bool8 HasAttractorScriptBrainWithThisNameLoaded(const Char *pScriptName);
    void StartAttractorScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity, Bool8 bPedCreatedAtAttractor);
    Bool8 IsObjectWithinBrainActivationRange(CObject *pObject, const CVector &vecCentrePoint);
};

struct upsidedown_car_data
{
    Int32 CarID;
    UInt32 UpsideDownTimer;
};

class CUpsideDownCarCheck
{
    upsidedown_car_data Cars[MAX_UPSIDEDOWN_CARS];
    Bool8 IsCarUpsideDown(Int32 CarToCheckID);
public:
    Bool8 IsCarUpsideDown(const CVehicle *pVehicleToCheck);
    void Init();
    void UpdateTimers();
    Bool8 AreAnyCarsUpsideDown();
    void AddCarToCheck(Int32 NewCarID);
    void RemoveCarFromCheck(Int32 RemoveCarID);
    Bool8 HasCarBeenUpsideDownForAWhile(Int32 CheckCarID);
};

struct stuck_car_data
{
    Int32 CarID;
    CVector LastPos;
    Int32 LastChecked;
    float StuckRadius;
    Int32 CheckTime;
    Bool8 bStuck;
    Bool8 bWarpCar;
    Bool8 bWarpIfStuckFlag;
    Bool8 bWarpIfUpsideDownFlag;
    Bool8 bWarpIfInWaterFlag;
    Int8 NumberOfNodesToCheck;
};

class CStuckCarCheck
{
    stuck_car_data Cars[MAX_STUCK_CARS];
    void ResetArrayElement(UInt16 Index);
    bool AttemptToWarpVehicle(CVehicle *pVehicle, CVector &NewCoords, float NewHeading);
public:
    void Init();
    void Process();
    void AddCarToCheck(Int32 NewCarID, float StuckRad, UInt32 CheckEvery, Bool8 bWarpCar, Bool8 bStuckFlag,
                       Bool8 bUpsideDownFlag, Bool8 bInWaterFlag, Int8 NumberOfNodesToCheck);
    void RemoveCarFromCheck(Int32 RemoveCarID);
    Bool8 HasCarBeenStuckForAWhile(Int32 CheckCarID);
    void ClearStuckFlagForCar(Int32 CheckCarID);
    Bool8 IsCarInStuckCarArray(Int32 CheckCarID);
};

// what GetPointerToScriptVariable reads: the DWARF's anonymous enum of script.h (line 401)
enum
{
    SCOPE_DONTMATTER,
    SCOPE_LOCAL,
    SCOPE_GLOBAL,
};

class CRunningScript
{
public:
    CRunningScript *pNext;
    CRunningScript *pPrevious;
    Char ScriptName[8];
    UInt8 *BaseAddressOfThisScript;
    UInt8 *PCPointer;
    UInt8 *PCStack[MAX_GOSUB_STACK];
    UInt16 StackDepth;
    Int32 Locals[NUM_SCRIPT_LOCALS];
    Bool8 bActive;
    Bool8 CmpFlag;
    Bool8 IsThisAMissionScript;
    Bool8 bIsThisAStreamedScript;
    Bool8 bIsThisAMiniGameScript;
    Int8 ScriptBrainType;
    UInt32 ActivateTime;
    UInt16 AndOrState;
    Bool8 NotForLatestExpression;
    Bool8 DeatharrestCheckEnabled;
    Bool8 DoneDeatharrest;
    Int32 EndOfScriptedCutscenePC;
    Bool8 ThisMustBeTheOnlyMissionRunning;
    UInt16 GetIndexOfGlobalVariable();
    Int32 *GetPointerToScriptVariable(UInt8 VariableScope);
    void UpdatePC(Int32 NewPCValue);
    void Init();
    Bool8 Process();
    Int8 ProcessOneCommand();
    Int8 ProcessCommands0To99(Int32 CurrCommand);
    Int8 ProcessCommands100To199(Int32 CurrCommand);
    Int8 ProcessCommands200To299(Int32 CurrCommand);
    Int8 ProcessCommands300To399(Int32 CurrCommand);
    Int8 ProcessCommands400To499(Int32 CurrCommand);
    Int8 ProcessCommands500To599(Int32 CurrCommand);
    Int8 ProcessCommands600To699(Int32 CurrCommand);
    Int8 ProcessCommands700To799(Int32 CurrCommand);
    Int8 ProcessCommands800To899(Int32 CurrCommand);
    Int8 ProcessCommands900To999(Int32 CurrCommand);
    Int8 ProcessCommands1000To1099(Int32 CurrCommand);
    Int8 ProcessCommands1100To1199(Int32 CurrCommand);
    Int8 ProcessCommands1200To1299(Int32 CurrCommand);
    Int8 ProcessCommands1300To1399(Int32 CurrCommand);
    Int8 ProcessCommands1400To1499(Int32 CurrCommand);
    Int8 ProcessCommands1500To1599(Int32 CurrCommand);
    Int8 ProcessCommands1600To1699(Int32 CurrCommand);
    Int8 ProcessCommands1700To1799(Int32 CurrCommand);
    Int8 ProcessCommands1800To1899(Int32 CurrCommand);
    Int8 ProcessCommands1900To1999(Int32 CurrCommand);
    Int8 ProcessCommands2000To2099(Int32 CurrCommand);
    Int8 ProcessCommands2100To2199(Int32 CurrCommand);
    Int8 ProcessCommands2200To2299(Int32 CurrCommand);
    Int8 ProcessCommands2300To2399(Int32 CurrCommand);
    Int8 ProcessCommands2400To2499(Int32 CurrCommand);
    Int8 ProcessCommands2500To2599(Int32 CurrCommand);
    Int8 ProcessCommands2600To2699(Int32 CurrCommand);
    void ShutdownThisScript();
    void RemoveScriptFromList(CRunningScript **ppList);
    void AddScriptToList(CRunningScript **ppList);
    Int32 *GetPointerToLocalVariable(UInt32 VarIndex);
    Int32 *GetPointerToLocalArrayElement(UInt32 BaseAddress, UInt16 ElementNumber, UInt8 SizeOfEachElement);
    void ReadArrayInformation(Int32 bUpdatePC, UInt16 *pReturnArrayBaseAddress, Int32 *pReturnArrayIndex);
    void ReadTextLabelFromScript(Char *pStringToFill, UInt8 MaxStringLength);
    void CollectParameters(Int16 Number);
    Int32 CollectNextParameterWithoutIncreasingPC();
    void StoreParameters(Int16 Number);
    void ReadParametersForNewlyStartedScript(CRunningScript *pNewScript);
    void UpdateCompareFlag(Bool8 LatestResult);
    void LocateCharCommand(Int32 CurrCommand);
    void LocateCharCharCommand(Int32 CurrCommand);
    void LocateCharCarCommand(Int32 CurrCommand);
    void LocateCharObjectCommand(Int32 CurrCommand);
    void LocateCarCommand(Int32 CurrCommand);
    void LocateObjectCommand(Int32 CurrCommand);
    void LocateSniperBulletCommand(Int32);
    void CharInAreaCheckCommand(Int32 CurrCommand);
    void CarInAreaCheckCommand(Int32 CurrCommand);
    void ObjectInAreaCheckCommand(Int32 CurrCommand);
    void CharInAngledAreaCheckCommand(Int32 CurrCommand);
    void ObjectInAngledAreaCheckCommand(Int32 CurrCommand);
    void FlameInAngledAreaCheckCommand(Int32 CurrCommand);
    void DoDeatharrestCheck();
    Int16 GetPadState(UInt16 PadNumber, UInt16 ButtonNumber);
    bool ThisIsAValidRandomCop(uint32 PedModelIndex, Int32 CopFlag, Int32 SwatFlag, Int32 FBIFlag, Int32 ArmyFlag,
                               Int32 MiamiViceFlag);
    bool ThisIsAValidRandomPed(uint32 PedType, Int32 CivilianFlag, Int32 GangFlag, Int32 CriminalFlag);
    Bool8 IsPedDead(CPed *pPed);
    void GivePedScriptedTask(int32 iPedID, CTask *pTask, int32 CurrCommand);
    void PlayAnimScriptCommand(Int32 CurrCommand);
    void SetCharCoordinates(CPed *pPed, float NewX, float NewY, float NewZ, bool bWarpGang, bool bOffset);
    void GetCorrectPedModelIndexForEmergencyServiceType(Int32 PedType, Int32 *pPedModelIndex);
    void ScriptTaskPickUpObject(Int32 CurrCommand);
    bool CanAllowMissionReplay();
};

struct UsedObjects
{
    char Name[24];
    int32 Index;
};

struct script_sphere_struct
{
    Bool8 bUsed;
    UInt8 Pad;
    UInt16 ReferenceIndex;
    UInt32 UniqueId;
    CVector Centre;
    float Radius;
};

struct intro_text_line
{
    float ScriptTextXScale;
    float ScriptTextYScale;
    CRGBA ScriptTextColor;
    Bool8 ScriptTextJustify;
    Bool8 ScriptTextCentre;
    Bool8 ScriptTextBackgrnd;
    Bool8 ScriptTextBackgrndOnlyText;
    float ScriptTextWrapX;
    float ScriptTextCentreSize;
    CRGBA ScriptTextBackgrndColor;
    Bool8 ScriptTextProportional;
    CRGBA ScriptTextDropShadowColour;
    Int8 ScriptTextDropShadow;
    Int8 ScriptTextEdge;
    Bool8 ScriptTextBeforeFade;
    Bool8 ScriptTextRightJustify;
    UInt8 Pad;
    Int32 ScriptTextFontStyle;
    float ScriptTextAtX;
    float ScriptTextAtY;
    Char ScriptTextLabel[8];
    Int32 NumberToInsert1;
    Int32 NumberToInsert2;
};

enum EScriptWindowType
{
    WINDOW_NONE,
    WINDOW_HEADER_AND_TEXT,
    WINDOW_HEADER_NO_TEXT,
    WINDOW_SOLID_COLOUR,
    WINDOW_SPRITE_NO_ROTATION,
    WINDOW_SPRITE_WITH_ROTATION,
};

struct intro_script_rectangle
{
    EScriptWindowType eWindowType;
    Bool8 ScriptRectBeforeFade;
    Int16 ScriptSpriteIndex;
    float ScriptRectMinX;
    float ScriptRectMinY;
    float ScriptRectMaxX;
    float ScriptRectMaxY;
    float ScriptRectRotation;
    CRGBA ScriptRectColour;
    char pTitle[10];
    char pMessage[10];
    int32 nAlignment;
    int32 nSwirl;
};

struct building_swap_struct
{
    CBuilding *pBuilding;
    Int32 NewModelIndex;
    Int32 OldModelIndex;
};

struct invisibility_setting_struct
{
    CEntity *pEntity;
};

struct multi_script_struct
{
    Int32 StartOfScriptIndex;
};

struct script_effect_struct
{
    Bool8 bUsed;
    UInt8 Pad;
    UInt16 ReferenceIndex;
    FxSystem_c *pFXSystem;
};

// script_searchlight_struct::SearchLightState's low bits (bit 0x80 is set while the light runs): the DWARF's anonymous
// enum of script.h (line 766)
enum
{
    SEARCHLIGHT_STATIONARY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1,
    SEARCHLIGHT_MOVING_TOWARDS_POINT2,
    SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP,
};

struct script_searchlight_struct
{
    Bool8 bUsed;
    Bool8 bClipIfColliding;
    Bool8 bRenderGroundLight;
    UInt8 SearchLightState;
    UInt16 ReferenceIndex;
    CVector SearchLightSource;
    CVector SearchLightPointAt;
    float Radius;
    float SourceRadius;
    CVector SearchLightPoint1;
    CVector SearchLightPoint2;
    float MoveSpeed;
    CEntity *pSearchLightSourceEntity;
    CEntity *pSearchLightTargetEntity;
    CObject *pSearchLightBase;
    CObject *pSearchLightHousing;
    CObject *pSearchLightBulb;
    CVector vecEllipseCentre;
    CVector vecEllipseForward;
    CVector vecEllipseSide;
};

struct script_checkpoint_struct
{
    Bool8 bUsed;
    UInt16 ReferenceIndex;
    CCheckpoint *pCheckpoint;
};

struct jump_table_entry
{
    Int32 Value;
    Int32 Address;
};

struct script_unique_thing_struct
{
    Bool8 bUsed;
    UInt16 ReferenceIndex;
};

// script_resource_struct's ResourceType: what ResourceIndex counts (names ours, not the original's (unconfirmed);
// defines, as the units' DWARF has no enum for them)
#define SCRIPT_RESOURCE_NONE 0  // a free slot
#define SCRIPT_RESOURCE_ANIMATION 1  // an animation block (CStreaming::RequestAnimations)
#define SCRIPT_RESOURCE_MODEL 2  // a model index (special characters as their model, 290 + slot)
#define SCRIPT_RESOURCE_DECISION_MAKER 3  // a decision maker's unique script id

struct script_resource_struct
{
    Int32 ResourceIndex;
    CRunningScript *pUsedBy;
    UInt16 ResourceType;
};

class CScriptResourceManager
{
    script_resource_struct ScriptResources[MAX_SCRIPT_RESOURCES];
public:
    void Initialise();
    void Save();
    void Load();
    void AddToResourceManager(Int32 Index, UInt32 Type, CRunningScript *pScriptUsingThisResource);
    Bool8 RemoveFromResourceManager(Int32 Index, UInt32 Type, CRunningScript *pScriptFreeingThisResource);
    Bool8 HasResourceBeenRequested(Int32 Index, UInt32 Type);
};

struct streamed_script_struct
{
    UInt8 *pStreamedScriptMemory;
    UInt8 NumberOfUsers;
    Int16 IndexUsedByScriptFile;
    Char Filename[20];
    Int32 SizeInBytes;
};

class CStreamedScripts
{
    streamed_script_struct ScriptStructures[MAX_STREAMED_SCRIPTS];
    UInt32 SizeOfLargestStreamedScript;
    UInt16 NumberOfStreamedScripts;
public:
    UInt16 GetNumberOfStreamedScripts();
    void Initialise();
    void ReInitialise();
    int32 RegisterScript(const char *pName);
    void ReadStreamedScriptData();
    Int16 GetProperIndexFromIndexUsedByScript(Int16 IndexFromScriptFile);
    int32 FindStreamedScriptQuiet(const char *pName);
    int32 FindStreamedScript(const char *pName);
    bool LoadStreamedScript(RwStream *pStream, int32 StreamedScriptIndex);
    CRunningScript *StartNewStreamedScript(int32 StreamedScriptIndex);
    void RemoveStreamedScriptFromMemory(int32 StreamedScriptIndex);
    const char *GetStreamedScriptFilename(UInt16 StreamedScriptIndex);
    UInt8 GetNumUsersOfStreamedScript(int32 StreamedScriptIndex)
    {
        return ScriptStructures[StreamedScriptIndex].NumberOfUsers;
    }
    void SetNumUsersOfStreamedScript(int32 StreamedScriptIndex, UInt8 NewNumberOfUsers)
    {
        ScriptStructures[StreamedScriptIndex].NumberOfUsers = NewNumberOfUsers;
    }
    UInt8 *GetPointerToStreamedScriptMemory(int32 StreamedScriptIndex)
    {
        return ScriptStructures[StreamedScriptIndex].pStreamedScriptMemory;
    }
    Int32 GetStreamedScriptWithThisStartAddress(UInt8 *pStartAddress);
};

struct entity_waiting_for_script_brain
{
    CEntity *pEntity;
    Int16 ScriptBrainIndex;
};

struct anim_group_attached_to_char
{
    Int32 CharModelIndex;
    Char AnimGroupName[16];
};

struct connect_lods_objects
{
    Int32 Object1ID;
    Int32 Object2ID;
};

// The arrays a script handle (GetNewUniqueScriptThingIndex's reference index << 16 | array index) points into, the
// ArrayToUse arguments. Names ours, not the original's (unconfirmed): the original's compile units have no enum for them
#define SCRIPT_THING_SPHERE 0  // ScriptSphereArray
#define SCRIPT_THING_EFFECT_SYSTEM 1  // ScriptEffectSystemArray
#define SCRIPT_THING_SEARCHLIGHT 2  // ScriptSearchLightArray
#define SCRIPT_THING_CHECKPOINT 3  // ScriptCheckpointArray
#define SCRIPT_THING_SEQUENCE_TASK 4  // ScriptSequenceTaskArray
#define SCRIPT_THING_FIRE 5  // gFireManager.m_Fires
#define SCRIPT_THING_2D_EFFECT 6  // CScripted2dEffects (attractors)
#define SCRIPT_THING_DECISION_MAKER 7  // CDecisionMakerTypes
#define SCRIPT_THING_PED_GROUP 8  // CPedGroups

class CTheScripts
{
public:
    static CRunningScript ScriptsArray[MAX_NUM_SCRIPTS];
    static CRunningScript *pActiveScripts;
    static CRunningScript *pIdleScripts;
    static UInt8 ScriptSpace[SIZE_SCRIPT_SPACE];
    static Int32 LocalVariablesForCurrentMission[NUM_MISSION_LOCALS];
    static CMissionCleanup MissionCleanUp;
    static CUpsideDownCarCheck UpsideDownCars;
    static CStuckCarCheck StuckCars;
    static CScriptsForBrains ScriptsForBrains;
    static CScriptResourceManager ScriptResourceManager;
    static CStreamedScripts StreamedScripts;
    static entity_waiting_for_script_brain EntitiesWaitingForScriptBrain[MAX_ENTITIES_WAITING_FOR_BRAIN];
    static UInt32 OnAMissionFlag;
    static UInt32 LastMissionPassedTime;
    static Int32 LastRandomPedId;
    static UsedObjects UsedObjectArray[MAX_USED_OBJECTS];
    static UInt16 NumberOfUsedObjects;
    static script_sphere_struct ScriptSphereArray[MAX_SCRIPT_SPHERES];
    static intro_text_line IntroTextLines[MAX_INTRO_TEXT_LINES];
    static UInt16 NumberOfIntroTextLinesThisFrame;
    static UInt8 UseTextCommands;
    static Bool8 bUseMessageFormatting;
    static UInt16 MessageCentre;
    static UInt16 MessageWidth;
    static intro_script_rectangle IntroRectangles[MAX_INTRO_RECTANGLES];
    static UInt16 NumberOfIntroRectanglesThisFrame;
    static CSprite2d ScriptSprites[MAX_SCRIPT_SPRITES];
    static building_swap_struct BuildingSwapArray[MAX_BUILDING_SWAPS];
    static invisibility_setting_struct InvisibilitySettingArray[MAX_INVISIBILITY_SETTINGS];
    static Int32 SuppressedVehicleModels[MAX_SUPPRESSED_VEHICLE_MODELS];
    static Int32 VehicleModelsBlockedByScript[MAX_VEHICLE_MODELS_BLOCKED];
    static connect_lods_objects ScriptConnectLodsObjects[MAX_CONNECT_LODS_OBJECTS];
    static anim_group_attached_to_char ScriptAttachedAnimGroups[MAX_ATTACHED_ANIM_GROUPS];
    static Int16 ScriptsUpdated;
    static Int16 CommandsExecuted;
    static Int16 NumScriptDebugLines;
    static sStoredDebugLine aStoredLines[1024];
    static const Bool8 DbgFlag;
    static Bool8 StoreVehicleWasRandom;
    static Int32 StoreVehicleIndex;
    static Bool8 bUsingAMultiScriptFile;
    static Bool8 bPlayerHasMetDebbieHarry;
    static UInt8 RiotIntensity;
    static Bool8 bPlayerIsOffTheMap;
    static UInt8 RadarZoomValue;
    static bool8 RadarShowBlipOnAllLevels;
    static bool8 HideAllFrontEndMapBlips;
    static Bool8 bDisplayHud;
    static float fCameraHeadingWhenPlayerIsAttached;
    static float fCameraHeadingStepWhenPlayerIsAttached;
    static Bool8 bEnableCraneRaise;
    static Bool8 bEnableCraneLower;
    static Bool8 bEnableCraneRelease;
    static EScriptCrossHair bDrawCrossHair;
    static Int32 ForceRandomCarModel;
    static Bool8 bAddNextMessageToPreviousBriefs;
    static Bool8 bScriptHasFadedOut;
    static Bool8 bDrawOddJobTitleBeforeFade;
    static Bool8 bDrawSubtitlesBeforeFade;
    static multi_script_struct MultiScriptArray[MAX_MULTI_SCRIPTS];
    static UInt32 MainScriptSize;
    static UInt32 LargestMissionScriptSize;
    static Int16 NumberOfMissionScripts;
    static Int16 NumberOfExclusiveMissionScripts;
    static UInt32 LargestNumberOfMissionScriptLocalVariables;
    static Bool8 bAlreadyRunningAMissionScript;
    static UInt8 FailCurrentMission;
    static UInt32 ScriptPickupCycleIndex;
    static Bool8 bMiniGameInProgress;
    static Bool8 bDisplayNonMiniGameHelpMessages;
    static Int16 CardStack[CARD_STACK_SIZE];
    static Int16 CardStackPosition;
    static script_effect_struct ScriptEffectSystemArray[MAX_SCRIPT_EFFECT_SYSTEMS];
    static script_searchlight_struct ScriptSearchLightArray[MAX_SCRIPT_SEARCHLIGHTS];
    static UInt16 NumberOfScriptSearchLights;
    static script_checkpoint_struct ScriptCheckpointArray[MAX_SCRIPT_CHECKPOINTS];
    static UInt16 NumberOfScriptCheckpoints;
    static script_unique_thing_struct ScriptSequenceTaskArray[];
    static UInt16 NumberOfEntriesStillToReadForSwitch;
    static Int32 ValueToCheckInSwitchStatement;
    static Bool8 SwitchDefaultExists;
    static Int32 SwitchDefaultAddress;
    static UInt16 NumberOfEntriesInSwitchTable;
    static jump_table_entry SwitchJumpTable[MAX_SWITCH_JUMP_TABLE_ENTRIES];
    static uint8 m_nMenuIndex;
    static void PrintListSizes();
    static void RemoveScriptTextureDictionary();
    static void DrawScriptSpritesAndRectangles(Bool8 bBeforeFade);
    static void Init();
    static void Shutdown() { RemoveScriptTextureDictionary(); }
    static void WipeLocalVariableMemoryForMissionScript();
    static void Process();
    static CRunningScript *StartNewScript(UInt8 *pStartPC);
    static CRunningScript *StartNewScript(UInt8 *pStartPC, UInt16 ScriptIndex);
    static UInt16 GetScriptIndexFromPointer(CRunningScript *pScript);
    static void StartTestScript();
    static Bool8 IsPlayerOnAMission();
    static void DrawDebugSquare(float X1, float Y1, float X2, float Y2);
    static void DrawDebugCube(float X1, float Y1, float Z1, float X2, float Y2, float Z2);
    static void DrawDebugAngledSquare(float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4);
    static void DrawDebugAngledCube(float X1, float Y1, float Z1, float X2, float Y2, float Z2, float X3, float Y3,
                                    float X4, float Y4);
    static void ScriptDebugCircle2D(float x, float y, float radiusX, float radiusY, int32 color);
    static void ScriptDebugLine3D(float x1, float y1, float z1, float x2, float y2, float z2, UInt32 Colour1,
                                  UInt32 Colour2);
    static void RenderTheScriptDebugLines();
    static void Save();
    static void SaveAfter();
    static void Load();
    static void LoadAfter();
    static void DoScriptSetupAfterPoolsHaveLoaded();
    static void ClearSpaceForMissionEntity(const CVector &Coors, CEntity *pEnt);
    static void HighlightImportantArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float CentreZ);
    static void HighlightImportantAngledArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float X3,
                                             float Y3, float X4, float Y4, float CentreZ);
    static Bool8 IsPedStopped(CPed *pPedToCheck);
    static Bool8 IsVehicleStopped(CVehicle *pVehicleToCheck);
    static void RemoveThisPed(CPed *pPed);
    static void CleanUpThisPed(CPed *pPed);
    static void CleanUpThisVehicle(CVehicle *pVehicle);
    static void CleanUpThisObject(CObject *pObj);
    static void ReadObjectNamesFromScript();
    static void UpdateObjectIndices();
    static void ReadMultiScriptFileOffsetsFromScript();
    static int32 GetUniqueScriptThingIndex(int32 ArrayIndex, UInt8 ArrayToUse);
    static int32 GetNewUniqueScriptThingIndex(int32 ArrayIndex, UInt8 ArrayToUse);
    static int32 GetActualScriptThingIndex(int32 Index, UInt8 ArrayToUse);
    static void DrawScriptSpheres();
    static int32 AddScriptSphere(UInt32 SphereId, CVector CentreCoords, float Radius);
    static void RemoveScriptSphere(int32 ScriptSphereIndex);
    static int32 AddScriptEffectSystem(FxSystem_c *pNewFXSystem);
    static void RemoveScriptEffectSystem(int32 ScriptEffectSystemIndex);
    static int32 AddScriptSearchLight(float NewSourceX, float NewSourceY, float NewSourceZ, CEntity *pSourceEntity,
                                      float NewPointAtX, float NewPointAtY, float NewPointAtZ, float NewRadius,
                                      float NewSourceRadius);
    static void RemoveScriptSearchLight(int32 ScriptSearchLightIndex);
    static Bool8 IsPointWithinSearchLight(CVector &Position, Int32 ActualSearchlightIndex);
    static Bool8 IsEntityWithinSearchLight(int32 ScriptSearchLightIndex, CEntity *pEntityToCheck);
    static Bool8 IsEntityWithinAnySearchLight(CEntity *pEntityToCheck, Int32 *pSearchLightIndex);
    static void MoveSearchLightBetweenTwoPoints(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float X2,
                                                float Y2, float Z2, float Speed);
    static void MoveSearchLightToEntity(int32 ScriptSearchLightIndex, CEntity *pNewSearchLightTargetEntity,
                                        float Speed);
    static void MoveSearchLightToPointAndStop(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float Speed);
    static void ProcessAllSearchLights();
    static void RenderAllSearchLights();
    static UInt16 GetNumberOfSearchLights() { return NumberOfScriptSearchLights; }
    static void AttachSearchlightToSearchlightObject(int32 ScriptSearchLightIndex, CObject *pBaseObject,
                                                     CObject *pHousingObject, CObject *pBulbObject, float OffsetX,
                                                     float OffsetY, float OffsetZ);
    static int32 AddScriptCheckpoint(float NewX, float NewY, float NewZ, float PointAtX, float PointAtY, float PointAtZ,
                                     float Size, int32 CheckpointType);
    static void RemoveScriptCheckpoint(int32 ScriptCheckpointIndex);
    static void AddToBuildingSwapArray(CBuilding *pBildng, Int32 OldModIndx, Int32 NewModIndx);
    static void AddToInvisibilitySwapArray(CEntity *pEnt, bool bVisible);
    static void UndoBuildingSwaps();
    static void UndoEntityInvisibilitySettings();
    static void ClearAllSuppressedCarModels();
    static void AddToSuppressedCarModelArray(Int32 NewCarModel);
    static void RemoveFromSuppressedCarModelArray(Int32 CarModelToRemove);
    static Bool8 HasCarModelBeenSuppressed(Int32 CarModel);
    static void ClearAllVehicleModelsBlockedByScript();
    static void AddToVehicleModelsBlockedByScript(Int32 NewVehicleModel);
    static void RemoveFromVehicleModelsBlockedByScript(Int32 VehicleModelToRemove);
    static Bool8 HasVehicleModelBeenBlockedByScript(Int32 VehicleModel);
    static void InitialiseConnectLodObjects(UInt16 ArrayIndex);
    static void InitialiseAllConnectLodObjects();
    static void AddToListOfConnectedLodObjects(CObject *pObject1, CObject *pObject2);
    static bool ScriptConnectLodsFunction(Int32 ObjectId1, Int32 ObjectId2);
    static void InitialiseSpecialAnimGroup(UInt16 ArrayIndex);
    static void InitialiseSpecialAnimGroupsAttachedToCharModels();
    static void AddToListOfSpecialAnimGroupsAttachedToCharModels(Int32 modelId, Char *pAnimGroupName);
    static Bool8 ScriptAttachAnimGroupToCharModel(Int32 PedModelIndex, Char *pAnimGroupName);
    static Int32 ReadInt32FromScript(UInt8 *&PC);
    static UInt16 ReadUInt16FromScript(UInt8 *&PC);
    static Int16 ReadInt16FromScript(UInt8 *&PC);
    static Int8 ReadInt8FromScript(UInt8 *&PC);
    static void ReinitialiseSwitchStatementData();
    static void AddToSwitchJumpTable(Int32 NewValue, Int32 NewAddress);
    static void UseSwitchJumpTable(Int32 *pJumpAddress);
    static bool CheckScriptVersion(u_native nFileID, char *strFileName);
    static bool CheckStreamedScriptVersion(RwStream *pStream, char *strFileName);
    static void AddToWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainToLoad);
    static void RemoveFromWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainToLoad);
    static void ProcessWaitingForScriptBrainArray();
    static char *CurrentMissionName();
};

inline void CopyUnalignedInt32(void *pDest, void *pSrc)
{
    memcpy(pDest, pSrc, 4);
}

inline void CopyUnalignedInt16(void *pDest, void *pSrc)
{
    memcpy(pDest, pSrc, 2);
}

inline Int32 CTheScripts::ReadInt32FromScript(UInt8 *&PC)
{
    Int32 NewVar;
    CopyUnalignedInt32(&NewVar, PC);
    PC += 4;
    return NewVar;
}

inline UInt16 CTheScripts::ReadUInt16FromScript(UInt8 *&PC)
{
    UInt16 NewVar;  // the original's copies record NewVar and CopyUnalignedInt16 (CRunningScript::ReadArrayInformation)
    CopyUnalignedInt16(&NewVar, PC);
    PC += 2;
    return NewVar;
}

inline Int16 CTheScripts::ReadInt16FromScript(UInt8 *&PC)
{
    Int16 NewVar;
    CopyUnalignedInt16(&NewVar, PC);
    PC += 2;
    return NewVar;
}

inline Int8 CTheScripts::ReadInt8FromScript(UInt8 *&PC)
{
    Int8 OneByte = *(Int8 *)PC;
    PC += 1;
    return OneByte;
}

extern Int32 ScriptParams[NUM_SCRIPT_PARAMS];

// defined in script10.cpp
void CorrectAspect(float &x, float &y, float &width, float &height);

extern int SkipToMissionPage;
extern int SkipToMissionNumber;
