#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_distance_matrix(const rgba_t *colors, int n, retro_metric_t metric, double *d)
{
    double *space;
    if (n <= 0)
        return 0;
    space = malloc((size_t)n * 3 * sizeof(*space));
    if (!space)
        return -1;
    for (int i = 0; i < n; i++)
        zxn_to_space(colors[i], metric, space + (size_t)i * 3);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            d[(size_t)i * (size_t)n + (size_t)j] =
                zxn_sq_dist_space(space + (size_t)i * 3, space + (size_t)j * 3);
        }
    }
    free(space);
    return 0;
}
