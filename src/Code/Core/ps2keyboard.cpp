// The PC keyboard isn't read on Android.
#include "PS2Keyboard.h"

CPCKeyboard PS2Keyboard;

bool8 CPCKeyboard::GetKeyJustDown(uint16 key_code, uint8 use_mode, char *usage)
{
    return false;
}

bool8 CPCKeyboard::GetKeyDown(uint16 key_code, uint8 use_mode, char *usage)
{
    return false;
}

u_char CPCKeyboard::GetCurrentKeyPressed(uint8 use_mode)
{
    return 0;
}

u_char CPCKeyboard::KeyToAscii(u_char keyboardKey, int shift, int numLock)
{
    int asciiKey = 0;

    return asciiKey;
}
