#pragma once

typedef enum
{
    OSET_RequestExit,
    OSET_KeyboardDown,
    OSET_KeyboardUp,
    OSET_PointerMove,
    OSET_PointerButton,
    OSET_GamepadConnection,
    OSET_GamepadButtonDown,
    OSET_GamepadButtonUp,
    OSET_Pause,
    OSET_Resume,
    OSET_KeyboardSoft,
    OSET_BillingChange,
    OSET_GameServiceChange,
    OSET_GameServiceSignInFailed,
    OSET_GameServiceAchievementsReady,
    OSET_GameServiceCloudLoadReady,
    OSET_GameServiceCloudSaveReady,
    OSET_GameServiceSnapshotCountLoaded,
    OSET_GameServiceSnapshotLoading,
    OSET_GameServiceSnapshotSelected,
    OSET_LowMemory,
    OSET_Notification,
    OSET_Crash,
    OSET_PointerWheel,
    OSET_DragFile,
    OSET_NetworkChanged,
    OSET_HandoffOccurred,
    OSET_HandoffReceived,
    OSET_Headphones,
    OSET_SystemUIShowing,
    OSET_SystemUIClosed,
    OSET_MAX,
} OSEventType;

typedef enum
{
    OSNC_None,
    OSNC_WWAN,
    OSNC_Wifi,
} OSNetworkConnection;

// defined in the game (Code/win/osw.cpp); this header declaring it is unconfirmed
void OS_ApplicationEvent(OSEventType type, void *data);
