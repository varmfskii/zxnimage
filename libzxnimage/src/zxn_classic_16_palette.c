#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void zxn_classic_16_palette(zxn_rgb_t out[16], zxn_rgb_t bright_black)
{
    static const zxn_rgb_t p[16] = {
        {0, 0, 0},       {0, 0, 215},     {215, 0, 0},     {215, 0, 215},
        {0, 215, 0},     {0, 215, 215},   {215, 215, 0},   {215, 215, 215},
        {0, 0, 0},       {0, 0, 255},     {255, 0, 0},     {255, 0, 255},
        {0, 255, 0},     {0, 255, 255},   {255, 255, 0},   {255, 255, 255}
    };
    memcpy(out, p, sizeof(p));
    out[8] = bright_black;
}
