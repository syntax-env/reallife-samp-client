// What the OS wrapper needs from the game's own state.
#include "Code/FrontEnd/HID.h"

bool LinuxInputIsTouch()
{
    return CHID::GetInputType() == HID_INPUT_TYPE_TOUCH;
}
