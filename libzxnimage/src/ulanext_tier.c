#include "zxn_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

int ulanext_tier(uint8_t mask, int *n_ink, int *n_paper)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "ulanext_tier(mask=%u, n_ink=%p, n_paper=%p)\n",
                (unsigned)mask,
                (const void *)n_ink,
                (const void *)n_paper);
    switch (mask) {
    case 0x01: if (n_ink) *n_ink = 2;   if (n_paper) *n_paper = 128; return 0;
    case 0x03: if (n_ink) *n_ink = 4;   if (n_paper) *n_paper = 64;  return 0;
    case 0x07: if (n_ink) *n_ink = 8;   if (n_paper) *n_paper = 32;  return 0;
    case 0x0F: if (n_ink) *n_ink = 16;  if (n_paper) *n_paper = 16;  return 0;
    case 0x1F: if (n_ink) *n_ink = 32;  if (n_paper) *n_paper = 8;   return 0;
    case 0x3F: if (n_ink) *n_ink = 64;  if (n_paper) *n_paper = 4;   return 0;
    case 0x7F: if (n_ink) *n_ink = 128; if (n_paper) *n_paper = 2;   return 0;
    case 0xFF: if (n_ink) *n_ink = 256; if (n_paper) *n_paper = 1;   return 0;
    default: return -1;
    }
}
