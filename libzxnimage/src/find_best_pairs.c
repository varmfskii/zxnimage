#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int find_best_pairs(const rgb_t *helper, int mode_8x1,
                                      zxn_pair_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "find_best_pairs(helper=%p, mode_8x1=%d, out=%p)\n",
                (const void *)helper,
                mode_8x1,
                (const void *)out);
    if (!helper || !helper->dat || !out || helper->x != 256 || helper->y != 192)
        return -1;
    /* frequency in first-appearance order */
    rgba_t freq_colors[512];
    double freq_counts[512];
    int nf = 0;
    for (int y = 0; y < helper->y; y++) {
        for (int x = 0; x < helper->x; x++) {
            rgba_t c = helper->dat[0][(size_t)y * (size_t)helper->x + (size_t)x];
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
    rgba_t top_colors[96];
    for (int i = 0; i < ntop; i++) top_colors[i] = freq_colors[order[i]];
    if (ntop == 0) {
        top_colors[0] = (rgba_t){.p = {0, 0, 0, 255}};
        ntop = 1;
    }

    int by_count = mode_8x1 ? 192 : 24;
    int out_i = 0;
    rgba_t cell_px[64];
    rgba_t local[256];
    for (int by = 0; by < by_count; by++) {
        for (int bx = 0; bx < 32; bx++) {
            int npx = 0;
            if (mode_8x1) {
                int y = by;
                for (int dx = 0; dx < 8; dx++)
                    cell_px[npx++] = helper->dat[0][(size_t)y * 256 + (size_t)(bx * 8 + dx)];
            } else {
                int y0 = by * 8;
                for (int dy = 0; dy < 8; dy++)
                    for (int dx = 0; dx < 8; dx++)
                        cell_px[npx++] = helper->dat[0][(size_t)(y0 + dy) * 256 + (size_t)(bx * 8 + dx)];
            }
            rgba_t uniq[64];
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
            rgba_t best_a = local[0];
            rgba_t best_b = nl > 1 ? local[1] : local[0];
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
            int lum_a = luma(best_a);
            int lum_b = luma(best_b);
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
