#include "HIDKeyboard.h"
#include "Frontend.h"
#include "TouchInterface.h"
#include "../Control/cheat.h"
#include "../Core/FileLoader.h"
#include "../Core/fileMgr.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../../OSWrapper/OS_BASE/LIB/LIBInput.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"
#include <stdio.h>
#include <string.h>

OSArray<KeyPair> CHIDKeyboard::m_KeyPairs;

CHIDKeyboard::CHIDKeyboard(const char *pszTexture)
{
    m_nNumTextQueued = 0;
    m_KeyPairs.Clear();
    m_KeyPairs.Add(KeyPair(KK_ESCAPE, "KEY_ESC"));
    m_KeyPairs.Add(KeyPair(KK_F1, "KEY_F1"));
    m_KeyPairs.Add(KeyPair(KK_F2, "KEY_F2"));
    m_KeyPairs.Add(KeyPair(KK_F3, "KEY_F3"));
    m_KeyPairs.Add(KeyPair(KK_F4, "KEY_F4"));
    m_KeyPairs.Add(KeyPair(KK_F5, "KEY_F5"));
    m_KeyPairs.Add(KeyPair(KK_F6, "KEY_F6"));
    m_KeyPairs.Add(KeyPair(KK_F7, "KEY_F7"));
    m_KeyPairs.Add(KeyPair(KK_F8, "KEY_F8"));
    m_KeyPairs.Add(KeyPair(KK_F9, "KEY_F9"));
    m_KeyPairs.Add(KeyPair(KK_F10, "KEY_F10"));
    m_KeyPairs.Add(KeyPair(KK_F11, "KEY_F11"));
    m_KeyPairs.Add(KeyPair(KK_F12, "KEY_F12"));
    m_KeyPairs.Add(KeyPair(KK_TILDE, "KEY_TLD"));
    m_KeyPairs.Add(KeyPair(KK_0, "KEY_0"));
    m_KeyPairs.Add(KeyPair(KK_1, "KEY_1"));
    m_KeyPairs.Add(KeyPair(KK_2, "KEY_2"));
    m_KeyPairs.Add(KeyPair(KK_3, "KEY_3"));
    m_KeyPairs.Add(KeyPair(KK_4, "KEY_4"));
    m_KeyPairs.Add(KeyPair(KK_5, "KEY_5"));
    m_KeyPairs.Add(KeyPair(KK_6, "KEY_6"));
    m_KeyPairs.Add(KeyPair(KK_7, "KEY_7"));
    m_KeyPairs.Add(KeyPair(KK_8, "KEY_8"));
    m_KeyPairs.Add(KeyPair(KK_9, "KEY_9"));
    m_KeyPairs.Add(KeyPair(KK_MINUS, "KEY_MNS"));
    m_KeyPairs.Add(KeyPair(KK_EQUALS, "KEY_EQS"));
    m_KeyPairs.Add(KeyPair(KK_BACKSPACE, "KEY_BSP"));
    m_KeyPairs.Add(KeyPair(KK_TAB, "KEY_TAB"));
    m_KeyPairs.Add(KeyPair(KK_Q, "KEY_Q"));
    m_KeyPairs.Add(KeyPair(KK_W, "KEY_W"));
    m_KeyPairs.Add(KeyPair(KK_E, "KEY_E"));
    m_KeyPairs.Add(KeyPair(KK_R, "KEY_R"));
    m_KeyPairs.Add(KeyPair(KK_T, "KEY_T"));
    m_KeyPairs.Add(KeyPair(KK_Y, "KEY_Y"));
    m_KeyPairs.Add(KeyPair(KK_U, "KEY_U"));
    m_KeyPairs.Add(KeyPair(KK_I, "KEY_I"));
    m_KeyPairs.Add(KeyPair(KK_O, "KEY_O"));
    m_KeyPairs.Add(KeyPair(KK_P, "KEY_P"));
    m_KeyPairs.Add(KeyPair(KK_LEFTBRACKET, "KEY_LBK"));
    m_KeyPairs.Add(KeyPair(KK_RIGHTBRACKET, "KEY_RBK"));
    m_KeyPairs.Add(KeyPair(KK_BACKSLASH, "KEY_BSH"));
    m_KeyPairs.Add(KeyPair(KK_CAPSLOCK, "KEY_CPL"));
    m_KeyPairs.Add(KeyPair(KK_A, "KEY_A"));
    m_KeyPairs.Add(KeyPair(KK_S, "KEY_S"));
    m_KeyPairs.Add(KeyPair(KK_D, "KEY_D"));
    m_KeyPairs.Add(KeyPair(KK_F, "KEY_F"));
    m_KeyPairs.Add(KeyPair(KK_G, "KEY_G"));
    m_KeyPairs.Add(KeyPair(KK_H, "KEY_H"));
    m_KeyPairs.Add(KeyPair(KK_J, "KEY_J"));
    m_KeyPairs.Add(KeyPair(KK_K, "KEY_K"));
    m_KeyPairs.Add(KeyPair(KK_L, "KEY_L"));
    m_KeyPairs.Add(KeyPair(KK_SEMICOLON, "KEY_SEM"));
    m_KeyPairs.Add(KeyPair(KK_APOSTROPHE, "KEY_APO"));
    m_KeyPairs.Add(KeyPair(KK_ENTER, "KEY_ETR"));
    m_KeyPairs.Add(KeyPair(KK_LEFTSHIFT, "KEY_LSH"));
    m_KeyPairs.Add(KeyPair(KK_Z, "KEY_Z"));
    m_KeyPairs.Add(KeyPair(KK_X, "KEY_X"));
    m_KeyPairs.Add(KeyPair(KK_C, "KEY_C"));
    m_KeyPairs.Add(KeyPair(KK_V, "KEY_V"));
    m_KeyPairs.Add(KeyPair(KK_B, "KEY_B"));
    m_KeyPairs.Add(KeyPair(KK_N, "KEY_N"));
    m_KeyPairs.Add(KeyPair(KK_M, "KEY_M"));
    m_KeyPairs.Add(KeyPair(KK_COMMA, "KEY_CMA"));
    m_KeyPairs.Add(KeyPair(KK_PERIOD, "KEY_PER"));
    m_KeyPairs.Add(KeyPair(KK_FORWARDSLASH, "KEY_FSL"));
    m_KeyPairs.Add(KeyPair(KK_RIGHTSHIFT, "KEY_RSH"));
    m_KeyPairs.Add(KeyPair(KK_LEFTCONTROL, "KEY_LCT"));
    m_KeyPairs.Add(KeyPair(KK_LEFTALT, "KEY_LAL"));
    m_KeyPairs.Add(KeyPair(KK_SPACE, "KEY_SPC"));
    m_KeyPairs.Add(KeyPair(KK_RIGHTALT, "KEY_RAL"));
    m_KeyPairs.Add(KeyPair(KK_RIGHTCONTROL, "KEY_RCT"));
    m_KeyPairs.Add(KeyPair(KK_PRINTSCREEN, "KEY_PSC"));
    m_KeyPairs.Add(KeyPair(KK_PAUSE, "KEY_PAU"));
    m_KeyPairs.Add(KeyPair(KK_INSERT, "KEY_INS"));
    m_KeyPairs.Add(KeyPair(KK_DELETE, "KEY_DEL"));
    m_KeyPairs.Add(KeyPair(KK_HOME, "KEY_HOM"));
    m_KeyPairs.Add(KeyPair(KK_END, "KEY_END"));
    m_KeyPairs.Add(KeyPair(KK_PAGEUP, "KEY_PUP"));
    m_KeyPairs.Add(KeyPair(KK_PAGEDOWN, "KEY_PDN"));
    m_KeyPairs.Add(KeyPair(KK_ARROWUP, "KEY_ARU"));
    m_KeyPairs.Add(KeyPair(KK_ARROWDOWN, "KEY_ARD"));
    m_KeyPairs.Add(KeyPair(KK_ARROWLEFT, "KEY_ARL"));
    m_KeyPairs.Add(KeyPair(KK_ARROWRIGHT, "KEY_ARR"));
    m_KeyPairs.Add(KeyPair(KK_NPDIVIDE, "KEY_DIV"));
    m_KeyPairs.Add(KeyPair(KK_NPMULTIPLY, "KEY_MUL"));
    m_KeyPairs.Add(KeyPair(KK_NPMINUS, "KEY_MIN"));
    m_KeyPairs.Add(KeyPair(KK_NP7, "KEY_NM7"));
    m_KeyPairs.Add(KeyPair(KK_NP8, "KEY_NM8"));
    m_KeyPairs.Add(KeyPair(KK_NP9, "KEY_NM9"));
    m_KeyPairs.Add(KeyPair(KK_PLUS, "KEY_PLS"));
    m_KeyPairs.Add(KeyPair(KK_NP4, "KEY_NM4"));
    m_KeyPairs.Add(KeyPair(KK_NP5, "KEY_NM5"));
    m_KeyPairs.Add(KeyPair(KK_NP6, "KEY_NM6"));
    m_KeyPairs.Add(KeyPair(KK_NP1, "KEY_NM1"));
    m_KeyPairs.Add(KeyPair(KK_NP2, "KEY_NM2"));
    m_KeyPairs.Add(KeyPair(KK_NP3, "KEY_NM3"));
    m_KeyPairs.Add(KeyPair(KK_NP0, "KEY_NM0"));
    m_KeyPairs.Add(KeyPair(KK_NPPERIOD, "KEY_NPR"));

    if (pszTexture)
    {
        TextureDatabaseRuntime *pMobileDB = CTouchInterface::LoadTextureDB();
        m_Sprite.SetTexture((char *)pszTexture);
        CTouchInterface::UnloadTextureDB(pMobileDB);
    }
}

