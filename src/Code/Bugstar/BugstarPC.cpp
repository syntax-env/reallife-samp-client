#include <stdio.h>
#include "BugstarPC.h"

// The port used until the config file sets one (name ours, not the original's (unconfirmed))
#define BUGSTAR_DEFAULT_PORT 3490

void CBugstarPC::Init()
{
    m_port = BUGSTAR_DEFAULT_PORT;
    ReadConfigData();
}

void CBugstarPC::ReadConfigData()
{
    char *buff = new char[100];
    const char *dir;  // unused here (no location in the DWARF); what it held is unconfirmed

    FILE *file;

    file = fopen("bugstar.cnf", "r");
    char c;

    if (file)
    {
        // one line for each of ParseParameterLine's four settings
        for (int i = 0; i < 4; i++)
        {
            c = 0;  // value unconfirmed (c has no location in the DWARF)
            int count = 0;

            while (c != '\n')
            {
                c = fgetc(file);
                buff[count] = c;
                count++;
            }

            buff[count] = '\0';
            ParseParameterLine(buff);
        }

        fclose(file);
        delete[] buff;
    }
    // original bug: buff leaks when the file doesn't open
}
