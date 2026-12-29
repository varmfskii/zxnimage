#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int threshold_map(const char *algorithm, int w, int h, uint32_t seed,
                      double strength, double *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "threshold_map(algorithm=%s, w=%d, h=%d, seed=%u, strength=%g, out=%p)\n",
                algorithm ? algorithm : "(null)",
                w,
                h,
                seed,
                strength,
                (const void *)out);
    const char *canon;
    size_t npix;
    if (!out || w <= 0 || h <= 0 || !isfinite(strength))
        return -1;
    npix = (size_t)w * (size_t)h;
    if ((size_t)w != npix / (size_t)h || npix > SIZE_MAX / sizeof(*out))
        return -1;
    canon = dither_canonical(algorithm);
    if (!canon) return -1;
    if (strcmp(canon, "bayer") == 0) canon = "bayer8";
    if (strcmp(canon, "noise") == 0) {
        zxn_rng_t rng;
        zxn_rng_seed(&rng, seed);
        for (size_t i = 0; i < npix; i++)
            out[i] = zxn_rng_double(&rng);
        return 0;
    }
    int *ranks = NULL;
    int side = 0;
    if (strcmp(canon, "halftone4") == 0) {
        side = 4;
        ranks = malloc(16 * sizeof(int));
        if (!ranks) return -1;
        halftone4_ranks(ranks);
    } else if (strcmp(canon, "bluenoise") == 0) {
        side = 64;
        ranks = malloc(64 * 64 * sizeof(int));
        if (!ranks) return -1;
        if (blue_noise_ranks(64, 1.5, seed, ranks) != 0) { free(ranks); return -1; }
    } else if (strncmp(canon, "bayer", 5) == 0) {
        side = atoi(canon + 5);
        if (side < 1 || (side & (side - 1)) != 0) { return -1; }
        ranks = malloc((size_t)side * (size_t)side * sizeof(int));
        if (!ranks) return -1;
        if (bayer_matrix(side, ranks) != 0) { free(ranks); return -1; }
    } else {
        return -1;
    }
    double ntiles = (double)(side * side);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int rank = ranks[(y % side) * side + (x % side)];
            double tile = ((double)rank + 0.5) / ntiles;
            out[(size_t)y * (size_t)w + (size_t)x] = 0.5 + strength * (tile - 0.5);
        }
    }
    free(ranks);
    return 0;
}