void CHIDKeyboard::InternalDrawHelpIcon(const char *pszCharacters, HIDMapping Mapping, float fX, float fY,
                                        float fHeight, int nAlpha, bool bNegated)
{
    if (m_Sprite.mpTexture)
    {
        CRect RectUVs = FindUVsFromMapping(pszCharacters, Mapping, bNegated);
        float fNewHeight = fHeight * 0.8f;
        float fDiff = (fHeight - fNewHeight) * 0.5f;
        CRGBA color(192, 192, 192, nAlpha);
        m_Sprite.Draw(CRect(fX + fDiff, fY + fDiff, fX + fHeight - fDiff, fY + fHeight - fDiff), color, RectUVs.left,
                      RectUVs.bottom, RectUVs.right, RectUVs.bottom, RectUVs.left, RectUVs.top, RectUVs.right,
                      RectUVs.top);
        if (RectUVs.left == 0.0f && RectUVs.bottom == 0.0f)
            QueueTextRender(Mapping, fX + fDiff, fY + fDiff, fNewHeight, nAlpha, bNegated);
    }
}

void CHIDKeyboard::QueueTextRender(HIDMapping Mapping, float fX, float fY, float fHeight, int nAlpha, bool bNegated)
{
    if (m_nNumTextQueued < 100)
    {
        m_QueuedText[m_nNumTextQueued] = QueuedText(Mapping, fX, fY, fHeight, nAlpha, bNegated);
        m_nNumTextQueued++;
    }
}

