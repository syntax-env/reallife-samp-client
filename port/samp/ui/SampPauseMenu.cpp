#include "SampPauseMenu.h"
#include "SampOverlay.h"
#include "SampShapedText.h"
#include "Minimap3D.h"

#include "imgui.h"
#include "Code/FrontEnd/HID.h"
#include "Code/FrontEnd/HIDKeyboard.h"
#include "Code/FrontEnd/MobileMenu.h"
#include "Code/FrontEnd/MobileSettings.h"
#include "Code/Audio/AudioEngine.h"
#include "Code/Audio/PC/GameAudioEvents.h"
#include "Code/skeleton/skeleton.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

extern void Menu_SaveSettings();

namespace SampPauseMenu {

namespace {

enum class Page : int {
    Main = 0,
    Settings = 1,
    ConfirmQuit = 2,
};

enum class SettingKind : int {
    Section = 0,
    Slider,
    Cycle,
    ActionReset,
    Keybind,
    ActionResetKeybinds,
    ActionEditControls,
};

struct SettingItem {
    SettingKind kind;
    MobileSetting setting;
    const char *label;
    const char *desc;
    const char *const *options;
    int optionCount;
    int minVal;
    int maxVal;
    int step;
    int gpuLoad; // 0 = none, 1 = low, 2 = medium, 3 = high
    HIDMapping hidMapping = HID_MAPPING_UNKNOWN;
    bool hidNegate = false;
};

// --- Khmer Option Labels ---
static const char *const kOffOn[] = { "បិទ", "បើក" };
static const char *const kCamHeight[] = { "ទាប", "ខ្ពស់" };
static const char *const kVisuals[] = { "ទាប", "មធ្យម", "ខ្ពស់", "ខ្ពស់បំផុត" };
static const char *const kShadows[] = { "បិទ", "បុរាណ", "កម្រិតខ្ពស់" };
static const char *const kReflections[] = { "បិទ", "ទាប", "មធ្យម", "ខ្ពស់" };
static const char *const kTargeting[] = { "ចាក់សោគោលដៅ", "តម្រង់សេរី" };
static const char *const kSteerTypes[] = { "អាណាឡូក", "ប៊ូតុង", "អូស" };
static const char *const kTouchLayout[] = { "បុរាណ", "ទំនើប" };

#if !defined(__ANDROID__) && !defined(__APPLE__)
static constexpr int kTabCount = 5;
#else
static constexpr int kTabCount = 4;
#endif

static const char *const kTabNames[5] = {
    "អេក្រង់",
    "ក្រាហ្វិក",
    "សំឡេង",
    "ការគ្រប់គ្រង",
    "ប៊ូតុងក្តារចុច",
};

// Tab 0: អេក្រង់ (Display)
static const SettingItem kDisplayItems[] = {
    { SettingKind::Section, MS_MAX, "ទូទៅ", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Slider, MS_Brightness, "ពន្លឺអេក្រង់",
      "កែសម្រួលកម្រិតពន្លឺរបស់ហ្គេមឱ្យសមស្របតាមភ្នែក និងអេក្រង់របស់អ្នក។",
      nullptr, 0, 0, 100, 5, 0 },
    { SettingKind::Cycle, MS_HUD, "បង្ហាញផែនទី និង HUD",
      "បើក ឬបិទការបង្ហាញផែនទីតូច ឈាម និងព័ត៌មាននៅលើអេក្រង់ហ្គេម។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Section, MS_MAX, "កាមេរ៉ា និងអក្សរ", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Cycle, MS_CamHeight, "កម្ពស់កាមេរ៉ារថយន្ត",
      "ជ្រើសរើសកម្ពស់កាមេរ៉ាពេលបើកបររថយន្ត (ទាប ឬខ្ពស់)។",
      kCamHeight, 2, 0, 1, 1, 0 },
    { SettingKind::Cycle, MS_CinematicCam, "កាមេរ៉ាភាពយន្ត",
      "បើក ឬបិទមុំកាមេរ៉ាភាពយន្តស្វ័យប្រវត្តិពេលបើកបរ។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Cycle, MS_Subtitles, "ចំណងជើងរង",
      "បើក ឬបិទការបង្ហាញអក្សរចំណងជើងរងនៅខាងក្រោមអេក្រង់។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Section, MS_MAX, "លំនាំដើម", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::ActionReset, MS_MAX, "កំណត់អេក្រង់ទៅលំនាំដើម",
      "ត្រឡប់ការកំណត់អេក្រង់ទាំងអស់ទៅជាតម្លៃលំនាំដើមវិញ។",
      nullptr, 0, 0, 0, 0, 0 },
};

// Tab 1: ក្រាហ្វិក (Graphics)
static const SettingItem kGraphicsItems[] = {
    { SettingKind::Section, MS_MAX, "គុណភាពបង្ហាញ", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Slider, MS_Resolution, "ភាពច្បាស់អេក្រង់",
      "កំណត់ភាពច្បាស់នៃរូបភាព 3D។ តម្លៃកាន់តែខ្ពស់ រូបភាពកាន់តែច្បាស់ ប៉ុន្តែប្រើប្រាស់កម្លាំងម៉ាស៊ីនច្រើនជាងមុន។",
      nullptr, 0, 0, 100, 5, 3 },
    { SettingKind::Slider, MS_DrawDistance, "ចម្ងាយមើលឃើញ",
      "កំណត់ចម្ងាយនៃការបង្ហាញអគារ និងវត្ថុនៅឆ្ងាយៗ។ កាត់បន្ថយដើម្បីបង្កើន FPS ឱ្យរលូនជាងមុន។",
      nullptr, 0, 0, 100, 5, 3 },
    { SettingKind::Section, MS_MAX, "គុណភាពរូបភាព", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Cycle, MS_Visuals, "កម្រិតបែបផែនរូបភាព",
      "កំណត់គុណភាពបែបផែនពន្លឺ ផ្សែង និងព័ត៌មានលម្អិតក្នុងទីក្រុង។",
      kVisuals, 4, 0, 3, 1, 2 },
    { SettingKind::Cycle, MS_Shadows, "ស្រមោល",
      "បើក ឬបិទស្រមោលរបស់តួអង្គ និងរថយន្ត។ ការបិទស្រមោលជួយបង្កើន FPS បានច្រើន។",
      kShadows, 3, 0, 2, 1, 3 },
    { SettingKind::Cycle, MS_CarReflections, "ពន្លឺចាំងលើរថយន្ត",
      "កំណត់ភាពរលោង និងពន្លឺចាំងឆ្លុះនៅលើតួរថយន្ត។",
      kReflections, 4, 0, 3, 1, 2 },
    { SettingKind::Cycle, MS_FrameLimiter, "កម្រិតល្បឿនរូបភាព (Frame Limiter)",
      "កំណត់កម្រិត FPS អតិបរមាដើម្បីសន្សំសំចៃថាមពល និងកាត់បន្ថយកម្ដៅម៉ាស៊ីន។",
      kOffOn, 2, 0, 1, 1, 1 },
    { SettingKind::Section, MS_MAX, "លំនាំដើម", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::ActionReset, MS_MAX, "កំណត់ក្រាហ្វិកទៅលំនាំដើម",
      "ត្រឡប់ការកំណត់ក្រាហ្វិកទាំងអស់ទៅជាតម្លៃលំនាំដើមវិញ។",
      nullptr, 0, 0, 0, 0, 0 },
};

// Tab 2: សំឡេង (Audio)
static const SettingItem kAudioItems[] = {
    { SettingKind::Section, MS_MAX, "កម្រិតសំឡេង", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Slider, MS_SFXVolume, "សំឡេងបែបផែន (SFX)",
      "កែសម្រួលកម្រិតសំឡេងម៉ាស៊ីនរថយន្ត កាំភ្លើង ជំហានជើង និងសំឡេងជុំវិញខ្លួន។",
      nullptr, 0, 0, 100, 5, 0 },
    { SettingKind::Slider, MS_MusicVolume, "សំឡេងវិទ្យុ និងតន្ត្រី",
      "កែសម្រួលកម្រិតសំឡេងវិទ្យុក្នុងរថយន្ត និងតន្ត្រីផ្ទៃខាងក្រោយ។",
      nullptr, 0, 0, 100, 5, 0 },
    { SettingKind::Section, MS_MAX, "គុណភាព និងវិទ្យុ", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Cycle, MS_HRTF, "សំឡេង 3D (HRTF)",
      "បើកបច្ចេកវិទ្យាសំឡេង 3D ដើម្បីស្ដាប់ទិសដៅសំឡេងកាន់តែច្បាស់ពេលពាក់កាស។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Cycle, MS_Autotune, "ចាប់ប៉ុស្តិ៍វិទ្យុស្វ័យប្រវត្តិ",
      "ប្ដូរប៉ុស្តិ៍វិទ្យុដោយស្វ័យប្រវត្តិពេលឡើងរថយន្តថ្មី។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Section, MS_MAX, "លំនាំដើម", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::ActionReset, MS_MAX, "កំណត់សំឡេងទៅលំនាំដើម",
      "ត្រឡប់ការកំណត់សំឡេងទាំងអស់ទៅជាតម្លៃលំនាំដើមវិញ។",
      nullptr, 0, 0, 0, 0, 0 },
};

// Tab 3: ការគ្រប់គ្រង (Controls)
static const SettingItem kControlsItems[] = {
    { SettingKind::Section, MS_MAX, "ប៊ូតុងលើអេក្រង់ (Touch HUD)", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::ActionEditControls, MS_MAX, "កែសម្រួលទីតាំងប៊ូតុង (Edit Controls)",
      "អូស និងកែទំហំប៊ូតុងប៉ះលើអេក្រង់ រួមទាំងប៊ូតុងមីក្រូហ្វូន (On-Foot & Vehicle)។",
      nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Section, MS_MAX, "ការតម្រង់ និងកាមេរ៉ា", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Cycle, MS_Targeting, "របៀបតម្រង់បាញ់",
      "ជ្រើសរើសរវាងការតម្រង់សេរី (Free Aim) ឬចាក់សោគោលដៅ (Lock-On)។",
      kTargeting, 2, 0, 1, 1, 0 },
    { SettingKind::Cycle, MS_InvertLook, "បញ្ច្រាសទិសដៅកាមេរ៉ា",
      "បញ្ច្រាសការមើលឡើងលើ និងចុះក្រោមសម្រាប់កណ្ដុរ ឬការអូសអេក្រង់។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Slider, MS_MouseSensitivityX, "ល្បឿនកណ្ដុរផ្ដេក (X)",
      "កែសម្រួលល្បឿនបង្វិលកាមេរ៉ាឆ្វេង-ស្ដាំ។",
      nullptr, 0, 1, 100, 5, 0 },
    { SettingKind::Slider, MS_MouseSensitivityY, "ល្បឿនកណ្ដុរបញ្ឈរ (Y)",
      "កែសម្រួលល្បឿនបង្វិលកាមេរ៉ាឡើង-ចុះ។",
      nullptr, 0, 1, 100, 5, 0 },
    { SettingKind::Section, MS_MAX, "ការបើកបរ និងចលនា", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Cycle, MS_SteerType, "ការបញ្ជារថយន្ត",
      "ជ្រើសរើសរបៀបបត់រថយន្តលើទូរស័ព្ទ (អាណាឡូក ប៊ូតុង ឬអូស)។",
      kSteerTypes, 3, 0, 2, 1, 0 },
    { SettingKind::Cycle, MS_TouchLayout, "ប្លង់ប៊ូតុងទូរស័ព្ទ",
      "ជ្រើសរើសប្លង់ប៊ូតុងប៉ះបែបបុរាណ ឬបែបទំនើប។",
      kTouchLayout, 2, 0, 1, 1, 0 },
    { SettingKind::Cycle, MS_AutoClimb, "ឡើងជញ្ជាំងស្វ័យប្រវត្តិ",
      "អនុញ្ញាតឱ្យតួអង្គតោងឡើងឧបសគ្គដោយស្វ័យប្រវត្តិពេលរត់។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Cycle, MS_VibrationFeedback, "រំញ័រ (Vibration)",
      "បើក ឬបិទការរំញ័រលើទូរស័ព្ទពេលមានសកម្មភាពក្នុងហ្គេម។",
      kOffOn, 2, 0, 1, 1, 0 },
    { SettingKind::Section, MS_MAX, "លំនាំដើម", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::ActionReset, MS_MAX, "កំណត់ការគ្រប់គ្រងទៅលំនាំដើម",
      "ត្រឡប់ការកំណត់ការគ្រប់គ្រងទាំងអស់ទៅជាតម្លៃលំនាំដើមវិញ។",
      nullptr, 0, 0, 0, 0, 0 },
};

// Tab 4: ប៊ូតុងក្តារចុច (Keybinds - PC Keyboard & Mouse)
static const SettingItem kKeybindItems[] = {
    { SettingKind::Section, MS_MAX, "ចលនាថ្មើរជើង", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Keybind, MS_MAX, "ដើរទៅមុខ", "ចុច Enter ឬចុចលើជួរនេះ ដើម្បីផ្លាស់ប្ដូរប៊ូតុងដើរទៅមុខ។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_PED_MOVE_Y, false },
    { SettingKind::Keybind, MS_MAX, "ដើរថយក្រោយ", "ចុច Enter ឬចុចលើជួរនេះ ដើម្បីផ្លាស់ប្ដូរប៊ូតុងដើរថយក្រោយ។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_PED_MOVE_Y, true },
    { SettingKind::Keybind, MS_MAX, "ដើរទៅឆ្វេង", "ចុច Enter ឬចុចលើជួរនេះ ដើម្បីផ្លាស់ប្ដូរប៊ូតុងដើរទៅឆ្វេង។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_PED_MOVE_X, true },
    { SettingKind::Keybind, MS_MAX, "ដើរទៅស្ដាំ", "ចុច Enter ឬចុចលើជួរនេះ ដើម្បីផ្លាស់ប្ដូរប៊ូតុងដើរទៅស្ដាំ។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_PED_MOVE_X, false },
    { SettingKind::Keybind, MS_MAX, "រត់លឿន", "ប៊ូតុងសម្រាប់រត់លឿន (Sprint)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_SPRINT, false },
    { SettingKind::Keybind, MS_MAX, "លោត", "ប៊ូតុងសម្រាប់លោត និងតោងឡើងជញ្ជាំង (Jump)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_JUMP, false },
    { SettingKind::Keybind, MS_MAX, "អង្គុយ / ឱន", "ប៊ូតុងសម្រាប់អង្គុយ ឬឱនខ្លួន (Crouch)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_CROUCH, false },

    { SettingKind::Section, MS_MAX, "ប្រយុទ្ធ និងអាវុធ", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Keybind, MS_MAX, "វាយ / បាញ់", "ប៊ូតុងសម្រាប់វាយ ឬបាញ់អាវុធ (Attack / Fire)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_ATTACK, false },
    { SettingKind::Keybind, MS_MAX, "តម្រង់បាញ់", "ប៊ូតុងសម្រាប់តម្រង់គោលដៅ (Aim / Target)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_ENTER_AND_EXIT_TARGETING, false },
    { SettingKind::Keybind, MS_MAX, "អាវុធបន្ទាប់", "ប្ដូរទៅអាវុធបន្ទាប់ (Next Weapon)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_NEXT_WEAPON, false },
    { SettingKind::Keybind, MS_MAX, "អាវុធមុន", "ប្ដូរទៅអាវុធមុន (Previous Weapon)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_PREV_WEAPON, false },
    { SettingKind::Keybind, MS_MAX, "មើលទៅក្រោយ", "ប៊ូតុងសម្រាប់ងាកមើលទៅក្រោយពេលដើរ។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_PED_LOOK_BACK, false },

    { SettingKind::Section, MS_MAX, "រថយន្ត", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Keybind, MS_MAX, "ចូល / ចេញរថយន្ត", "ប៊ូតុងសម្រាប់ឡើង ឬចុះពីរថយន្ត (Enter / Exit)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_ENTER_CAR, false },
    { SettingKind::Keybind, MS_MAX, "បង្កើនល្បឿន", "ប៊ូតុងជាន់ហ្គាសរថយន្ត (Accelerate)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_ACCELERATE, false },
    { SettingKind::Keybind, MS_MAX, "ហ្វ្រាំង / ថយក្រោយ", "ប៊ូតុងជាន់ហ្វ្រាំង ឬបើកថយក្រោយ (Brake / Reverse)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_BRAKE, false },
    { SettingKind::Keybind, MS_MAX, "បត់ឆ្វេង", "ប៊ូតុងបត់រថយន្តទៅឆ្វេង (Steer Left)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_VEHICLE_STEER_X, true },
    { SettingKind::Keybind, MS_MAX, "បត់ស្ដាំ", "ប៊ូតុងបត់រថយន្តទៅស្ដាំ (Steer Right)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_VEHICLE_STEER_X, false },
    { SettingKind::Keybind, MS_MAX, "ហ្វ្រាំងដៃ", "ប៊ូតុងទាញហ្វ្រាំងដៃ (Handbrake)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_HANDBRAKE, false },
    { SettingKind::Keybind, MS_MAX, "ស៊ីផ្លេ", "ប៊ូតុងចុចស៊ីផ្លេរថយន្ត (Horn)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_HORN, false },
    { SettingKind::Keybind, MS_MAX, "នីត្រូ (Nitro)", "ប៊ូតុងបើកល្បឿននីត្រូរថយន្ត។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_NITRO, false },
    { SettingKind::Keybind, MS_MAX, "វិទ្យុបន្ទាប់", "ប្ដូរប៉ុស្តិ៍វិទ្យុបន្ទាប់ក្នុងរថយន្ត។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_RADIO_NEXT_STATION, false },
    { SettingKind::Keybind, MS_MAX, "វិទ្យុមុន", "ប្ដូរប៉ុស្តិ៍វិទ្យុមុនក្នុងរថយន្ត។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_RADIO_PREV_STATION, false },

    { SettingKind::Section, MS_MAX, "កាមេរ៉ា និងទូទៅ", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::Keybind, MS_MAX, "ប្ដូរមុំកាមេរ៉ា", "ប្ដូរចម្ងាយ ឬមុំកាមេរ៉ា (Change Camera)។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_CAMERA_CLOSER, false },
    { SettingKind::Keybind, MS_MAX, "សកម្មភាព / ទូរស័ព្ទ", "ប៊ូតុងប្រើប្រាស់សកម្មភាពទូទៅ ឬទូរស័ព្ទ។", nullptr, 0, 0, 0, 0, 0, HID_MAPPING_PHONE, false },

    { SettingKind::Section, MS_MAX, "លំនាំដើម", nullptr, nullptr, 0, 0, 0, 0, 0 },
    { SettingKind::ActionResetKeybinds, MS_MAX, "កំណត់ប៊ូតុងក្តារចុចទៅលំនាំដើម",
      "ត្រឡប់ការកំណត់ប៊ូតុងក្តារចុច និងកណ្ដុរទាំងអស់ទៅជាលំនាំដើមវិញ។",
      nullptr, 0, 0, 0, 0, 0 },
};

static const SettingItem *GetTabItems(int tab, int &outCount) {
    switch (tab) {
        case 0: outCount = (int)(sizeof(kDisplayItems) / sizeof(kDisplayItems[0])); return kDisplayItems;
        case 1: outCount = (int)(sizeof(kGraphicsItems) / sizeof(kGraphicsItems[0])); return kGraphicsItems;
        case 2: outCount = (int)(sizeof(kAudioItems) / sizeof(kAudioItems[0])); return kAudioItems;
        case 3: outCount = (int)(sizeof(kControlsItems) / sizeof(kControlsItems[0])); return kControlsItems;
        default: outCount = (int)(sizeof(kKeybindItems) / sizeof(kKeybindItems[0])); return kKeybindItems;
    }
}

static void GetKeybindLabel(HIDMapping mapping, bool negate, char *outBuf, size_t outCap) {
    if (!outBuf || outCap == 0) return;
    outBuf[0] = '\0';
    if (CHID::GetInstance() && CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD) {
        CHIDKeyboard *kb = (CHIDKeyboard *)CHID::GetInstance();
        GxtChar *gxt = kb->GetMappingString(mapping, negate);
        if (gxt) {
            size_t j = 0;
            for (size_t i = 0; gxt[i] != 0 && j + 1 < outCap; ++i) {
                uint16_t ch = (uint16_t)gxt[i];
                if (ch >= 32 && ch < 127) {
                    outBuf[j++] = (char)ch;
                }
            }
            outBuf[j] = '\0';
        }
    }
    if (!outBuf[0]) {
        snprintf(outBuf, outCap, "---");
    }
}

static void ApplyKeybindReplacement(HIDMapping mapping, bool negate, OSKeyboardKey key, MouseButtons mouseBtn) {
    if (!CHID::GetInstance() || CHID::GetInputType() != HID_INPUT_TYPE_KEYBOARD) return;
    CHIDKeyboard *kb = (CHIDKeyboard *)CHID::GetInstance();
    kb->ReplaceMapping(mapping, key, negate, mouseBtn);
    if (mapping == HID_MAPPING_PHONE) {
        kb->ReplaceMapping(HID_MAPPING_SWAP_WEAPONS_AND_PURCHASE, key, false, mouseBtn);
        kb->ReplaceMapping(HID_MAPPING_DROP_ITEM, key, false, mouseBtn);
    } else if (mapping == HID_MAPPING_VEHICLE_STEER_X) {
        kb->ReplaceMapping(negate ? HID_MAPPING_VEHICLE_STEER_LEFT : HID_MAPPING_VEHICLE_STEER_RIGHT,
                           key, false, mouseBtn);
    }
    kb->SaveMappingsToDisk();
}

static void ResetAllKeybinds() {
    CHIDKeyboard::RestoreDefaultMappings();
    if (CHID::GetInstance() && CHID::GetInputType() == HID_INPUT_TYPE_KEYBOARD) {
        ((CHIDKeyboard *)CHID::GetInstance())->SaveMappingsToDisk();
    }
}

// --- State ---
static bool g_open = false;
static Page g_page = Page::Main;
static int g_mainSel = 0;      // 0..3
static int g_settingsTab = 0;  // 0..3
static int g_settingSel = 1;   // index into current tab items (non-section)
static int g_quitSel = 1;      // 0 = Quit, 1 = Cancel (safe default)
static float g_fadeAlpha = 0.0f;
static bool g_scrollToSelected = false;
static bool g_rebindActive = false;
static int g_rebindItemIdx = -1;
static int g_rebindArmFrames = 0; // ignore the opening click frame so LMB click doesn't bind immediately

static int FirstSelectableIndex(int tab) {
    int count = 0;
    const SettingItem *items = GetTabItems(tab, count);
    for (int i = 0; i < count; ++i) {
        if (items[i].kind != SettingKind::Section) return i;
    }
    return 0;
}

static void MoveSettingSelection(int dir) {
    int count = 0;
    const SettingItem *items = GetTabItems(g_settingsTab, count);
    if (count <= 0) return;
    int idx = g_settingSel;
    for (int step = 0; step < count; ++step) {
        idx = (idx + dir + count) % count;
        if (items[idx].kind != SettingKind::Section) {
            g_settingSel = idx;
            g_scrollToSelected = true;
            return;
        }
    }
}

static void ApplyLiveSetting(MobileSetting ms) {
    if (ms == MS_SFXVolume) {
        AudioEngine.SetEffectsMasterVolume(MobileSettings::Get(MS_SFXVolume));
    } else if (ms == MS_MusicVolume) {
        AudioEngine.SetMusicMasterVolume(MobileSettings::Get(MS_MusicVolume));
    } else if (ms == MS_HUD) {
        Minimap3D::SetHidden(MobileSettings::Get(MS_HUD) == 0);
    }
    Menu_SaveSettings();
}

static void ResetTabDefaults(int tab) {
    int count = 0;
    const SettingItem *items = GetTabItems(tab, count);
    for (int i = 0; i < count; ++i) {
        if (items[i].setting < MS_MAX) {
            MobileSettings::SetDefault(items[i].setting);
            ApplyLiveSetting(items[i].setting);
        }
    }
    Menu_SaveSettings();
}

static void AdjustSetting(const SettingItem &it, int dir) {
    if (it.kind == SettingKind::Slider && it.setting < MS_MAX) {
        int cur = MobileSettings::Get(it.setting);
        int next = cur + dir * it.step;
        if (next < it.minVal) next = it.minVal;
        if (next > it.maxVal) next = it.maxVal;
        if (next != cur) {
            MobileSettings::Set(it.setting, next);
            ApplyLiveSetting(it.setting);
        }
    } else if (it.kind == SettingKind::Cycle && it.setting < MS_MAX && it.optionCount > 0) {
        int cur = MobileSettings::Get(it.setting);
        int rel = cur - it.minVal;
        rel = (rel + dir + it.optionCount) % it.optionCount;
        int next = it.minVal + rel;
        MobileSettings::Set(it.setting, next);
        ApplyLiveSetting(it.setting);
    }
}

static void ActivateMainItem(int idx) {
    switch (idx) {
        case 0: // បន្តលេង (Resume)
            Close();
            break;
        case 1: // ផែនទី (Map)
            Close();
            gMobileMenu.InitForPauseMap();
            break;
        case 2: // ការកំណត់ (Settings)
            g_page = Page::Settings;
            g_settingSel = FirstSelectableIndex(g_settingsTab);
            g_scrollToSelected = true;
            break;
        case 3: // ចាកចេញពីហ្គេម (Quit)
            g_page = Page::ConfirmQuit;
            g_quitSel = 1;
            break;
        default:
            break;
    }
}

// --- Vector Icon Helpers (Pure RwIm2D via ImDrawList, zero external textures) ---
static void DrawPlayIcon(ImDrawList *dl, ImVec2 c, float r, ImU32 col) {
    ImVec2 p1(c.x - r * 0.45f, c.y - r * 0.65f);
    ImVec2 p2(c.x - r * 0.45f, c.y + r * 0.65f);
    ImVec2 p3(c.x + r * 0.72f, c.y);
    dl->AddTriangleFilled(p1, p2, p3, col);
}

static void DrawMapPinIcon(ImDrawList *dl, ImVec2 c, float r, ImU32 col, ImU32 holeCol) {
    ImVec2 top(c.x, c.y - r * 0.18f);
    dl->AddCircleFilled(top, r * 0.56f, col, 20);
    dl->AddTriangleFilled(ImVec2(c.x - r * 0.48f, c.y + r * 0.05f),
                          ImVec2(c.x + r * 0.48f, c.y + r * 0.05f),
                          ImVec2(c.x, c.y + r * 0.90f), col);
    dl->AddCircleFilled(top, r * 0.22f, holeCol, 16);
}

static void DrawGearIcon(ImDrawList *dl, ImVec2 c, float r, ImU32 col, ImU32 holeCol) {
    const int teeth = 8;
    for (int i = 0; i < teeth; ++i) {
        float a = (float)i * (6.2831853f / teeth);
        ImVec2 p(c.x + cosf(a) * r * 0.72f, c.y + sinf(a) * r * 0.72f);
        dl->AddCircleFilled(p, r * 0.22f, col, 10);
    }
    dl->AddCircleFilled(c, r * 0.62f, col, 20);
    dl->AddCircleFilled(c, r * 0.27f, holeCol, 16);
}

static void DrawPowerIcon(ImDrawList *dl, ImVec2 c, float r, ImU32 col) {
    dl->PathArcTo(c, r * 0.68f, -1.05f, 4.19f, 20);
    dl->PathStroke(col, 0, r * 0.22f);
    dl->AddLine(ImVec2(c.x, c.y - r * 0.88f), ImVec2(c.x, c.y - r * 0.12f), col, r * 0.22f);
}

static void DrawChevronRight(ImDrawList *dl, ImVec2 c, float r, ImU32 col) {
    dl->AddLine(ImVec2(c.x - r * 0.35f, c.y - r * 0.55f), ImVec2(c.x + r * 0.30f, c.y), col, 2.0f);
    dl->AddLine(ImVec2(c.x + r * 0.30f, c.y), ImVec2(c.x - r * 0.35f, c.y + r * 0.55f), col, 2.0f);
}

static void DrawChevronLeft(ImDrawList *dl, ImVec2 c, float r, ImU32 col) {
    dl->AddLine(ImVec2(c.x + r * 0.35f, c.y - r * 0.55f), ImVec2(c.x - r * 0.30f, c.y), col, 2.0f);
    dl->AddLine(ImVec2(c.x - r * 0.30f, c.y), ImVec2(c.x + r * 0.35f, c.y + r * 0.55f), col, 2.0f);
}

static void DrawCheckmark(ImDrawList *dl, ImVec2 c, float r, ImU32 col) {
    dl->AddLine(ImVec2(c.x - r * 0.55f, c.y + r * 0.05f), ImVec2(c.x - r * 0.10f, c.y + r * 0.48f), col, 2.2f);
    dl->AddLine(ImVec2(c.x - r * 0.10f, c.y + r * 0.48f), ImVec2(c.x + r * 0.62f, c.y - r * 0.45f), col, 2.2f);
}

static void DrawTabWatermark(ImDrawList *dl, int tab, ImVec2 c, float r, ImU32 col) {
    if (tab == 0) {
        // Monitor outline
        dl->AddRect(ImVec2(c.x - r, c.y - r * 0.72f), ImVec2(c.x + r, c.y + r * 0.45f), col, 4.0f, 0, 2.2f);
        dl->AddLine(ImVec2(c.x, c.y + r * 0.45f), ImVec2(c.x, c.y + r * 0.78f), col, 2.2f);
        dl->AddLine(ImVec2(c.x - r * 0.45f, c.y + r * 0.78f), ImVec2(c.x + r * 0.45f, c.y + r * 0.78f), col, 2.2f);
    } else if (tab == 1) {
        // 4-point sparkle/star outline
        ImVec2 pts[8] = {
            ImVec2(c.x, c.y - r),
            ImVec2(c.x + r * 0.25f, c.y - r * 0.25f),
            ImVec2(c.x + r, c.y),
            ImVec2(c.x + r * 0.25f, c.y + r * 0.25f),
            ImVec2(c.x, c.y + r),
            ImVec2(c.x - r * 0.25f, c.y + r * 0.25f),
            ImVec2(c.x - r, c.y),
            ImVec2(c.x - r * 0.25f, c.y - r * 0.25f),
        };
        dl->AddPolyline(pts, 8, col, true, 2.2f);
    } else if (tab == 2) {
        // Speaker + sound waves
        ImVec2 body[4] = {
            ImVec2(c.x - r * 0.75f, c.y - r * 0.28f),
            ImVec2(c.x - r * 0.35f, c.y - r * 0.28f),
            ImVec2(c.x + r * 0.12f, c.y - r * 0.72f),
            ImVec2(c.x + r * 0.12f, c.y + r * 0.72f),
        };
        dl->AddLine(body[0], body[1], col, 2.2f);
        dl->AddLine(body[1], body[2], col, 2.2f);
        dl->AddLine(body[2], body[3], col, 2.2f);
        dl->AddLine(body[3], ImVec2(c.x - r * 0.35f, c.y + r * 0.28f), col, 2.2f);
        dl->AddLine(ImVec2(c.x - r * 0.35f, c.y + r * 0.28f), ImVec2(c.x - r * 0.75f, c.y + r * 0.28f), col, 2.2f);
        dl->AddLine(ImVec2(c.x - r * 0.75f, c.y + r * 0.28f), body[0], col, 2.2f);
        dl->PathArcTo(ImVec2(c.x + r * 0.18f, c.y), r * 0.42f, -0.75f, 0.75f, 12);
        dl->PathStroke(col, 0, 2.2f);
        dl->PathArcTo(ImVec2(c.x + r * 0.18f, c.y), r * 0.72f, -0.75f, 0.75f, 12);
        dl->PathStroke(col, 0, 2.2f);
    } else {
        // D-Pad / Controls outline
        dl->AddRect(ImVec2(c.x - r * 0.90f, c.y - r * 0.55f), ImVec2(c.x + r * 0.90f, c.y + r * 0.55f), col, r * 0.35f, 0, 2.2f);
        dl->AddLine(ImVec2(c.x - r * 0.50f, c.y), ImVec2(c.x - r * 0.18f, c.y), col, 2.2f);
        dl->AddLine(ImVec2(c.x - r * 0.34f, c.y - r * 0.16f), ImVec2(c.x - r * 0.34f, c.y + r * 0.16f), col, 2.2f);
        dl->AddCircle(ImVec2(c.x + r * 0.42f, c.y - r * 0.12f), r * 0.10f, col, 10, 2.0f);
        dl->AddCircle(ImVec2(c.x + r * 0.22f, c.y + r * 0.12f), r * 0.10f, col, 10, 2.0f);
    }
}

static float DrawKeycap(ImDrawList *dl, ImFont *font, float fontSize, ImVec2 pos, const char *txt, float alpha) {
    ImVec2 ts = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, txt);
    float padX = 8.0f;
    float w = (ts.x + padX * 2.0f > 28.0f) ? (ts.x + padX * 2.0f) : 28.0f;
    float h = 26.0f;
    ImU32 bg = IM_COL32(20, 25, 34, (int)(225 * alpha));
    ImU32 bd = IM_COL32(255, 255, 255, (int)(45 * alpha));
    ImU32 fg = IM_COL32(226, 232, 240, (int)(245 * alpha));
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), bg, 5.0f);
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), bd, 5.0f, 0, 1.0f);
    dl->AddText(font, fontSize, ImVec2(pos.x + (w - ts.x) * 0.5f, pos.y + (h - ts.y) * 0.5f), fg, txt);
    return w;
}

static float DrawArrowKeycap(ImDrawList *dl, ImVec2 pos, int dir, float alpha) {
    // dir: 0 = Up, 1 = Down, 2 = Left, 3 = Right
    float w = 28.0f;
    float h = 26.0f;
    ImU32 bg = IM_COL32(20, 25, 34, (int)(225 * alpha));
    ImU32 bd = IM_COL32(255, 255, 255, (int)(45 * alpha));
    ImU32 fg = IM_COL32(226, 232, 240, (int)(245 * alpha));
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), bg, 5.0f);
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), bd, 5.0f, 0, 1.0f);
    ImVec2 c(pos.x + w * 0.5f, pos.y + h * 0.5f);
    float r = 4.5f;
    if (dir == 0) {
        dl->AddTriangleFilled(ImVec2(c.x, c.y - r), ImVec2(c.x - r, c.y + r * 0.7f), ImVec2(c.x + r, c.y + r * 0.7f), fg);
    } else if (dir == 1) {
        dl->AddTriangleFilled(ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y - r * 0.7f), ImVec2(c.x + r, c.y - r * 0.7f), fg);
    } else if (dir == 2) {
        dl->AddTriangleFilled(ImVec2(c.x - r, c.y), ImVec2(c.x + r * 0.7f, c.y - r), ImVec2(c.x + r * 0.7f, c.y + r), fg);
    } else {
        dl->AddTriangleFilled(ImVec2(c.x + r, c.y), ImVec2(c.x - r * 0.7f, c.y - r), ImVec2(c.x - r * 0.7f, c.y + r), fg);
    }
    return w;
}

} // namespace

bool IsOpen() {
    return g_open;
}

void Open() {
    if (g_open) return;
    g_open = true;
    g_page = Page::Main;
    g_mainSel = 0;
    g_fadeAlpha = 0.0f;
    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_START, 0.0f, 1.0f);
}

void Close() {
    if (!g_open) return;
    g_open = false;
    g_page = Page::Main;
    g_fadeAlpha = 0.0f;
    g_rebindActive = false;
    g_rebindItemIdx = -1;
    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
}

bool IsWaitingForKeybind() {
    return g_open && g_page == Page::Settings && g_rebindActive && g_rebindArmFrames <= 0;
}

bool OnRawOSKey(int osKey, bool pressed) {
    if (!IsWaitingForKeybind()) return false;
    if (!pressed) return true;
    if (osKey == KK_ESCAPE) {
        g_rebindActive = false;
        g_rebindItemIdx = -1;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
        return true;
    }
    if (osKey >= 0 && osKey < KK_MAX) {
        int count = 0;
        const SettingItem *items = GetTabItems(g_settingsTab, count);
        if (g_rebindItemIdx >= 0 && g_rebindItemIdx < count &&
            items[g_rebindItemIdx].kind == SettingKind::Keybind) {
            ApplyKeybindReplacement(items[g_rebindItemIdx].hidMapping,
                                    items[g_rebindItemIdx].hidNegate,
                                    (OSKeyboardKey)osKey, NUM_MOUSE_BUTTON_MAPPINGS);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        }
        g_rebindActive = false;
        g_rebindItemIdx = -1;
        return true;
    }
    return true;
}

bool OnRawMouseBind(int mouseBtn) {
    if (!IsWaitingForKeybind()) return false;
    if (mouseBtn >= 0 && mouseBtn < NUM_MOUSE_BUTTON_MAPPINGS) {
        int count = 0;
        const SettingItem *items = GetTabItems(g_settingsTab, count);
        if (g_rebindItemIdx >= 0 && g_rebindItemIdx < count &&
            items[g_rebindItemIdx].kind == SettingKind::Keybind) {
            ApplyKeybindReplacement(items[g_rebindItemIdx].hidMapping,
                                    items[g_rebindItemIdx].hidNegate,
                                    KK_MAX, (MouseButtons)mouseBtn);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        }
        g_rebindActive = false;
        g_rebindItemIdx = -1;
        return true;
    }
    return true;
}

void Toggle() {
    if (g_open) Close();
    else Open();
}

bool OnKeyEvent(int sampKey, bool pressed) {
    if (!g_open) return false;
    if (!pressed) return true; // Consume key-up while open so game doesn't react

    if (g_page == Page::Main) {
        switch (sampKey) {
            case SAMP_KEY_ESCAPE:
                Close();
                return true;
            case SAMP_KEY_UP:
                g_mainSel = (g_mainSel + 3) % 4;
                return true;
            case SAMP_KEY_DOWN:
                g_mainSel = (g_mainSel + 1) % 4;
                return true;
            case SAMP_KEY_ENTER:
                ActivateMainItem(g_mainSel);
                return true;
            default:
                return true;
        }
    } else if (g_page == Page::Settings) {
        if (g_rebindActive) {
            if (sampKey == SAMP_KEY_ESCAPE) {
                g_rebindActive = false;
                g_rebindItemIdx = -1;
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
            }
            return true;
        }
        int count = 0;
        const SettingItem *items = GetTabItems(g_settingsTab, count);
        switch (sampKey) {
            case SAMP_KEY_ESCAPE:
            case SAMP_KEY_BACKSPACE:
                g_page = Page::Main;
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                return true;
            case SAMP_KEY_Q:
                g_settingsTab = (g_settingsTab + kTabCount - 1) % kTabCount;
                g_settingSel = FirstSelectableIndex(g_settingsTab);
                g_scrollToSelected = true;
                return true;
            case SAMP_KEY_E:
                g_settingsTab = (g_settingsTab + 1) % kTabCount;
                g_settingSel = FirstSelectableIndex(g_settingsTab);
                g_scrollToSelected = true;
                return true;
            case SAMP_KEY_UP:
                MoveSettingSelection(-1);
                return true;
            case SAMP_KEY_DOWN:
                MoveSettingSelection(1);
                return true;
            case SAMP_KEY_LEFT:
                if (g_settingSel >= 0 && g_settingSel < count)
                    AdjustSetting(items[g_settingSel], -1);
                return true;
            case SAMP_KEY_RIGHT:
                if (g_settingSel >= 0 && g_settingSel < count)
                    AdjustSetting(items[g_settingSel], 1);
                return true;
            case SAMP_KEY_ENTER:
                if (g_settingSel >= 0 && g_settingSel < count) {
                    if (items[g_settingSel].kind == SettingKind::ActionReset) {
                        ResetTabDefaults(g_settingsTab);
                    } else if (items[g_settingSel].kind == SettingKind::ActionResetKeybinds) {
                        ResetAllKeybinds();
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                    } else if (items[g_settingSel].kind == SettingKind::ActionEditControls) {
                        Close();
                        gMobileMenu.InitForAdjustableHUD();
                    } else if (items[g_settingSel].kind == SettingKind::Keybind) {
                        g_rebindActive = true;
                        g_rebindItemIdx = g_settingSel;
                        g_rebindArmFrames = 2;
                    } else if (items[g_settingSel].kind == SettingKind::Cycle) {
                        AdjustSetting(items[g_settingSel], 1);
                    }
                }
                return true;
            default:
                return true;
        }
    } else if (g_page == Page::ConfirmQuit) {
        switch (sampKey) {
            case SAMP_KEY_ESCAPE:
            case SAMP_KEY_BACKSPACE:
                g_page = Page::Main;
                return true;
            case SAMP_KEY_LEFT:
            case SAMP_KEY_RIGHT:
                g_quitSel = 1 - g_quitSel;
                return true;
            case SAMP_KEY_ENTER:
                if (g_quitSel == 0) {
                    RsGlobal.quit = true;
                } else {
                    g_page = Page::Main;
                }
                return true;
            default:
                return true;
        }
    }
    return true;
}

void Render(float screenW, float screenH, const char *serverName, uint16_t localPlayerId) {
    if (!g_open || screenW <= 0.0f || screenH <= 0.0f) return;

    if (g_rebindArmFrames > 0) g_rebindArmFrames--;

    ImGuiIO &io = ImGui::GetIO();
    float dt = (io.DeltaTime > 0.0f && io.DeltaTime < 0.25f) ? io.DeltaTime : 0.016f;
    g_fadeAlpha += dt * 6.5f;
    if (g_fadeAlpha > 1.0f) g_fadeAlpha = 1.0f;
    const float a = g_fadeAlpha;

    // Responsive UI scale: crisp on desktop PC, compact & comfortable on mobile phones (Android/iOS)
#if defined(__ANDROID__) || defined(__APPLE__)
    float uiScale = screenH / 1180.0f;
    if (uiScale < 0.62f) uiScale = 0.62f;
    if (uiScale > 0.88f) uiScale = 0.88f;
#else
    float uiScale = screenH / 900.0f;
    if (uiScale < 0.72f) uiScale = 0.72f;
    if (uiScale > 1.15f) uiScale = 1.15f;
#endif

    ImFont *font = ImGui::GetFont();
    const float baseFontSz = font ? font->FontSize : 19.0f;
    const float titleSz = baseFontSz * 1.62f * uiScale;
    const float subSz = baseFontSz * 0.86f * uiScale;
    const float itemTitleSz = baseFontSz * 1.04f * uiScale;
    const float itemSubSz = baseFontSz * 0.82f * uiScale;
    const float secSz = baseFontSz * 0.78f * uiScale;

    // Full-screen darkened backdrop over live 3D game world (seamless edge-to-edge)
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(screenW, screenH), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 6.0f * uiScale);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.03f, 0.05f, 0.08f, 0.84f * a));

    ImGuiWindowFlags rootFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar;
    if (!ImGui::Begin("##SampKhmerPauseRoot", nullptr, rootFlags)) {
        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);
        return;
    }

    ImDrawList *dl = ImGui::GetWindowDrawList();

    // Subtle full-screen top-to-bottom dark vignette (zero vertical seam)
    dl->AddRectFilledMultiColor(
        ImVec2(0.0f, 0.0f), ImVec2(screenW, screenH),
        IM_COL32(6, 10, 16, (int)(95 * a)), IM_COL32(6, 10, 16, (int)(95 * a)),
        IM_COL32(4, 7, 12, (int)(145 * a)), IM_COL32(4, 7, 12, (int)(145 * a)));

    // Palette constants
    const ImU32 colBlue = IM_COL32(59, 130, 246, (int)(255 * a));
    const ImU32 colBlueBright = IM_COL32(37, 99, 235, (int)(255 * a));
    const ImU32 colCardDark = IM_COL32(16, 20, 28, (int)(216 * a));
    const ImU32 colCardHover = IM_COL32(26, 34, 48, (int)(230 * a));
    const ImU32 colCardActive = IM_COL32(246, 248, 252, (int)(255 * a));
    const ImU32 colBorderSubtle = IM_COL32(255, 255, 255, (int)(26 * a));
    const ImU32 colBorderHover = IM_COL32(59, 130, 246, (int)(135 * a));
    const ImU32 colTextWhite = IM_COL32(248, 250, 252, (int)(255 * a));
    const ImU32 colTextMuted = IM_COL32(148, 163, 184, (int)(235 * a));
    const ImU32 colTextDark = IM_COL32(15, 20, 28, (int)(255 * a));
    const ImU32 colTextDarkSub = IM_COL32(71, 85, 105, (int)(255 * a));

#if defined(__ANDROID__) || defined(__APPLE__)
    const float padX = screenW * 0.045f;
    const float padY = screenH * 0.045f;
#else
    const float padX = screenW * 0.065f;
    const float padY = screenH * 0.065f;
#endif
    const float contentW = screenW - padX * 2.0f;

    if (g_page == Page::Main) {
        // --- Header ---
        SampShapedText::Draw(dl, font, titleSz, ImVec2(padX, padY), colTextWhite, "ផ្អាកហ្គេមបណ្ដោះអាសន្ន", 0.0f, true);
        SampShapedText::Draw(dl, font, subSz, ImVec2(padX, padY + titleSz + 10.0f * uiScale), colTextMuted,
                             "ជ្រើសរើសម៉ឺនុយ ឬចុច ESC ដើម្បីត្រឡប់ចូលហ្គេម");

        // Top-right server & player badge
        char infoBuf[192];
        const char *srv = (serverName && serverName[0]) ? serverName : "Real Life Roleplay";
        snprintf(infoBuf, sizeof(infoBuf), "%s  |  ID %u", srv, (unsigned)localPlayerId);
        ImVec2 infoSz = font->CalcTextSizeA(subSz, FLT_MAX, 0.0f, infoBuf);
        ImVec2 pillMin(screenW - padX - infoSz.x - 24.0f * uiScale, padY + 6.0f * uiScale);
        ImVec2 pillMax(screenW - padX, pillMin.y + infoSz.y + 14.0f * uiScale);
        dl->AddRectFilled(pillMin, pillMax, colCardDark, 6.0f);
        dl->AddRect(pillMin, pillMax, colBorderSubtle, 6.0f, 0, 1.0f);
        dl->AddText(font, subSz, ImVec2(pillMin.x + 12.0f * uiScale, pillMin.y + 7.0f * uiScale), colTextMuted, infoBuf);

        // Full-width divider with cobalt-blue left accent bar
        float divY = padY + titleSz + subSz + 30.0f * uiScale;
        dl->AddLine(ImVec2(padX, divY), ImVec2(screenW - padX, divY), IM_COL32(255, 255, 255, (int)(32 * a)), 1.0f);
        dl->AddRectFilled(ImVec2(padX, divY - 1.5f), ImVec2(padX + 68.0f * uiScale, divY + 2.0f), colBlue, 1.5f);

        // --- 4 Stacked Menu Cards (Left-aligned, matching @newthingscity) ---
        struct MainCardDef {
            const char *title;
            const char *subtitle;
        };
        static const MainCardDef kCards[4] = {
            { "បន្តលេង", "ត្រឡប់ចូលហ្គេមវិញ" },
            { "ផែនទី", "មើលផែនទីទីក្រុង និងដាក់គោលដៅ GPS" },
            { "ការកំណត់", "អេក្រង់  ក្រាហ្វិក  សំឡេង  ការគ្រប់គ្រង" },
            { "ចាកចេញពីហ្គេម", "បិទហ្គេម Real Life Roleplay" },
        };

        float cardW = screenW * 0.34f;
        if (cardW < 340.0f * uiScale) cardW = 340.0f * uiScale;
        if (cardW > contentW) cardW = contentW;
        float cardH = 78.0f * uiScale;
        float cardGap = 12.0f * uiScale;
        float curY = divY + 32.0f * uiScale;

        for (int i = 0; i < 4; ++i) {
            ImVec2 pMin(padX, curY);
            ImVec2 pMax(padX + cardW, curY + cardH);

            ImGui::SetCursorScreenPos(pMin);
            char idBuf[32];
            snprintf(idBuf, sizeof(idBuf), "##PauseCard%d", i);
            bool clicked = ImGui::InvisibleButton(idBuf, ImVec2(cardW, cardH));
            bool hovered = ImGui::IsItemHovered();
            if (hovered && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) {
                g_mainSel = i;
            }
            bool selected = (g_mainSel == i);

            ImU32 bg = selected ? colCardActive : (hovered ? colCardHover : colCardDark);
            ImU32 bd = selected ? colCardActive : (hovered ? colBorderHover : colBorderSubtle);
            dl->AddRectFilled(pMin, pMax, bg, 6.0f);
            dl->AddRect(pMin, pMax, bd, 6.0f, 0, 1.0f);

            // Left icon
            ImVec2 iconCenter(pMin.x + 30.0f * uiScale, (pMin.y + pMax.y) * 0.5f);
            float iconR = 11.0f * uiScale;
            ImU32 iconCol = selected ? colBlueBright : IM_COL32(203, 213, 225, (int)(230 * a));
            ImU32 holeCol = selected ? colCardActive : (hovered ? colCardHover : colCardDark);
            if (i == 0) DrawPlayIcon(dl, iconCenter, iconR, iconCol);
            else if (i == 1) DrawMapPinIcon(dl, iconCenter, iconR, iconCol, holeCol);
            else if (i == 2) DrawGearIcon(dl, iconCenter, iconR, iconCol, holeCol);
            else DrawPowerIcon(dl, iconCenter, iconR, iconCol);

            // Title + Subtitle (OpenType-shaped Khmer)
            float tx = pMin.x + 58.0f * uiScale;
            ImVec2 tSz = SampShapedText::CalcSize(font, itemTitleSz, kCards[i].title, 0.0f, true);
            ImVec2 sSz = SampShapedText::CalcSize(font, itemSubSz, kCards[i].subtitle, 0.0f, false);
            float blockH = tSz.y + sSz.y + 2.0f * uiScale;
            float titleY = pMin.y + (cardH - blockH) * 0.5f;
            SampShapedText::Draw(dl, font, itemTitleSz, ImVec2(tx, titleY),
                                 selected ? colTextDark : colTextWhite, kCards[i].title, 0.0f, true);
            SampShapedText::Draw(dl, font, itemSubSz, ImVec2(tx, titleY + tSz.y + 2.0f * uiScale),
                                 selected ? colTextDarkSub : colTextMuted, kCards[i].subtitle, 0.0f, false);

            // Right chevron
            DrawChevronRight(dl, ImVec2(pMax.x - 22.0f * uiScale, (pMin.y + pMax.y) * 0.5f),
                             7.0f * uiScale, selected ? colTextDark : colTextMuted);

            if (clicked) {
                g_mainSel = i;
                ActivateMainItem(i);
            }
            curY += cardH + cardGap;
        }

        // Bottom key-hint bar (PC)
#if !defined(__ANDROID__) && !defined(__APPLE__)
        float hintY = screenH - padY - 26.0f;
        float hx = padX;
        hx += DrawArrowKeycap(dl, ImVec2(hx, hintY), 0, a) + 4.0f;
        hx += DrawArrowKeycap(dl, ImVec2(hx, hintY), 1, a) + 8.0f;
        ImVec2 selLblSz = SampShapedText::CalcSize(font, subSz, "ជ្រើសរើស");
        SampShapedText::Draw(dl, font, subSz, ImVec2(hx, hintY + (26.0f - selLblSz.y) * 0.5f), colTextMuted, "ជ្រើសរើស");
        hx += selLblSz.x + 22.0f;

        hx += DrawKeycap(dl, font, subSz * 0.88f, ImVec2(hx, hintY), "Enter", a) + 8.0f;
        ImVec2 okLblSz = SampShapedText::CalcSize(font, subSz, "បញ្ជាក់");
        SampShapedText::Draw(dl, font, subSz, ImVec2(hx, hintY + (26.0f - okLblSz.y) * 0.5f), colTextMuted, "បញ្ជាក់");
        hx += okLblSz.x + 22.0f;

        hx += DrawKeycap(dl, font, subSz * 0.88f, ImVec2(hx, hintY), "Esc", a) + 8.0f;
        ImVec2 escLblSz = SampShapedText::CalcSize(font, subSz, "ត្រឡប់ចូលហ្គេម");
        SampShapedText::Draw(dl, font, subSz, ImVec2(hx, hintY + (26.0f - escLblSz.y) * 0.5f), colTextMuted, "ត្រឡប់ចូលហ្គេម");
#endif
    } else if (g_page == Page::Settings) {
        // --- Top Bar: Circular Back Button + "ការកំណត់" + Auto-Save Checkmark ---
        float backSz = 38.0f * uiScale;
        ImVec2 backPos(padX, padY + 2.0f * uiScale);
        ImGui::SetCursorScreenPos(backPos);
        bool backClicked = ImGui::InvisibleButton("##SettingsBackBtn", ImVec2(backSz, backSz));
        bool backHov = ImGui::IsItemHovered();
        ImVec2 backCenter(backPos.x + backSz * 0.5f, backPos.y + backSz * 0.5f);
        dl->AddCircleFilled(backCenter, backSz * 0.5f, backHov ? colCardHover : colCardDark, 24);
        dl->AddCircle(backCenter, backSz * 0.5f, backHov ? colBorderHover : colBorderSubtle, 24, 1.0f);
        DrawChevronLeft(dl, backCenter, 7.5f * uiScale, colTextWhite);
        if (backClicked) {
            g_page = Page::Main;
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
        }

        SampShapedText::Draw(dl, font, titleSz * 0.92f, ImVec2(padX + backSz + 14.0f * uiScale, padY),
                             colTextWhite, "ការកំណត់", 0.0f, true);

        // Top-right auto-save indicator
        const char *savedTxt = "ការកំណត់ត្រូវបានរក្សាទុកស្វ័យប្រវត្តិ";
        ImVec2 savedSz = SampShapedText::CalcSize(font, subSz, savedTxt);
        float savedX = screenW - padX - savedSz.x;
        float savedY = padY + 10.0f * uiScale;
        DrawCheckmark(dl, ImVec2(savedX - 14.0f * uiScale, savedY + savedSz.y * 0.5f), 8.0f * uiScale, colBlue);
        SampShapedText::Draw(dl, font, subSz, ImVec2(savedX, savedY), colTextMuted, savedTxt);

        // --- Tab Bar: [Q] អេក្រង់  ក្រាហ្វិក  សំឡេង  ការគ្រប់គ្រង [E] ---
        float tabY = padY + titleSz + 20.0f * uiScale;
        float tabH = 40.0f * uiScale;
        float tx = padX;

#if !defined(__ANDROID__) && !defined(__APPLE__)
        tx += DrawKeycap(dl, font, subSz * 0.88f, ImVec2(tx, tabY + (tabH - 26.0f) * 0.5f), "Q", a) + 14.0f * uiScale;
#endif

        for (int t = 0; t < kTabCount; ++t) {
            ImVec2 tsz = SampShapedText::CalcSize(font, itemTitleSz * 0.95f, kTabNames[t], 0.0f, true);
            float tw = tsz.x + 28.0f * uiScale;
            ImGui::SetCursorScreenPos(ImVec2(tx, tabY));
            char tid[32];
            snprintf(tid, sizeof(tid), "##SetTab%d", t);
            bool tClick = ImGui::InvisibleButton(tid, ImVec2(tw, tabH));
            bool tHov = ImGui::IsItemHovered();
            bool tAct = (g_settingsTab == t);

            ImU32 tCol = tAct ? colTextWhite : (tHov ? IM_COL32(215, 224, 236, (int)(255 * a)) : colTextMuted);
            SampShapedText::Draw(dl, font, itemTitleSz * 0.95f,
                                 ImVec2(tx + 14.0f * uiScale, tabY + (tabH - tsz.y) * 0.5f),
                                 tCol, kTabNames[t], 0.0f, tAct);
            if (tAct) {
                dl->AddRectFilled(ImVec2(tx + 8.0f * uiScale, tabY + tabH - 3.0f),
                                  ImVec2(tx + tw - 8.0f * uiScale, tabY + tabH), colBlue, 1.5f);
            }
            if (tClick) {
                g_rebindActive = false;
                g_rebindItemIdx = -1;
                g_settingsTab = t;
                g_settingSel = FirstSelectableIndex(g_settingsTab);
                g_scrollToSelected = true;
            }
            tx += tw + 6.0f * uiScale;
        }

#if !defined(__ANDROID__) && !defined(__APPLE__)
        tx += 8.0f * uiScale;
        DrawKeycap(dl, font, subSz * 0.88f, ImVec2(tx, tabY + (tabH - 26.0f) * 0.5f), "E", a);
#endif

        float bodyTop = tabY + tabH + 4.0f;
        dl->AddLine(ImVec2(padX, bodyTop), ImVec2(screenW - padX, bodyTop),
                    IM_COL32(255, 255, 255, (int)(28 * a)), 1.0f);

        // --- Two-Column Body ---
        float bottomBarH = 48.0f * uiScale;
        float bodyY = bodyTop + 18.0f * uiScale;
        float bodyH = screenH - bodyY - padY - bottomBarH;
        if (bodyH < 180.0f) bodyH = 180.0f;

        float leftW = contentW * 0.56f;
        float colGap = contentW * 0.04f;
        float rightX = padX + leftW + colGap;
        float rightW = contentW - leftW - colGap;

        int itemCount = 0;
        const SettingItem *items = GetTabItems(g_settingsTab, itemCount);
        if (g_settingSel < 0 || g_settingSel >= itemCount || items[g_settingSel].kind == SettingKind::Section) {
            g_settingSel = FirstSelectableIndex(g_settingsTab);
        }

        // Left scrollable column (scrollbar only shown when items overflow)
        ImGui::SetCursorScreenPos(ImVec2(padX, bodyY));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.06f, 0.08f, 0.12f, 0.25f * a));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.23f, 0.51f, 0.96f, 0.55f * a));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.23f, 0.51f, 0.96f, 0.85f * a));
        ImGui::BeginChild("##SettingsListScroll", ImVec2(leftW, bodyH), false, 0);

        ImDrawList *ldl = ImGui::GetWindowDrawList();
        float rowW = leftW - 14.0f * uiScale;
        float rowH = 50.0f * uiScale;
        const float clipTop = bodyY;
        const float clipBot = bodyY + bodyH;

        for (int i = 0; i < itemCount; ++i) {
            const SettingItem &it = items[i];
            if (it.kind == SettingKind::Section) {
                if (i > 0) ImGui::Dummy(ImVec2(1.0f, 8.0f * uiScale));
                ImVec2 sp = ImGui::GetCursorScreenPos();
                ImVec2 ssz = SampShapedText::CalcSize(font, secSz, it.label, 0.0f, true);
                if (sp.y >= clipTop - 1.0f && (sp.y + ssz.y) <= clipBot + 1.0f) {
                    SampShapedText::Draw(ldl, font, secSz, ImVec2(sp.x + 2.0f, sp.y + 2.0f), colBlue, it.label, 0.0f, true);
                }
                ImGui::Dummy(ImVec2(rowW, ssz.y + 8.0f * uiScale));
                continue;
            }

            ImVec2 rMin = ImGui::GetCursorScreenPos();
            ImVec2 rMax(rMin.x + rowW, rMin.y + rowH);
            if (g_scrollToSelected && g_settingSel == i) {
                ImGui::SetScrollHereY(0.5f);
                g_scrollToSelected = false;
            }

            // Pure RenderWare RwIm2D has no hardware scissor: cull rows outside the scroll viewport
            // so scrolled items never bleed over the header or bottom key-hint bar.
            if (rMin.y < clipTop - 2.0f || rMax.y > clipBot + 2.0f) {
                ImGui::Dummy(ImVec2(rowW, rowH));
                ImGui::Dummy(ImVec2(1.0f, 6.0f * uiScale));
                continue;
            }

            char rid[32];
            snprintf(rid, sizeof(rid), "##SetRow%d_%d", g_settingsTab, i);
            ImGui::InvisibleButton(rid, ImVec2(rowW, rowH));
            bool hov = ImGui::IsItemHovered();
            bool clicked = ImGui::IsItemClicked();
            bool activeDrag = ImGui::IsItemActive();

            if (hov && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) {
                g_settingSel = i;
            }
            if (clicked) {
                g_settingSel = i;
            }
            bool sel = (g_settingSel == i);

            ImU32 rBg = sel ? colCardActive : (hov ? colCardHover : colCardDark);
            ImU32 rBd = sel ? colCardActive : (hov ? colBorderHover : colBorderSubtle);
            ldl->AddRectFilled(rMin, rMax, rBg, 5.0f);
            ldl->AddRect(rMin, rMax, rBd, 5.0f, 0, 1.0f);

            ImU32 lblCol = sel ? colTextDark : colTextWhite;
            ImU32 subCol = sel ? colTextDarkSub : colTextMuted;

            // Left label (shaped Khmer Moul)
            ImVec2 lsz = SampShapedText::CalcSize(font, itemTitleSz * 0.86f, it.label, 0.0f, true);
            SampShapedText::Draw(ldl, font, itemTitleSz * 0.86f,
                                 ImVec2(rMin.x + 16.0f * uiScale, rMin.y + (rowH - lsz.y) * 0.5f),
                                 lblCol, it.label, 0.0f, true);

            // Right control widget
            float ctrlW = rowW * 0.44f;
            float ctrlX = rMax.x - ctrlW - 14.0f * uiScale;
            float midY = (rMin.y + rMax.y) * 0.5f;

            if (it.kind == SettingKind::Slider && it.setting < MS_MAX) {
                int val = MobileSettings::Get(it.setting);
                if (val < it.minVal) val = it.minVal;
                if (val > it.maxVal) val = it.maxVal;
                float norm = (it.maxVal > it.minVal)
                                 ? (float)(val - it.minVal) / (float)(it.maxVal - it.minVal)
                                 : 0.0f;

                char numBuf[16];
                snprintf(numBuf, sizeof(numBuf), "%d", val);
                ImVec2 nsz = font->CalcTextSizeA(subSz, FLT_MAX, 0.0f, numBuf);
                float numW = 36.0f * uiScale;
                float barX = ctrlX;
                float barW = ctrlW - numW - 8.0f * uiScale;

                if ((clicked || activeDrag) && io.MousePos.x >= barX - 8.0f && io.MousePos.x <= barX + barW + 8.0f) {
                    float t = (io.MousePos.x - barX) / barW;
                    if (t < 0.0f) t = 0.0f;
                    if (t > 1.0f) t = 1.0f;
                    int newVal = it.minVal + (int)lroundf(t * (float)(it.maxVal - it.minVal));
                    if (newVal != val) {
                        MobileSettings::Set(it.setting, newVal);
                        ApplyLiveSetting(it.setting);
                        val = newVal;
                        norm = (float)(val - it.minVal) / (float)(it.maxVal - it.minVal);
                        snprintf(numBuf, sizeof(numBuf), "%d", val);
                    }
                }

                const int segs = 16;
                float segGap = 3.0f * uiScale;
                float segW = (barW - segGap * (segs - 1)) / (float)segs;
                float segH = 12.0f * uiScale;
                int filledSegs = (int)lroundf(norm * (float)segs);

                for (int s = 0; s < segs; ++s) {
                    float sx = barX + s * (segW + segGap);
                    bool filled = (s < filledSegs);
                    bool isThumb = (filledSegs > 0 && s == filledSegs - 1);
                    float sh = isThumb ? (segH + 4.0f * uiScale) : segH;
                    ImU32 scol = filled ? colBlueBright
                                        : (sel ? IM_COL32(190, 200, 214, (int)(255 * a))
                                               : IM_COL32(60, 70, 86, (int)(210 * a)));
                    ldl->AddRectFilled(ImVec2(sx, midY - sh * 0.5f), ImVec2(sx + segW, midY + sh * 0.5f), scol, 2.0f);
                }

                ldl->AddText(font, subSz, ImVec2(rMax.x - 14.0f * uiScale - nsz.x, midY - nsz.y * 0.5f),
                             sel ? colTextDark : colTextWhite, numBuf);
            } else if (it.kind == SettingKind::Cycle && it.setting < MS_MAX && it.optionCount > 0) {
                int val = MobileSettings::Get(it.setting);
                int idx = val - it.minVal;
                if (idx < 0) idx = 0;
                if (idx >= it.optionCount) idx = it.optionCount - 1;
                const char *optTxt = it.options[idx];

                if (clicked) {
                    float ctrlMid = ctrlX + ctrlW * 0.5f;
                    if (io.MousePos.x >= ctrlX && io.MousePos.x < ctrlMid) {
                        AdjustSetting(it, -1);
                    } else {
                        AdjustSetting(it, 1);
                    }
                    val = MobileSettings::Get(it.setting);
                    idx = val - it.minVal;
                    if (idx < 0) idx = 0;
                    if (idx >= it.optionCount) idx = it.optionCount - 1;
                    optTxt = it.options[idx];
                }

                DrawChevronLeft(ldl, ImVec2(ctrlX + 8.0f * uiScale, midY - 2.0f * uiScale), 5.5f * uiScale, subCol);
                DrawChevronRight(ldl, ImVec2(ctrlX + ctrlW - 8.0f * uiScale, midY - 2.0f * uiScale), 5.5f * uiScale, subCol);

                ImVec2 osz = SampShapedText::CalcSize(font, subSz * 0.96f, optTxt, 0.0f, sel);
                SampShapedText::Draw(ldl, font, subSz * 0.96f,
                                     ImVec2(ctrlX + (ctrlW - osz.x) * 0.5f, midY - osz.y * 0.5f - 3.0f * uiScale),
                                     lblCol, optTxt, 0.0f, sel);

                float dashW = 14.0f * uiScale;
                float dashGap = 4.0f * uiScale;
                float totalDashW = it.optionCount * dashW + (it.optionCount - 1) * dashGap;
                float dx = ctrlX + (ctrlW - totalDashW) * 0.5f;
                float dy = rMax.y - 8.5f * uiScale;
                for (int d = 0; d < it.optionCount; ++d) {
                    ImU32 dcol = (d == idx) ? colBlueBright
                                            : (sel ? IM_COL32(180, 190, 204, (int)(255 * a))
                                                   : IM_COL32(72, 82, 98, (int)(200 * a)));
                    ldl->AddRectFilled(ImVec2(dx, dy), ImVec2(dx + dashW, dy + 2.5f * uiScale), dcol, 1.0f);
                    dx += dashW + dashGap;
                }
            } else if (it.kind == SettingKind::Keybind) {
                bool waitingThis = (g_rebindActive && g_rebindItemIdx == i);
                char keyTxt[64] = {};
                if (waitingThis) {
                    snprintf(keyTxt, sizeof(keyTxt), "ចុចប៊ូតុង...");
                } else {
                    GetKeybindLabel(it.hidMapping, it.hidNegate, keyTxt, sizeof(keyTxt));
                }
                ImVec2 ksz = waitingThis ? SampShapedText::CalcSize(font, subSz * 0.92f, keyTxt, 0.0f, true)
                                         : font->CalcTextSizeA(subSz * 0.95f, FLT_MAX, 0.0f, keyTxt);
                float pillW = ksz.x + 28.0f * uiScale;
                if (pillW < 76.0f * uiScale) pillW = 76.0f * uiScale;
                float pillH = 30.0f * uiScale;
                ImVec2 kpMin(rMax.x - 16.0f * uiScale - pillW, midY - pillH * 0.5f);
                ImVec2 kpMax(rMax.x - 16.0f * uiScale, midY + pillH * 0.5f);

                ImU32 kpBg = waitingThis ? colBlueBright
                                         : (sel ? IM_COL32(226, 232, 240, (int)(255 * a))
                                                : IM_COL32(24, 31, 44, (int)(235 * a)));
                ImU32 kpBd = waitingThis ? IM_COL32(147, 197, 253, (int)(255 * a))
                                         : (sel ? IM_COL32(148, 163, 184, (int)(200 * a))
                                                : IM_COL32(255, 255, 255, (int)(45 * a)));
                ImU32 kpFg = waitingThis ? colTextWhite : (sel ? colTextDark : colTextWhite);
                ldl->AddRectFilled(kpMin, kpMax, kpBg, 5.0f);
                ldl->AddRect(kpMin, kpMax, kpBd, 5.0f, 0, 1.2f);
                if (waitingThis) {
                    SampShapedText::Draw(ldl, font, subSz * 0.92f,
                                         ImVec2(kpMin.x + (pillW - ksz.x) * 0.5f, kpMin.y + (pillH - ksz.y) * 0.5f),
                                         kpFg, keyTxt, 0.0f, true);
                } else {
                    ldl->AddText(font, subSz * 0.95f,
                                 ImVec2(kpMin.x + (pillW - ksz.x) * 0.5f, kpMin.y + (pillH - ksz.y) * 0.5f),
                                 kpFg, keyTxt);
                }
                if (clicked && !g_rebindActive) {
                    g_rebindActive = true;
                    g_rebindItemIdx = i;
                    g_rebindArmFrames = 2;
                }
            } else if (it.kind == SettingKind::ActionReset) {
                DrawChevronRight(ldl, ImVec2(rMax.x - 20.0f * uiScale, midY), 6.5f * uiScale, subCol);
                if (clicked) {
                    ResetTabDefaults(g_settingsTab);
                }
            } else if (it.kind == SettingKind::ActionResetKeybinds) {
                DrawChevronRight(ldl, ImVec2(rMax.x - 20.0f * uiScale, midY), 6.5f * uiScale, subCol);
                if (clicked) {
                    ResetAllKeybinds();
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                }
            } else if (it.kind == SettingKind::ActionEditControls) {
                DrawChevronRight(ldl, ImVec2(rMax.x - 20.0f * uiScale, midY), 6.5f * uiScale, subCol);
                if (clicked) {
                    Close();
                    gMobileMenu.InitForAdjustableHUD();
                }
            }

            ImGui::Dummy(ImVec2(1.0f, 6.0f * uiScale));
        }

        ImGui::EndChild();
        ImGui::PopStyleColor(4);

        // --- Right Column: Contextual Info & GPU Load Card ---
        const SettingItem &selItem = items[g_settingSel];
        float cardH = (selItem.gpuLoad > 0) ? (300.0f * uiScale) : (220.0f * uiScale);
        if (cardH > bodyH) cardH = bodyH;
        ImVec2 cMin(rightX, bodyY + 14.0f * uiScale);
        ImVec2 cMax(rightX + rightW, cMin.y + cardH);

        dl->AddRectFilled(cMin, cMax, colCardDark, 6.0f);
        dl->AddRect(cMin, cMax, colBorderSubtle, 6.0f, 0, 1.0f);

        dl->AddRectFilled(ImVec2(cMin.x + 22.0f * uiScale, cMin.y),
                          ImVec2(cMin.x + 76.0f * uiScale, cMin.y + 3.0f), colBlue, 1.5f);

        DrawTabWatermark(dl, g_settingsTab,
                         ImVec2(cMax.x - 42.0f * uiScale, cMin.y + 44.0f * uiScale),
                         22.0f * uiScale, IM_COL32(255, 255, 255, (int)(22 * a)));

        float ix = cMin.x + 22.0f * uiScale;
        float iy = cMin.y + 22.0f * uiScale;
        ImVec2 catSz = SampShapedText::CalcSize(font, secSz, kTabNames[g_settingsTab], 0.0f, true);
        SampShapedText::Draw(dl, font, secSz, ImVec2(ix, iy), colBlue, kTabNames[g_settingsTab], 0.0f, true);
        iy += catSz.y + 8.0f * uiScale;

        ImVec2 hdrSz = SampShapedText::CalcSize(font, itemTitleSz * 1.15f, selItem.label, rightW - 88.0f * uiScale, true);
        SampShapedText::Draw(dl, font, itemTitleSz * 1.15f, ImVec2(ix, iy), colTextWhite,
                             selItem.label, rightW - 88.0f * uiScale, true);
        iy += hdrSz.y + 10.0f * uiScale;

        if (g_rebindActive && g_rebindItemIdx == g_settingSel) {
            SampShapedText::Draw(dl, font, subSz, ImVec2(ix, iy), colBlue,
                                 "ចុចប៊ូតុងក្តារចុច ឬប៊ូតុងកណ្ដុរណាមួយដើម្បីកំណត់ថ្មី។\nចុច ESC ដើម្បីបោះបង់។",
                                 rightW - 44.0f * uiScale, false);
        } else if (selItem.desc) {
            SampShapedText::Draw(dl, font, subSz, ImVec2(ix, iy), colTextMuted,
                                 selItem.desc, rightW - 44.0f * uiScale, false);
        }

        if (selItem.gpuLoad > 0) {
            float meterY = cMax.y - 72.0f * uiScale;
            dl->AddLine(ImVec2(ix, meterY - 12.0f * uiScale), ImVec2(cMax.x - 22.0f * uiScale, meterY - 12.0f * uiScale),
                        IM_COL32(255, 255, 255, (int)(22 * a)), 1.0f);
            SampShapedText::Draw(dl, font, secSz, ImVec2(ix, meterY), colTextMuted, "ការប្រើប្រាស់ម៉ាស៊ីន");

            const char *loadLbl = (selItem.gpuLoad >= 3) ? "ខ្ពស់" : ((selItem.gpuLoad == 2) ? "មធ្យម" : "ទាប");
            ImU32 loadCol = (selItem.gpuLoad >= 3) ? IM_COL32(245, 158, 11, (int)(255 * a))
                                                   : ((selItem.gpuLoad == 2) ? colBlue
                                                                             : IM_COL32(34, 197, 94, (int)(255 * a)));
            ImVec2 llsz = SampShapedText::CalcSize(font, secSz, loadLbl, 0.0f, true);
            SampShapedText::Draw(dl, font, secSz, ImVec2(cMax.x - 22.0f * uiScale - llsz.x, meterY),
                                 loadCol, loadLbl, 0.0f, true);

            float barY = meterY + llsz.y + 8.0f * uiScale;
            float totalW = rightW - 44.0f * uiScale;
            float gap = 6.0f * uiScale;
            float bw = (totalW - gap * 2.0f) / 3.0f;
            for (int b = 0; b < 3; ++b) {
                ImU32 bcol = (b < selItem.gpuLoad) ? loadCol : IM_COL32(48, 56, 70, (int)(180 * a));
                dl->AddRectFilled(ImVec2(ix + b * (bw + gap), barY),
                                  ImVec2(ix + b * (bw + gap) + bw, barY + 6.0f * uiScale), bcol, 2.0f);
            }
        }

        // --- Bottom Bar: Key Hints (left) + Classic Menu Fallback (right) ---
        float botY = screenH - padY - 28.0f;
#if !defined(__ANDROID__) && !defined(__APPLE__)
        float hx = padX;
        hx += DrawArrowKeycap(dl, ImVec2(hx, botY), 0, a) + 4.0f;
        hx += DrawArrowKeycap(dl, ImVec2(hx, botY), 1, a) + 7.0f;
        ImVec2 l1 = SampShapedText::CalcSize(font, subSz * 0.92f, "ជ្រើសរើស");
        SampShapedText::Draw(dl, font, subSz * 0.92f, ImVec2(hx, botY + (26.0f - l1.y) * 0.5f), colTextMuted, "ជ្រើសរើស");
        hx += l1.x + 18.0f;

        hx += DrawArrowKeycap(dl, ImVec2(hx, botY), 2, a) + 4.0f;
        hx += DrawArrowKeycap(dl, ImVec2(hx, botY), 3, a) + 7.0f;
        ImVec2 l2 = SampShapedText::CalcSize(font, subSz * 0.92f, "កែសម្រួល");
        SampShapedText::Draw(dl, font, subSz * 0.92f, ImVec2(hx, botY + (26.0f - l2.y) * 0.5f), colTextMuted, "កែសម្រួល");
        hx += l2.x + 18.0f;

        hx += DrawKeycap(dl, font, subSz * 0.85f, ImVec2(hx, botY), "Q", a) + 4.0f;
        hx += DrawKeycap(dl, font, subSz * 0.85f, ImVec2(hx, botY), "E", a) + 7.0f;
        ImVec2 l3 = SampShapedText::CalcSize(font, subSz * 0.92f, "ប្ដូរផ្ទាំង");
        SampShapedText::Draw(dl, font, subSz * 0.92f, ImVec2(hx, botY + (26.0f - l3.y) * 0.5f), colTextMuted, "ប្ដូរផ្ទាំង");
#endif

        const char *classicTxt = "ម៉ឺនុយកំណត់បែបដើម  >";
        ImVec2 csz = SampShapedText::CalcSize(font, subSz * 0.92f, classicTxt);
        float cbtnW = csz.x + 24.0f * uiScale;
        float cbtnH = 32.0f * uiScale;
        ImVec2 cbMin(screenW - padX - cbtnW, botY - 3.0f);
        ImVec2 cbMax(cbMin.x + cbtnW, cbMin.y + cbtnH);
        ImGui::SetCursorScreenPos(cbMin);
        bool cClick = ImGui::InvisibleButton("##ClassicMenuBtn", ImVec2(cbtnW, cbtnH));
        bool cHov = ImGui::IsItemHovered();
        dl->AddRectFilled(cbMin, cbMax, cHov ? colCardHover : colCardDark, 5.0f);
        dl->AddRect(cbMin, cbMax, cHov ? colBorderHover : colBorderSubtle, 5.0f, 0, 1.0f);
        SampShapedText::Draw(dl, font, subSz * 0.92f,
                             ImVec2(cbMin.x + 12.0f * uiScale, cbMin.y + (cbtnH - csz.y) * 0.5f),
                             cHov ? colTextWhite : colTextMuted, classicTxt);
        if (cClick) {
            Close();
            gMobileMenu.InitForClassicPause();
        }
    } else if (g_page == Page::ConfirmQuit) {
        // --- Centered Quit Confirmation Modal ---
        float mw = 440.0f * uiScale;
        if (mw > screenW - 40.0f) mw = screenW - 40.0f;
        float mh = 205.0f * uiScale;
        ImVec2 mMin((screenW - mw) * 0.5f, (screenH - mh) * 0.5f);
        ImVec2 mMax(mMin.x + mw, mMin.y + mh);

        dl->AddRectFilled(mMin, mMax, IM_COL32(14, 18, 26, (int)(242 * a)), 8.0f);
        dl->AddRect(mMin, mMax, colBorderSubtle, 8.0f, 0, 1.0f);
        dl->AddRectFilled(ImVec2(mMin.x + 24.0f * uiScale, mMin.y),
                          ImVec2(mMin.x + 88.0f * uiScale, mMin.y + 3.0f), colBlue, 1.5f);

        SampShapedText::Draw(dl, font, itemTitleSz * 1.25f, ImVec2(mMin.x + 24.0f * uiScale, mMin.y + 24.0f * uiScale),
                             colTextWhite, "ចាកចេញពីហ្គេម", 0.0f, true);
        SampShapedText::Draw(dl, font, subSz, ImVec2(mMin.x + 24.0f * uiScale, mMin.y + 70.0f * uiScale),
                             colTextMuted, "តើអ្នកពិតជាចង់ចាកចេញពី Real Life Roleplay មែនទេ?",
                             mw - 48.0f * uiScale, false);

        float btnW = (mw - 60.0f * uiScale) * 0.5f;
        float btnH = 44.0f * uiScale;
        float btnY = mMax.y - btnH - 22.0f * uiScale;

        const char *btnLabels[2] = { "ចាកចេញ", "បោះបង់" };
        for (int b = 0; b < 2; ++b) {
            ImVec2 bMin(mMin.x + 24.0f * uiScale + b * (btnW + 12.0f * uiScale), btnY);
            ImVec2 bMax(bMin.x + btnW, bMin.y + btnH);
            ImGui::SetCursorScreenPos(bMin);
            char bid[24];
            snprintf(bid, sizeof(bid), "##QuitBtn%d", b);
            bool bClick = ImGui::InvisibleButton(bid, ImVec2(btnW, btnH));
            bool bHov = ImGui::IsItemHovered();
            if (bHov && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) {
                g_quitSel = b;
            }
            bool sel = (g_quitSel == b);
            dl->AddRectFilled(bMin, bMax, sel ? colCardActive : (bHov ? colCardHover : colCardDark), 6.0f);
            dl->AddRect(bMin, bMax, sel ? colCardActive : (bHov ? colBorderHover : colBorderSubtle), 6.0f, 0, 1.0f);
            ImVec2 bsz = SampShapedText::CalcSize(font, itemTitleSz * 0.92f, btnLabels[b], 0.0f, sel);
            SampShapedText::Draw(dl, font, itemTitleSz * 0.92f,
                                 ImVec2(bMin.x + (btnW - bsz.x) * 0.5f, bMin.y + (btnH - bsz.y) * 0.5f),
                                 sel ? colTextDark : colTextWhite, btnLabels[b], 0.0f, sel);
            if (bClick) {
                if (b == 0) RsGlobal.quit = true;
                else g_page = Page::Main;
            }
        }
    }

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

} // namespace SampPauseMenu
