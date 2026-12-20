// OSWrapper/OS_AND/ANDLanguage.cpp: part of the Code/Android/OSWrapperInt.cpp unity build (see its first comment).
#include <jni.h>
#include "OSWrapper/OS_BASE/OS/OSLanguage.h"
#include "OSWrapper/OS_AND/BUILD/jnilibs/war_media/war_media.h"

OSLanguageCode userSelectedLanguage;
OSLanguageCode deviceRegion;

OSLanguageCode OS_LanguageUserSelected()
{
    int lang = AND_DeviceLocale();
    switch (lang)
    {
    case 0:
        userSelectedLanguage = OSLC_English_US;
        break;
    case 1:
        userSelectedLanguage = OSLC_French_France;
        break;
    case 2:
        userSelectedLanguage = OSLC_German;
        break;
    case 3:
        userSelectedLanguage = OSLC_Italian;
        break;
    case 4:
        userSelectedLanguage = OSLC_Spanish_Spain;
        break;
    case 5:
        userSelectedLanguage = OSLC_Japanese;
        break;
    case 6:
        userSelectedLanguage = OSLC_Korean;
        break;
    case 7:
        userSelectedLanguage = OSLC_Swedish;
        break;
    case 8:
        userSelectedLanguage = OSLC_Norwegian;
        break;
    case 9:
        userSelectedLanguage = OSLC_Russian;
        break;
    default:
        userSelectedLanguage = OSLC_English_US;
        break;
    }
    return userSelectedLanguage;
}

OSLanguageCode OS_LanguageDeviceRegion()
{
    return deviceRegion;
}