void CHIDKeyboard::InternalFlushQueuedText()
{
    for (int ndx = 0; ndx < m_nNumTextQueued; ndx++)
    {
        CFont::SetBackground(false, false);
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetCentreSize(SCALE_HUD_X(DEFAULT_HUD_WIDTH));
        CFont::SetProportional(true);
        CFont::SetEdge(1);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetColor(CRGBA(255, 255, 255, m_QueuedText[ndx].m_nAlpha));
        CFont::SetDropColor(CRGBA(0, 0, 0, m_QueuedText[ndx].m_nAlpha));

        for (int i = 0; i < m_Mappings.n(); i++)
        {
            if (m_Mappings[i].mapping == m_QueuedText[ndx].m_Mapping &&
                m_Mappings[i].bNegate == m_QueuedText[ndx].m_bNegated)
            {
                if (m_Mappings[i].key < KK_MAX)
                {
                    GxtChar *pGxtChar = GetMappingString(m_Mappings[i].key);
                    float fTextScale = m_QueuedText[ndx].m_fHeight * 0.045f;
                    CFont::SetScale(fTextScale);
                    float fLength = CFont::GetStringWidth(pGxtChar, true, false);
                    float fWidthLimit = m_QueuedText[ndx].m_fHeight * 0.9f;
                    if (fLength > fWidthLimit)
                        CFont::SetScale(fTextScale * (fWidthLimit / fLength));
                    CFont::PrintString(m_QueuedText[ndx].m_fX + m_QueuedText[ndx].m_fHeight * 0.5f,
                                       m_QueuedText[ndx].m_fY + m_QueuedText[ndx].m_fHeight * 0.5f -
                                           CFont::GetHeight(false) * 0.5f,
                                       pGxtChar);
                    CFont::SetEdge(0);
                    CFont::RenderFontBuffer();
                }
                break;
            }
        }
    }
    m_nNumTextQueued = 0;
}

