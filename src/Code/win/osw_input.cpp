#include "../skeleton/skeleton.h"
#include "../../OSWrapper/OS_BASE/OS/OSKeyboard.h"

OSKeyboardKey RsKeyToOSWKey(RsKeyCodes code)
{
    switch (code)
    {
    case 'A':
    case 'a':
        return KK_A;

    case rsNUMPAD_FRW_SLASH:
    case rsNUMLOCK:
    case rsSCROLL_LOCK:
    case rsPAUSE_BREAK:
        return KK_NPDIVIDE;

    case '"':
    case '\'':
        return KK_APOSTROPHE;

    case '+':
    case '=':
        return KK_EQUALS;

    case ',':
    case '<':
        return KK_COMMA;

    case '-':
    case '_':
        return KK_MINUS;

    case '.':
    case '>':
        return KK_PERIOD;

    case '/':
    case '?':
        return KK_BACKSLASH;

    case ':':
    case ';':
        return KK_SEMICOLON;

    case 'B':
    case 'b':
        return KK_B;

    case 'C':
    case 'c':
        return KK_C;

    case 'D':
    case 'd':
        return KK_D;

    case 'E':
    case 'e':
        return KK_E;

    case 'F':
    case 'f':
        return KK_F;

    case 'G':
    case 'g':
        return KK_G;

    case 'H':
    case 'h':
        return KK_H;

    case 'I':
    case 'i':
        return KK_I;

    case 'J':
    case 'j':
        return KK_J;

    case 'K':
    case 'k':
        return KK_K;

    case 'L':
    case 'l':
        return KK_L;

    case 'M':
    case 'm':
        return KK_M;

    case 'N':
    case 'n':
        return KK_N;

    case 'O':
    case 'o':
        return KK_O;

    case 'P':
    case 'p':
        return KK_P;

    case 'Q':
    case 'q':
        return KK_Q;

    case 'R':
    case 'r':
        return KK_R;

    case 'S':
    case 's':
        return KK_S;

    case 'T':
    case 't':
        return KK_T;

    case 'U':
    case 'u':
        return KK_U;

    case 'V':
    case 'v':
        return KK_V;

    case 'W':
    case 'w':
        return KK_W;

    case 'X':
    case 'x':
        return KK_X;

    case 'Y':
    case 'y':
        return KK_Y;

    case 'Z':
    case 'z':
        return KK_Z;

    case '[':
    case '{':
        return KK_LEFTBRACKET;

    case '\\':
    case '|':
        return KK_FORWARDSLASH;

    case ']':
    case '}':
        return KK_RIGHTBRACKET;

    case '`':
    case '~':
        return KK_TILDE;

    case rsLSHIFT:
    case rsSHIFT:
        return KK_LEFTSHIFT;

    case '0':
        return KK_0;

    case '1':
        return KK_1;

    case '2':
        return KK_2;

    case '3':
        return KK_3;

    case '4':
        return KK_4;

    case '5':
        return KK_5;

    case '6':
        return KK_6;

    case '7':
        return KK_7;

    case '8':
        return KK_8;

    case '9':
        return KK_9;

    case rsESC:
        return KK_ESCAPE;

    case rsINS:
        return KK_INSERT;

    case rsDEL:
        return KK_DELETE;

    case rsHOME:
        return KK_HOME;

    case rsEND:
        return KK_END;

    case rsPGUP:
        return KK_PAGEUP;

    case rsPGDN:
        return KK_PAGEDOWN;

    case rsUP:
        return KK_ARROWUP;

    case rsDOWN:
        return KK_ARROWDOWN;

    case rsLEFT:
        return KK_ARROWLEFT;

    case rsRIGHT:
        return KK_ARROWRIGHT;

    case rsNUMPAD_STAR:
        return KK_NPMULTIPLY;

    case rsNUMPAD_PLUS_SIGN:
        return KK_PLUS;

    case rsNUMPAD_MINUS:
        return KK_NPMINUS;

    case rsNUMPAD_DOT:
        return KK_NPPERIOD;

    case rsNUMPAD_ONE:
        return KK_NP1;

    case rsNUMPAD_TWO:
        return KK_NP2;

    case rsNUMPAD_THREE:
        return KK_NP3;

    case rsNUMPAD_FOUR:
        return KK_NP4;

    case rsNUMPAD_FIVE:
        return KK_NP5;

    case rsNUMPAD_SIX:
        return KK_NP6;

    case rsNUMPAD_SEVEN:
        return KK_NP7;

    case rsNUMPAD_EIGHT:
        return KK_NP8;

    case rsNUMPAD_NINE:
        return KK_NP9;

    case rsNUMPAD_ZERO:
        return KK_NP0;

    case rsNUMPAD_ENTER:
        return KK_ENTER;

    case rsBACKSP:
        return KK_BACKSPACE;

    case rsTAB:
        return KK_TAB;

    case rsCAPSLK:
        return KK_CAPSLOCK;

    case rsENTER:
        return KK_ENTER;

    case rsRSHIFT:
        return KK_RIGHTSHIFT;

    case rsLCTRL:
        return KK_LEFTCONTROL;

    case rsRCTRL:
        return KK_RIGHTCONTROL;

    case rsLALT:
        return KK_LEFTALT;

    case rsRALT:
        return KK_RIGHTALT;
    default:
        return KK_MAX;
    }
}
