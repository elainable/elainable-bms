// made by Claude

#include "el_game_text.h"
#include <iconv.h>
#include <stdio.h>
#include <string.h>

int el_game_text_is_utf8(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;

    while (*p)
    {
        int extra = *p < 0x80 ? 0 : (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 : (*p & 0xF8) == 0xF0 ? 3 : -1;

        if (extra < 0 || (extra == 1 && *p < 0xC2))
        {
            return 0;
        }

        p++;

        for (int i = 0; i < extra; i++, p++)
        {
            if ((*p & 0xC0) != 0x80)
            {
                return 0;
            }
        }
    }

    return 1;
}

static int convert(const char *from, const char *in, char *out, size_t size)
{
    iconv_t cd = iconv_open("UTF-8", from);
    char *src = (char *)in;
    char *dst = out;
    size_t left = strlen(in);
    size_t room = size - 1;
    size_t r;

    if (cd == (iconv_t)-1)
    {
        return 1;
    }

    r = iconv(cd, &src, &left, &dst, &room);
    iconv_close(cd);
    *dst = '\0';

    return r == (size_t)-1 || left;
}

void el_game_text_utf8(char *s, size_t size)
{
    static const char *encodings[] = { "CP932", "CP949", "LATIN1" };
    char out[1024];

    if (!s || !size || el_game_text_is_utf8(s))
    {
        return;
    }

    for (size_t i = 0; i < sizeof(encodings) / sizeof(encodings[0]); i++)
    {
        if (!convert(encodings[i], s, out, sizeof(out) < size * 3 ? sizeof(out) : size * 3) && el_game_text_is_utf8(out))
        {
            snprintf(s, size, "%s", out);

            while (!el_game_text_is_utf8(s))
            {
                s[strlen(s) - 1] = '\0';
            }

            return;
        }
    }
}