void CHIDKeyboard::InternalRemoveQueuedText()
{
    m_nNumTextQueued = 0;
}

CSprite2d *CHIDKeyboard::InternalGetHelpSprite(const char *pszCharacters, HIDMapping Mapping, CVector2D *pvecUVLeftTop,
                                               CVector2D *pvecUVRightBottom)
{
    CRect RectUVs = FindUVsFromMapping(pszCharacters, Mapping, false);
    if (pvecUVLeftTop)
        *pvecUVLeftTop = CVector2D(RectUVs.left, RectUVs.bottom);
    if (pvecUVRightBottom)
        *pvecUVRightBottom = CVector2D(RectUVs.right, RectUVs.top);
    return &m_Sprite;
}

bool CHIDKeyboard::InternalImplements(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
            return true;
    }
    return false;
}

bool CHIDKeyboard::InternalReplaces(HIDMapping Mapping)
{
    if (CCheat::m_bShowMappings)
        return false;

    switch (Mapping)
    {
    case HID_MAPPING_MISSION_START_AND_CANCEL:
    case HID_MAPPING_MAGNET:
    case HID_MAPPING_SKIP_CUTSCENE:
    case HID_MAPPING_GANG_RECRUIT:
    case HID_MAPPING_GANG_IGNORE:
    case HID_MAPPING_GANG_FOLLOW:
    case HID_MAPPING_GANG_HOLD_POSITION:
    case HID_MAPPING_RHYTHM_UP:
    case HID_MAPPING_RHYTHM_DOWN:
    case HID_MAPPING_RHYTHM_LEFT:
    case HID_MAPPING_RHYTHM_RIGHT:
    case HID_MAPPING_DROP_CRANE:
    case HID_MAPPING_ACCEPT:
    case HID_MAPPING_CANCEL:
    case HID_MAPPING_GRAB:
    case HID_MAPPING_STINGER:
    case HID_MAPPING_MENU_DOWN:
    case HID_MAPPING_MENU_UP:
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
        return false;
    default:
        return InternalImplements(Mapping);
    }
}

bool CHIDKeyboard::InternalIsDoubleTapped(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            OSPointerState state;
            if (m_Mappings[i].key < KK_MAX)
                state = LIB_KeyboardState(m_Mappings[i].key);
            else if (m_Mappings[i].MouseButton == LEFT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == RIGHT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == MIDDLE_MOUSE_BUTTON)
                state = LIB_PointerGetButton(0, m_Mappings[i].MouseButton);
            else if (m_Mappings[i].MouseButton == MOUSE_WHEEL_FORWARD && LIB_PointerGetWheel(0) > 0.0f)
                state = OSPS_ButtonPressed;
            else if (m_Mappings[i].MouseButton == MOUSE_WHEEL_BACKWARD && LIB_PointerGetWheel(0) < 0.0f)
                state = OSPS_ButtonPressed;
            else
                state = OSPS_ButtonUp;

            if (state == OSPS_ButtonReleased && OS_TimeAccurate() - m_Mappings[i].fLastReleaseTime < 0.33f)
                return true;
        }
    }
    return false;
}

