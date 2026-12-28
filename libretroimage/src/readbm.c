#include "retro_internal.h"
#include "legacy_pam.h"
#include <stdlib.h>
#include <string.h>

bm_t readbm(struct pam *inpam)
{
    bm_t bm;
    uint32_t *row;
    int w, h, depth, r, cb, c;
    memset(&bm, 0, sizeof(bm));
    if (!inpam || !inpam->file || inpam->width <= 0 || inpam->height <= 0)
        return bm;
    w = inpam->width;
    h = inpam->height;
    depth = inpam->depth ? (int)inpam->depth : 1;
    row = (uint32_t *)malloc((size_t)w * (size_t)depth * sizeof(*row));
    if (!row)
        return bm;
    if (get_verbose() > 1)
        fprintf(stderr, "readbm(%p)\n", (void *)inpam);
    bm = new_bm(w, h);
    if (!bm.dat) {
        free(row);
        memset(&bm, 0, sizeof(bm));
        return bm;
    }
    for (r = 0; r < h; r++) {
        if (pam_read_row(inpam, row, w, depth) != 0) {
            free(row);
            free_bm(bm);
            memset(&bm, 0, sizeof(bm));
            return bm;
        }
        for (cb = 0; cb < w; cb += 8) {
            int v = 0;
            for (c = 0; c < 8; c++) {
                int x = cb + c;
                if (x < w && row[x * depth] == 0)
                    v |= 0x80 >> c;
            }
            bm.dat[r][cb / 8] = (uint8_t)v;
        }
    }
    free(row);
    if (get_verbose() > 1)
        fprintf(stderr, "return bm_t: %dx%d\n", bm.x, bm.y);
    return bm;
}
