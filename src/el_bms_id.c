// made by Claude

#include "el_bms_parser.h"
#include <stdlib.h>

int el_bms_id36(const char *s)
{
    int v = 0;

    for (int i = 0; i < 2; i++)
    {
        int c = (unsigned char)s[i];

        if (c >= '0' && c <= '9')
        {
            v = v * 36 + c - '0';
        }
        else if (c >= 'A' && c <= 'Z')
        {
            v = v * 36 + c - 'A' + 10;
        }
        else if (c >= 'a' && c <= 'z')
        {
            v = v * 36 + c - 'a' + 10;
        }
        else
        {
            return -1;
        }
    }

    return v;
}

int el_bms_id16(const char *s)
{
    char hex[3] = { s[0], s[1], 0 };
    char *end;
    long v = strtol(hex, &end, 16);

    return *end ? -1 : (int)v;
}

int el_bms_lane(int channel)
{
    if (channel > 50 && channel < 60)
    {
        channel -= 40;
    }

    switch (channel)
    {
    case 16: return 0;
    case 11: return 1;
    case 12: return 2;
    case 13: return 3;
    case 14: return 4;
    case 15: return 5;
    case 18: return 6;
    case 19: return 7;
    }

    return -1;
}