bool CHIDKeyboard::InternalIsJustPressed(HIDMapping Mapping)
{
#ifdef GTASA_WINDOWS
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].key < KK_MAX)
            {
                if (LIB_KeyboardState(m_Mappings[i].key) == OSPS_ButtonPressed)
                    return true;
            }
            else if (m_Mappings[i].MouseButton == LEFT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == RIGHT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == MIDDLE_MOUSE_BUTTON)
            {
                if (LIB_PointerGetButton(0, m_Mappings[i].MouseButton) == OSPS_ButtonPressed)
                    return true;
            }
            else if ((m_Mappings[i].MouseButton == MOUSE_WHEEL_FORWARD && LIB_PointerGetWheel(0) > 0.0f) ||
                     (m_Mappings[i].MouseButton == MOUSE_WHEEL_BACKWARD && LIB_PointerGetWheel(0) < 0.0f))
            {
                return true;
            }
        }
    }
    return false;
#else
    return InternalIsReleased(Mapping);
#endif
}

bool CHIDKeyboard::InternalIsPressed(HIDMapping Mapping, float *pfValueOut)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            OSPointerState state;
            if (m_Mappings[i].key < KK_MAX)
                state = LIB_KeyboardState(m_Mappings[i].key);
            else if (m_Mappings[i].MouseButton == LEFT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == RIGHT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == MIDDLE_MOUSE_BUTTON)
                state = LIB_PointerGetButton(0, m_Mappings[i].MouseButton);
            else if (m_Mappings[i].MouseButton == MOUSE_WHEEL_FORWARD && LIB_PointerGetWheel(0) > 0.0f)
                state = OSPS_ButtonPressed;
            else if (m_Mappings[i].MouseButton == MOUSE_WHEEL_BACKWARD && LIB_PointerGetWheel(0) < 0.0f)
                state = OSPS_ButtonPressed;
            else
                state = OSPS_ButtonUp;

            if (pfValueOut)
            {
                if (state == OSPS_ButtonPressed || state == OSPS_ButtonDown)
                    *pfValueOut = m_Mappings[i].bNegate ? -1.0f : 1.0f;
                else
                    *pfValueOut = 0.0f;
            }
            if (state == OSPS_ButtonPressed || state == OSPS_ButtonDown)
                return true;
        }
    }
    return false;
}

bool CHIDKeyboard::InternalIsReleased(HIDMapping Mapping)
{
#ifdef GTASA_WINDOWS
    // On PC, discrete actions (Jump, Enter Car, Crouch, Camera, Radio, Menu, etc.) must fire
    // immediately on key-down (OSPS_ButtonPressed), not on key-release like mobile touch taps.
    // Only targeting exit (releasing RMB) genuinely checks OSPS_ButtonReleased.
    OSPointerState triggerState =
        (Mapping == HID_MAPPING_ENTER_AND_EXIT_TARGETING) ? OSPS_ButtonReleased : OSPS_ButtonPressed;
#else
    OSPointerState triggerState = OSPS_ButtonReleased;
#endif
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].key < KK_MAX)
            {
                if (LIB_KeyboardState(m_Mappings[i].key) == triggerState)
                    return true;
            }
            else if (m_Mappings[i].MouseButton == LEFT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == RIGHT_MOUSE_BUTTON ||
                     m_Mappings[i].MouseButton == MIDDLE_MOUSE_BUTTON)
            {
                if (LIB_PointerGetButton(0, m_Mappings[i].MouseButton) == triggerState)
                    return true;
            }
            else if ((m_Mappings[i].MouseButton == MOUSE_WHEEL_FORWARD && LIB_PointerGetWheel(0) > 0.0f) ||
                     (m_Mappings[i].MouseButton == MOUSE_WHEEL_BACKWARD && LIB_PointerGetWheel(0) < 0.0f))
            {
                return true;
            }
        }
    }
    return false;
}

float CHIDKeyboard::InternalGetMappingWeight(HIDMapping Mapping)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping)
        {
            if (m_Mappings[i].MouseButton == MOUSE_WHEEL_FORWARD || m_Mappings[i].MouseButton == MOUSE_WHEEL_BACKWARD)
                return 0.25f;
            return 1.0f;
        }
    }
    return 1.0f;
}

