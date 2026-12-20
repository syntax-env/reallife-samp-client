#include "HIDJoystick.h"
#include "TouchInterface.h"
#include "../Control/cheat.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/color.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"

OSPointerState LIB_GamepadState(int gamepad, int gamepadButton);
float OS_GamepadAxis(unsigned int padId, unsigned int axisId);
int OS_GetDeviceInfo(int index);

bool CHIDJoystick::m_bInstanceEverCreated;

CHIDJoystick::CHIDJoystick(const char *pszTextureName)
{
    m_bInstanceEverCreated = true;

    if (pszTextureName)
    {
        TextureDatabaseRuntime *pMobileDB = CTouchInterface::LoadTextureDB();
        m_Sprite.SetTexture((char *)pszTextureName);
        CTouchInterface::UnloadTextureDB(pMobileDB);
    }

    m_bContextButtonActive = false;
}

void CHIDJoystick::InternalDrawHelpIcon(const char *pszCharacters, HIDMapping Mapping, float fX, float fY,
                                        float fHeight, int nAlpha, bool bNegated)
{
    if (m_Sprite.mpTexture)
    {
        CRect RectUVs = FindUVsFromMapping(pszCharacters, Mapping, bNegated);

        m_Sprite.Draw(CRect(fX, fY, fX + fHeight, fY + fHeight), CRGBA(192, 192, 192, nAlpha), RectUVs.left,
                      RectUVs.bottom, RectUVs.right, RectUVs.bottom, RectUVs.left, RectUVs.top, RectUVs.right,
                      RectUVs.top);
    }
}

CSprite2d *CHIDJoystick::InternalGetHelpSprite(const char *pszCharacters, HIDMapping Mapping, CVector2D *pvecUVLeftTop,
                                               CVector2D *pvecUVRightBottom)
{
    CRect RectUVs = FindUVsFromMapping(pszCharacters, Mapping, false);

    if (pvecUVLeftTop)
        *pvecUVLeftTop = CVector2D(RectUVs.left, RectUVs.bottom);

    if (pvecUVRightBottom)
        *pvecUVRightBottom = CVector2D(RectUVs.right, RectUVs.top);

    return &m_Sprite;
}

bool CHIDJoystick::InternalImplements(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
            return true;
    }

    return false;
}

bool CHIDJoystick::InternalReplaces(HIDMapping Mapping)
{
    if (!CCheat::m_bShowMappings)
    {
        switch (Mapping)
        {
        case HID_MAPPING_RADIO_PREV_STATION:
        case HID_MAPPING_RADIO_NEXT_STATION:
        case HID_MAPPING_VITAL_STATS:
        case HID_MAPPING_NEXT_WEAPON:
        case HID_MAPPING_RADAR:
        case HID_MAPPING_MISSION_START_AND_CANCEL:
        case HID_MAPPING_WEAPON_ZOOM_IN:
        case HID_MAPPING_WEAPON_ZOOM_OUT:
        case HID_MAPPING_MAGNET:
        case HID_MAPPING_SKIP_CUTSCENE:
        case HID_MAPPING_GANG_RECRUIT:
        case HID_MAPPING_GANG_IGNORE:
        case HID_MAPPING_GANG_FOLLOW:
        case HID_MAPPING_GANG_HOLD_POSITION:
        case HID_MAPPING_DROP_CRANE:
        case HID_MAPPING_ACCEPT:
        case HID_MAPPING_CANCEL:
        case HID_MAPPING_GRAB:
        case HID_MAPPING_STINGER:
        case HID_MAPPING_MENU_LEFT:
        case HID_MAPPING_MENU_RIGHT:
        case HID_MAPPING_MENU_ACCEPT:
        case HID_MAPPING_MENU_BACK:
        case HID_MAPPING_GYM_ACTION:
        case HID_MAPPING_GYM_EASIER_LEVEL:
        case HID_MAPPING_GYM_HARDER_LEVEL:
        case HID_MAPPING_BLACK_JACK_SPLIT:
        case HID_MAPPING_BLACK_JACK_DOUBLE:
        case HID_MAPPING_BLACK_JACK_HIT:
        case HID_MAPPING_BLACK_JACK_STAND:
        case HID_MAPPING_PLACE_BET:
        case HID_MAPPING_REMOVE_BET:
        case HID_MAPPING_HELICOPTER_MAGNET_UP:
        case HID_MAPPING_HELICOPTER_MAGNET_DOWN:
            break;
        default:
            return InternalImplements(Mapping);
        }
    }

    return false;
}

void CHIDJoystick::InternalCacheAnalogValues(unsigned int gamepadIndex)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        // IDs below 16 are digital buttons, the rest analog axes (OSX360_AXIS_X1 on).
        if (m_Mappings[i].nButtonID < 16)
        {
            OSPointerState state = LIB_GamepadState(gamepadIndex, m_Mappings[i].nButtonID);

            if (state == OSPS_ButtonReleased)
                m_Mappings[i].fLastReleaseTime = OS_TimeAccurate();
        }

        if (m_Mappings[i].nButtonID >= 16)
        {
            m_Mappings[i].bAnalogPressedThisFrame = false;
            m_Mappings[i].bAnalogReleasedThisFrame = false;

            if (m_Mappings[i].fLastAnalogValue > 0.5f && OS_GamepadAxis(gamepadIndex, m_Mappings[i].nButtonID) < 0.5f)
            {
                m_Mappings[i].fLastReleaseTime = OS_TimeAccurate();
                m_Mappings[i].bAnalogReleasedThisFrame = true;
            }

            if (m_Mappings[i].fLastAnalogValue < 0.5f && OS_GamepadAxis(gamepadIndex, m_Mappings[i].nButtonID) > 0.5f)
                m_Mappings[i].bAnalogPressedThisFrame = true;

            m_Mappings[i].fLastAnalogValue = OS_GamepadAxis(gamepadIndex, m_Mappings[i].nButtonID);
        }
    }
}

