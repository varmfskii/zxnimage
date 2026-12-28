#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void zxn_classic_16_palette(rgba_t out[16], rgba_t bright_black)
{
    static const rgba_t p[16] = {
        {.p = {0, 0, 0, 255}},       {.p = {0, 0, 215, 255}},
        {.p = {215, 0, 0, 255}},     {.p = {215, 0, 215, 255}},
        {.p = {0, 215, 0, 255}},     {.p = {0, 215, 215, 255}},
        {.p = {215, 215, 0, 255}},   {.p = {215, 215, 215, 255}},
        {.p = {0, 0, 0, 255}},       {.p = {0, 0, 255, 255}},
        {.p = {255, 0, 0, 255}},     {.p = {255, 0, 255, 255}},
        {.p = {0, 255, 0, 255}},     {.p = {0, 255, 255, 255}},
        {.p = {255, 255, 0, 255}},   {.p = {255, 255, 255, 255}}
    };
    memcpy(out, p, sizeof(p));
    out[8] = bright_black;
}