void CHIDKeyboard::AddMapping(OSKeyboardKey key, HIDMapping Mapping, bool bNegate, MouseButtons MouseButton)
{
    KeyboardButtonMapping mapping;
    mapping.key = key;
    mapping.mapping = Mapping;
    mapping.bNegate = bNegate;
    mapping.MouseButton = MouseButton;
    mapping.fLastReleaseTime = 0.0f;
    m_Mappings.Add(mapping);
}

void CHIDKeyboard::ReplaceMapping(HIDMapping Mapping, OSKeyboardKey key, bool bNegate, MouseButtons MouseButton)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping && m_Mappings[i].bNegate == bNegate)
        {
            m_Mappings[i].key = key;
            m_Mappings[i].MouseButton = MouseButton;
        }
    }
}

void CHIDKeyboard::InternalCacheAnalogValues(unsigned int gamepadIndex)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        OSPointerState state;
        if (m_Mappings[i].key < KK_MAX)
            state = LIB_KeyboardState(m_Mappings[i].key);
        else if (m_Mappings[i].MouseButton == LEFT_MOUSE_BUTTON || m_Mappings[i].MouseButton == RIGHT_MOUSE_BUTTON ||
                 m_Mappings[i].MouseButton == MIDDLE_MOUSE_BUTTON)
            state = LIB_PointerGetButton(0, m_Mappings[i].MouseButton);
        else if (m_Mappings[i].MouseButton == MOUSE_WHEEL_FORWARD && LIB_PointerGetWheel(0) > 0.0f)
            state = OSPS_ButtonPressed;
        else if (m_Mappings[i].MouseButton == MOUSE_WHEEL_BACKWARD && LIB_PointerGetWheel(0) < 0.0f)
            state = OSPS_ButtonPressed;
        else
            state = OSPS_ButtonUp;

        if (state == OSPS_ButtonReleased)
            m_Mappings[i].fLastReleaseTime = OS_TimeAccurate();
    }
}

const char *CHIDKeyboard::GetTagName(OSKeyboardKey key)
{
    for (int ndx = 0; ndx < m_KeyPairs.n(); ndx++)
    {
        if (m_KeyPairs[ndx].m_key == key)
            return m_KeyPairs[ndx].m_szTag;
    }
    return "KEY_UNK";
}

GxtChar *CHIDKeyboard::GetMappingString(OSKeyboardKey key)
{
    const char *psztag = GetTagName(key);
    GxtChar *pString = TheText.Get(psztag);
    return pString;
}

GxtChar *CHIDKeyboard::GetMappingString(HIDMapping Mapping, bool bNegate)
{
    for (int i = 0; i < m_Mappings.n(); i++)
    {
        if (m_Mappings[i].mapping == Mapping && m_Mappings[i].bNegate == bNegate)
        {
            OSKeyboardKey key = m_Mappings[i].key;
            if (key == KK_MAX)
            {
                switch (m_Mappings[i].MouseButton)
                {
                case LEFT_MOUSE_BUTTON:
                    return TheText.Get("KEY_LMB");
                case RIGHT_MOUSE_BUTTON:
                    return TheText.Get("KEY_RMB");
                case MIDDLE_MOUSE_BUTTON:
                    return TheText.Get("KEY_MMB");
                case MOUSE_WHEEL_FORWARD:
                    return TheText.Get("KEY_WFD");
                case MOUSE_WHEEL_BACKWARD:
                    return TheText.Get("KEY_WBD");
                default:
                    break;
                }
            }
            return GetMappingString(key);
        }
    }
    return GetMappingString(KK_MAX);
}