bool CHIDJoystick::InternalIsDoubleTapped(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID < 16)
            {
                OSPointerState state = LIB_GamepadState(GetInstanceIndex(), m_Mappings[i].nButtonID);

                if (state == OSPS_ButtonReleased && OS_TimeAccurate() - m_Mappings[i].fLastReleaseTime < 0.33f)
                    return true;
            }

            if (m_Mappings[i].nButtonID >= 16)
            {
                if (m_Mappings[i].fLastAnalogValue > 0.5f &&
                    OS_GamepadAxis(GetInstanceIndex(), m_Mappings[i].nButtonID) < 0.5f &&
                    OS_TimeAccurate() - m_Mappings[i].fLastReleaseTime < 0.33f)
                    return true;
            }
        }
    }

    return false;
}

bool CHIDJoystick::InternalIsJustPressed(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID < 16)
            {
                OSPointerState state = LIB_GamepadState(GetInstanceIndex(), m_Mappings[i].nButtonID);
                if (state == OSPS_ButtonPressed)
                    return true;
            }
            else
            {
                return m_Mappings[i].bAnalogPressedThisFrame;
            }
        }
    }

    return false;
}

bool CHIDJoystick::InternalIsPressed(HIDMapping Mapping, float *pfValueOut)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID < 16)
            {
                OSPointerState state = LIB_GamepadState(GetInstanceIndex(), m_Mappings[i].nButtonID);

                if (pfValueOut)
                    *pfValueOut = (state == OSPS_ButtonPressed || state == OSPS_ButtonDown) ? 1.0f : 0.0f;

                if (state == OSPS_ButtonPressed || state == OSPS_ButtonDown)
                    return true;
            }
            else
            {
                if (pfValueOut)
                    *pfValueOut = OS_GamepadAxis(GetInstanceIndex(), m_Mappings[i].nButtonID);

                return CMaths::Abs(OS_GamepadAxis(GetInstanceIndex(), m_Mappings[i].nButtonID)) > 0.1f;
            }
        }
    }

    // Without a touch screen (device info 1), F1 on a keyboard stands in for the pad's Start button.
    if (!OS_GetDeviceInfo(1) && GetButtonID(Mapping) == OSX360_START)
    {
        if (LIB_KeyboardIsDown(KK_F1))
        {
            m_bContextButtonActive = true;
            return true;
        }
    }

    return false;
}

bool CHIDJoystick::InternalIsReleased(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID < 16)
            {
                OSPointerState state = LIB_GamepadState(GetInstanceIndex(), m_Mappings[i].nButtonID);
                if (state == OSPS_ButtonReleased)
                    return true;
            }
            else
            {
                return m_Mappings[i].bAnalogReleasedThisFrame;
            }
        }
    }

    if (!OS_GetDeviceInfo(1) && GetButtonID(Mapping) == OSX360_START)
    {
        if (!LIB_KeyboardIsDown(KK_F1) && m_bContextButtonActive)
        {
            m_bContextButtonActive = false;
            return true;
        }
    }

    return false;
}

void CHIDJoystick::InternalUpdate()
{
}

bool CHIDJoystick::InternalIsReleasedNegative(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID >= 16)
                return m_Mappings[i].fLastAnalogValue < -0.5f &&
                       CMaths::Abs(OS_GamepadAxis(GetInstanceIndex(), m_Mappings[i].nButtonID)) < 0.5f;
        }
    }

    return false;
}

bool CHIDJoystick::InternalIsReleasedPositive(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID >= 16)
                return m_Mappings[i].fLastAnalogValue > 0.5f &&
                       CMaths::Abs(OS_GamepadAxis(GetInstanceIndex(), m_Mappings[i].nButtonID)) < 0.5f;
        }
    }

    return false;
}

bool CHIDJoystick::InternalIsPressedPositive(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID > 15)
                return m_Mappings[i].fLastAnalogValue > 0.5f;
        }
    }

    return false;
}

bool CHIDJoystick::InternalIsPressedNegative(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].nButtonID > 15)
                return m_Mappings[i].fLastAnalogValue < -0.5f;
        }
    }

    return false;
}

void CHIDJoystick::AddMapping(int button, HIDMapping Mapping)
{
    JoystickButtonMapping mapping = {button, Mapping, false, false, 0.0f, 0.0f};
    m_Mappings.Add(mapping);
}

int CHIDJoystick::GetButtonID(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
            return m_Mappings[i].nButtonID;
    }

    return -1;
}

bool CHIDJoystick::MappingHasButtonID(int nButtonID)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].nButtonID == nButtonID)
            return true;
    }

    return false;
}

bool CHIDJoystick::InternalMappingIsAnalog(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping && m_Mappings[i].nButtonID > 15)
            return true;
    }

    return false;
}
