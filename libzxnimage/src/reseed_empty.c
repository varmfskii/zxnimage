#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void reseed_empty(int *bank, int nbank, const int *a_bank, int ncell,
                         const double *served, int gp, const unsigned char *allowed)
{
    int counts[ZXN_MAX_GRID];
    for (int i = 0; i < nbank; i++) counts[i] = 0;
    for (int c = 0; c < ncell; c++)
        if (a_bank[c] >= 0 && a_bank[c] < nbank)
            counts[a_bank[c]]++;
    int order[ZXN_MAX_GRID];
    for (int g = 0; g < gp; g++) order[g] = g;
    for (int i = 1; i < gp; i++) {
        int cur = order[i];
        int j = i;
        while (j > 0 && served[order[j - 1]] < served[cur]) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    unsigned char used[ZXN_MAX_GRID];
    memset(used, 0, sizeof(used));
    for (int i = 0; i < nbank; i++)
        used[bank[i]] = 1;
    for (int s = 0; s < nbank; s++) {
        if (counts[s] != 0) continue;
        for (int j = 0; j < gp; j++) {
            int g = order[j];
            if (allowed[g] && !used[g]) {
                bank[s] = g;
                used[g] = 1;
                break;
            }
        }
    }
}