void CHIDKeyboard::SaveMappingsToDisk()
{
    CFileMgr::SetDirMyDocuments();
    u_native fid = CFileMgr::OpenFileForWriting("KeyboardMappings.cfg");
#ifdef SAMP_BUILD
    if (!fid)
    {
        CFileMgr::SetDir("");
        return;
    }
#endif
    char szLine[512];
    strcpy(szLine, "; Key, Mapping, Negate (used internally)\n");
    CFileMgr::Write(fid, szLine, strlen(szLine));
    strcpy(szLine, ";-----------------------------------\n");
    CFileMgr::Write(fid, szLine, strlen(szLine));

    for (int ndx = 0; ndx < m_Mappings.n(); ndx++)
    {
        char szTag[256];
        if (m_Mappings[ndx].key == KK_MAX)
        {
            switch (m_Mappings[ndx].MouseButton)
            {
            case LEFT_MOUSE_BUTTON:
                strcpy(szTag, "KEY_LMB");
                break;
            case RIGHT_MOUSE_BUTTON:
                strcpy(szTag, "KEY_RMB");
                break;
            case MIDDLE_MOUSE_BUTTON:
                strcpy(szTag, "KEY_MMB");
                break;
            case MOUSE_WHEEL_FORWARD:
                strcpy(szTag, "KEY_WFD");
                break;
            case MOUSE_WHEEL_BACKWARD:
                strcpy(szTag, "KEY_WBD");
                break;
            default:
                break;
            }
        }
        else
            strcpy(szTag, GetTagName(m_Mappings[ndx].key));
        sprintf(szLine, "%s %s %s\n", szTag, GetMappingName(m_Mappings[ndx].mapping),
                m_Mappings[ndx].bNegate ? "YES" : "NO");
        CFileMgr::Write(fid, szLine, strlen(szLine));
    }
    CFileMgr::CloseFile(fid);
    CFileMgr::SetDir("");
}

bool CHIDKeyboard::LoadMappingsFromDisk(bool bUserStorage)
{
    if (bUserStorage == true)
        CFileMgr::SetDirMyDocuments();
    else
        CFileMgr::SetDir("data");
    u_native nFileID = CFileMgr::OpenFile("KeyboardMappings.cfg", "rb");
    if (!nFileID)
    {
        CFileMgr::SetDir("");
        return false;
    }

    m_Mappings.Clear();
    char *pLine;
    while ((pLine = CFileLoader::LoadLine(nFileID)) != NULL)
    {
        if (*pLine == '\0' || strchr(pLine, ';'))
            continue;

        char szTag[256];
        char szMapping[256];
        char szNegate[256];
        sscanf(pLine, "%s %s %s", szTag, szMapping, szNegate);

        OSKeyboardKey Key = KK_MAX;
        for (int ndx = 0; ndx < m_KeyPairs.n(); ndx++)
        {
            if (!strcasecmp(szTag, m_KeyPairs[ndx].m_szTag))
            {
                Key = m_KeyPairs[ndx].m_key;
                break;
            }
        }

        int nMouseButton = -1;
        if (!strcasecmp(szTag, "KEY_LMB"))
            nMouseButton = LEFT_MOUSE_BUTTON;
        else if (!strcasecmp(szTag, "KEY_RMB"))
            nMouseButton = RIGHT_MOUSE_BUTTON;
        else if (!strcasecmp(szTag, "KEY_MMB"))
            nMouseButton = MIDDLE_MOUSE_BUTTON;
        else if (!strcasecmp(szTag, "KEY_WFD"))
            nMouseButton = MOUSE_WHEEL_FORWARD;
        else if (!strcasecmp(szTag, "KEY_WBD"))
            nMouseButton = MOUSE_WHEEL_BACKWARD;

        HIDMapping Mapping = GetMappingByName(szMapping);
        if (Mapping != HID_MAPPING_UNKNOWN)
        {
            bool bNegate = !strcasecmp(szNegate, "YES");
            AddMapping(Key, Mapping, bNegate, (MouseButtons)nMouseButton);
        }
    }
    CFileMgr::SetDir("");
    CFileMgr::CloseFile(nFileID);
    return true;
}

void CHIDKeyboard::RestoreDefaultMappings()
{
    if (m_pInstance[0] && GetInputType() == HID_INPUT_TYPE_KEYBOARD)
        ((CHIDKeyboard *)m_pInstance[0])->DoDefaultMappings();
}
