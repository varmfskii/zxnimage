#include "retro_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

const char *dither_canonical(const char *name)
{
    if (get_verbose() > 1)
        fprintf(stderr, "dither_canonical(name=%s)\n", name ? name : "(null)");
    static const char *names[] = {
        "none", "bayer", "floyd-steinberg", "atkinson", "bayer2", "bayer4",
        "bayer8", "bayer16", "halftone4", "bluenoise", "noise", "jarvis",
        "stucki", "burkes", "sierra", "sierra2", "sierra-lite", "riemersma"
    };
    char buf[64];
    size_t len;
    const char *aliased;
    if (!name)
        return NULL;
    while (isspace((unsigned char)*name))
        name++;
    len = strlen(name);
    while (len > 0 && isspace((unsigned char)name[len - 1]))
        len--;
    if (len == 0 || len >= sizeof(buf))
        return NULL;
    for (size_t i = 0; i < len; i++)
        buf[i] = (char)tolower((unsigned char)name[i]);
    buf[len] = '\0';
    aliased = alias_name(buf);
    if (aliased)
        return aliased;
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (strcmp(buf, names[i]) == 0)
            return names[i];
    return NULL;
}
