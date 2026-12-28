#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void add_shifted(double *energy, int n, const double *kernel, int center, double sign)
{
    int pr = center / n;
    int pc = center % n;
    for (int r = 0; r < n; r++) {
        int kr = r - pr;
        if (kr < 0) kr += n;
        for (int c = 0; c < n; c++) {
            int kc = c - pc;
            if (kc < 0) kc += n;
            energy[r * n + c] += sign * kernel[kr * n + kc];
        }
    }
}
