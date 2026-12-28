#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_find_unconstrained_best_pairs(const zxn_image_t *helper, int mode_8x1,
                                      zxn_pair_t *out)
{
    if (!helper || !helper->px || !out || helper->w != 256 || helper->h != 192)
        return -1;
    /* frequency in first-appearance order */
    zxn_rgb_t freq_colors[512];
    double freq_counts[512];
    int nf = 0;
    for (int y = 0; y < helper->h; y++) {
        for (int x = 0; x < helper->w; x++) {
            zxn_rgb_t c = helper->px[(size_t)y * (size_t)helper->w + (size_t)x];
            int found = -1;
            for (int k = 0; k < nf; k++)
                if (same_rgb(freq_colors[k], c)) { found = k; break; }
            if (found < 0) { freq_colors[nf] = c; freq_counts[nf] = 1.0; nf++; }
            else freq_counts[found] += 1.0;
        }
    }
    int order[512];
    for (int i = 0; i < nf; i++) order[i] = i;
    for (int i = 1; i < nf; i++) {
        int cur = order[i], j = i;
        while (j > 0 && freq_counts[order[j - 1]] < freq_counts[cur]) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    int ntop = nf < 96 ? nf : 96;
    zxn_rgb_t top_colors[96];
    for (int i = 0; i < ntop; i++) top_colors[i] = freq_colors[order[i]];
    if (ntop == 0) {
        top_colors[0] = (zxn_rgb_t){0, 0, 0};
        ntop = 1;
    }

    int by_count = mode_8x1 ? 192 : 24;
    int out_i = 0;
    zxn_rgb_t cell_px[64];
    zxn_rgb_t local[256];
    for (int by = 0; by < by_count; by++) {
        for (int bx = 0; bx < 32; bx++) {
            int npx = 0;
            if (mode_8x1) {
                int y = by;
                for (int dx = 0; dx < 8; dx++)
                    cell_px[npx++] = helper->px[(size_t)y * 256 + (size_t)(bx * 8 + dx)];
            } else {
                int y0 = by * 8;
                for (int dy = 0; dy < 8; dy++)
                    for (int dx = 0; dx < 8; dx++)
                        cell_px[npx++] = helper->px[(size_t)(y0 + dy) * 256 + (size_t)(bx * 8 + dx)];
            }
            zxn_rgb_t uniq[64];
            int nu = 0;
            for (int i = 0; i < npx; i++) {
                int dup = 0;
                for (int k = 0; k < nu; k++)
                    if (same_rgb(uniq[k], cell_px[i])) { dup = 1; break; }
                if (!dup) uniq[nu++] = cell_px[i];
            }
            if (nu == 1) {
                out[out_i++] = (zxn_pair_t){uniq[0], uniq[0], 0.0, npx};
                continue;
            }
            int nl = 0;
            for (int i = 0; i < nu; i++) local[nl++] = uniq[i];
            for (int i = 0; i < ntop; i++) {
                int dup = 0;
                for (int k = 0; k < nl; k++)
                    if (same_rgb(local[k], top_colors[i])) { dup = 1; break; }
                if (!dup) local[nl++] = top_colors[i];
                if (nl >= 24) break;
            }
            zxn_rgb_t best_a = local[0];
            zxn_rgb_t best_b = nl > 1 ? local[1] : local[0];
            double best_err = DBL_MAX;
            for (int i = 0; i < nl; i++) {
                for (int j = i + 1; j < nl; j++) {
                    double err = 0.0;
                    for (int k = 0; k < npx; k++) {
                        err += zxn_point_segment_sq_dist(cell_px[k], local[i], local[j]);
                        if (err >= best_err) break;
                    }
                    if (err < best_err) {
                        best_err = err;
                        best_a = local[i];
                        best_b = local[j];
                    }
                }
            }
            int lum_a = zxn_luma(best_a);
            int lum_b = zxn_luma(best_b);
            zxn_pair_t pr;
            if (lum_a <= lum_b) { pr.paper = best_a; pr.ink = best_b; }
            else { pr.paper = best_b; pr.ink = best_a; }
            pr.error = best_err;
            pr.weight = npx;
            out[out_i++] = pr;
        }
    }
    return 0;
}
