#include "Code/FrontEnd/HID.h"

bool WindowsInputIsTouch()
{
    return CHID::GetInputType() == HID_INPUT_TYPE_TOUCH;
}
