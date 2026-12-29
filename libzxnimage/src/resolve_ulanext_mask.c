#include "zxn_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

int resolve_ulanext_mask(int ink_colors, int paper_colors, uint8_t *mask)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "resolve_ulanext_mask(ink_colors=%d, paper_colors=%d, mask=%p)\n",
                ink_colors,
                paper_colors,
                (const void *)mask);
    if (!mask)
        return -1;
    if (ink_colors >= 0 && paper_colors >= 0)
        return -1;
    if (ink_colors >= 0) {
        int inks;
        if (ink_colors < 1 || ink_colors > 256)
            return -1;
        inks = next_pow2_clamped(ink_colors, 2, 256);
        switch (inks) {
        case 2: *mask = 0x01; return 0;
        case 4: *mask = 0x03; return 0;
        case 8: *mask = 0x07; return 0;
        case 16: *mask = 0x0F; return 0;
        case 32: *mask = 0x1F; return 0;
        case 64: *mask = 0x3F; return 0;
        case 128: *mask = 0x7F; return 0;
        default: *mask = 0xFF; return 0;
        }
    }
    if (paper_colors >= 0) {
        int papers;
        if (paper_colors < 1 || paper_colors > 128)
            return -1;
        papers = next_pow2_clamped(paper_colors, 1, 128);
        switch (papers) {
        case 1: *mask = 0xFF; return 0;
        case 2: *mask = 0x7F; return 0;
        case 4: *mask = 0x3F; return 0;
        case 8: *mask = 0x1F; return 0;
        case 16: *mask = 0x0F; return 0;
        case 32: *mask = 0x07; return 0;
        case 64: *mask = 0x03; return 0;
        default: *mask = 0x01; return 0;
        }
    }
    *mask = 0x0F;
    return 0;
}
