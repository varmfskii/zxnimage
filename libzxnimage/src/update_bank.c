#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int update_bank(const double *hp, int ncell, int gp, const double *d,
                       const int *this_bank, int n_this, const int *other_bank, int n_other,
                       const int *a_this, const int *a_other,
                       const int *cand, int ncand, double beta, int dither,
                       int *new_bank)
{
    memcpy(new_bank, this_bank, sizeof(int) * (size_t)n_this);
    double *hagg = malloc((size_t)n_other * (size_t)gp * sizeof(*hagg));
    if (!hagg)
        return -1;
    int used_map[ZXN_MAX_GRID];
    int used_list[ZXN_MAX_GRID];
    for (int s = 0; s < n_this; s++) {
        int any = 0;
        for (int c = 0; c < ncell; c++)
            if (a_this[c] == s) { any = 1; break; }
        if (!any) continue;
        memset(used_map, -1, sizeof(used_map));
        int nused = 0;
        for (int c = 0; c < ncell; c++) {
            if (a_this[c] != s) continue;
            int u = a_other[c];
            if (u >= 0 && u < n_other && used_map[u] < 0) {
                used_map[u] = nused;
                used_list[nused++] = u;
            }
        }
        /* np.unique sorts used indices; do the same for determinism */
        for (int i = 1; i < nused; i++) {
            int cur = used_list[i], j = i;
            while (j > 0 && used_list[j - 1] > cur) {
                used_list[j] = used_list[j - 1];
                j--;
            }
            used_list[j] = cur;
        }
        for (int u = 0; u < nused; u++) used_map[used_list[u]] = u;
        memset(hagg, 0, sizeof(double) * (size_t)nused * (size_t)gp);
        for (int c = 0; c < ncell; c++) {
            if (a_this[c] != s) continue;
            if (a_other[c] < 0 || a_other[c] >= n_other) continue;
            int u = used_map[a_other[c]];
            double *row = hagg + (size_t)u * (size_t)gp;
            const double *hrow = hp + (size_t)c * (size_t)gp;
            for (int g = 0; g < gp; g++)
                row[g] += hrow[g];
        }
        int pc[ZXN_MAX_GRID];
        for (int u = 0; u < nused; u++)
            pc[u] = other_bank[used_list[u]];
        new_bank[s] = (int)best_color_for_aggregate(hagg, nused, gp, d, pc, cand, ncand, beta, dither);
    }
    free(hagg);
    return 0;
}
