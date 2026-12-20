#include "obrstr.h"
#include "Debug.h"
#include <string.h>

char obrstr[128];
char obrstr2[128];

void IntToStr(Int32 InNum, char *pString)
{
    Int16 Index = 0;
    Int16 Digits;
    Int16 Digit;
    Int16 Num;
    Int16 Test;

    if (InNum < 0)
    {
        pString[Index++] = '-';
        InNum = -InNum;
    }

    Digits = 1;
    Test = InNum;
    while (Test > 9)
    {
        Digits++;
        Test /= 10;
    }

    for (Digit = 0; Digit < Digits; Digit++)
    {
        Num = InNum % 10;
        InNum /= 10;
        pString[Index + Digits - 1 - Digit] = '0' + Num;
    }

    pString[Index + Digits] = '\0';
}

void ObrInt(Int32 Num)
{
    IntToStr(Num, obrstr);
    CDebug::DebugAddText(obrstr);
}

void ObrInt2(Int32 Num1, Int32 Num2)
{
    IntToStr(Num1, obrstr);
    strcat(obrstr, "  ");
    IntToStr(Num2, obrstr2);
    strcat(obrstr, obrstr2);
    CDebug::DebugAddText(obrstr);
}

void ObrInt3(Int32 Num1, Int32 Num2, Int32 Num3)
{
    IntToStr(Num1, obrstr);
    strcat(obrstr, "  ");
    IntToStr(Num2, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num3, obrstr2);
    strcat(obrstr, obrstr2);
    CDebug::DebugAddText(obrstr);
}

void ObrInt4(Int32 Num1, Int32 Num2, Int32 Num3, Int32 Num4)
{
    IntToStr(Num1, obrstr);
    strcat(obrstr, "  ");
    IntToStr(Num2, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num3, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num4, obrstr2);
    strcat(obrstr, obrstr2);
    CDebug::DebugAddText(obrstr);
}

void ObrInt5(Int32 Num1, Int32 Num2, Int32 Num3, Int32 Num4, Int32 Num5)
{
    IntToStr(Num1, obrstr);
    strcat(obrstr, "  ");
    IntToStr(Num2, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num3, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num4, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num5, obrstr2);
    strcat(obrstr, obrstr2);
    CDebug::DebugAddText(obrstr);
}

void ObrInt6(Int32 Num1, Int32 Num2, Int32 Num3, Int32 Num4, Int32 Num5, Int32 Num6)
{
    IntToStr(Num1, obrstr);
    strcat(obrstr, "  ");
    IntToStr(Num2, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num3, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num4, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num5, obrstr2);
    strcat(obrstr, obrstr2);
    strcat(obrstr, "  ");
    IntToStr(Num6, obrstr2);
    strcat(obrstr, obrstr2);
    CDebug::DebugAddText(obrstr);
}
