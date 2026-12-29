#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int blue_noise_ranks(int n, double sigma, uint32_t seed, int *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "blue_noise_ranks(n=%d, sigma=%g, seed=%u, out=%p)\n",
                n,
                sigma,
                seed,
                (const void *)out);
    if (!out || n < 1 || (long long)n * n > INT_MAX || !isfinite(sigma) || sigma <= 0.0)
        return -1;
    int total = n * n;
    double *g = malloc((size_t)n * sizeof(*g));
    double *kernel = malloc((size_t)total * sizeof(*kernel));
    double *energy = calloc((size_t)total, sizeof(*energy));
    unsigned char *pattern = calloc((size_t)total, 1);
    unsigned char *base, *work;
    int *ranks = calloc((size_t)total, sizeof(int));
    double *e;
    if (!g || !kernel || !energy || !pattern || !ranks) {
        free(g); free(kernel); free(energy); free(pattern); free(ranks);
        return -1;
    }
    for (int i = 0; i < n; i++) {
        int dist = i < n - i ? i : n - i;
        g[i] = exp(-((double)dist * (double)dist) / (2.0 * sigma * sigma));
    }
    for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++)
            kernel[r * n + c] = g[r] * g[c];

    int k = total / 10;
    if (k < 1) k = 1;
    zxn_rng_t rng;
    zxn_rng_seed(&rng, seed);
    int placed = 0;
    while (placed < k) {
        int p = zxn_rng_below(&rng, total);
        if (!pattern[p]) {
            pattern[p] = 1;
            placed++;
        }
    }
    for (int p = 0; p < total; p++)
        if (pattern[p])
            add_shifted(energy, n, kernel, p, 1.0);

    for (int it = 0; it < total; it++) {
        int tight = 0;
        double best = -DBL_MAX;
        for (int p = 0; p < total; p++)
            if (pattern[p] && energy[p] > best) { best = energy[p]; tight = p; }
        pattern[tight] = 0;
        add_shifted(energy, n, kernel, tight, -1.0);
        int voidp = 0;
        best = DBL_MAX;
        for (int p = 0; p < total; p++)
            if (!pattern[p] && energy[p] < best) { best = energy[p]; voidp = p; }
        pattern[voidp] = 1;
        add_shifted(energy, n, kernel, voidp, 1.0);
        if (voidp == tight)
            break;
    }
    base = malloc((size_t)total);
    work = malloc((size_t)total);
    e = malloc((size_t)total * sizeof(*e));
    if (!base || !work || !e) {
        free(g); free(kernel); free(energy); free(pattern); free(ranks);
        free(base); free(work); free(e);
        return -1;
    }
    memcpy(base, pattern, (size_t)total);
    memcpy(work, pattern, (size_t)total);
    memcpy(e, energy, (size_t)total * sizeof(*e));
    for (int r = k - 1; r >= 0; r--) {
        int tight = 0;
        double best = -DBL_MAX;
        for (int p = 0; p < total; p++)
            if (work[p] && e[p] > best) { best = e[p]; tight = p; }
        work[tight] = 0;
        add_shifted(e, n, kernel, tight, -1.0);
        ranks[tight] = r;
    }
    memcpy(work, base, (size_t)total);
    memcpy(e, energy, (size_t)total * sizeof(*e));
    for (int r = k; r < total; r++) {
        int voidp = 0;
        double best = DBL_MAX;
        for (int p = 0; p < total; p++)
            if (!work[p] && e[p] < best) { best = e[p]; voidp = p; }
        work[voidp] = 1;
        add_shifted(e, n, kernel, voidp, 1.0);
        ranks[voidp] = r;
    }
    memcpy(out, ranks, sizeof(int) * (size_t)total);
    free(g); free(kernel); free(energy); free(pattern); free(ranks);
    free(base); free(work); free(e);
    return 0;
}
