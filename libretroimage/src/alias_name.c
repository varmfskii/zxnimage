#include "retro_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

const char *alias_name(const char *key)
{
    if (strcmp(key, "b") == 0 || strcmp(key, "bayer") == 0) return "bayer";
    if (strcmp(key, "f") == 0 || strcmp(key, "fs") == 0 || strcmp(key, "floyd") == 0) return "floyd-steinberg";
    if (strcmp(key, "a") == 0) return "atkinson";
    if (strcmp(key, "n") == 0) return "none";
    if (strcmp(key, "jjn") == 0 || strcmp(key, "jarvis-judice-ninke") == 0) return "jarvis";
    if (strcmp(key, "sierra3") == 0) return "sierra";
    if (strcmp(key, "sierra-2") == 0) return "sierra2";
    if (strcmp(key, "sierralite") == 0) return "sierra-lite";
    if (strcmp(key, "blue") == 0 || strcmp(key, "blue-noise") == 0) return "bluenoise";
    if (strcmp(key, "white") == 0 || strcmp(key, "random") == 0) return "noise";
    if (strcmp(key, "halftone") == 0) return "halftone4";
    return NULL;
}
