#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int legacy_banks(const rgb_t *helper, const zxn_pair_t *pairs, int npairs,
                        uint8_t mask, rgba_t *ink_bank, int *ink_n_out,
                        rgba_t *paper_bank, int *paper_n_out)
{
    int n_ink, n_pap;
    zxn_ulanext_tier(mask, &n_ink, &n_pap);
    /* pixel frequency in first-appearance order */
    rgba_t px_colors[512];
    double px_counts[512];
    int npx_colors = 0;
    size_t npx = (size_t)helper->x * (size_t)helper->y;
    for (size_t i = 0; i < npx; i++) {
        rgba_t c = zxn_quantize_9bit(helper->dat[0][i]);
        int found = -1;
        for (int k = 0; k < npx_colors; k++)
            if (px_colors[k].p[R] == c.p[R] && px_colors[k].p[G] == c.p[G] && px_colors[k].p[B] == c.p[B]) { found = k; break; }
        if (found < 0) {
            px_colors[npx_colors] = c;
            px_counts[npx_colors] = 1.0;
            npx_colors++;
        } else {
            px_counts[found] += 1.0;
        }
    }
    rgba_t paper_keys[512], ink_keys[512];
    double paper_scores[512], ink_scores[512];
    int npk = 0, nik = 0;
    for (int i = 0; i < npairs; i++) {
        rgba_t pc = pairs[i].paper, ic = pairs[i].ink;
        int found = -1;
        for (int k = 0; k < npk; k++)
            if (paper_keys[k].p[R] == pc.p[R] && paper_keys[k].p[G] == pc.p[G] && paper_keys[k].p[B] == pc.p[B]) { found = k; break; }
        if (found < 0) { paper_keys[npk] = pc; paper_scores[npk] = 0; found = npk++; }
        paper_scores[found] += (double)pairs[i].weight;
        found = -1;
        for (int k = 0; k < nik; k++)
            if (ink_keys[k].p[R] == ic.p[R] && ink_keys[k].p[G] == ic.p[G] && ink_keys[k].p[B] == ic.p[B]) { found = k; break; }
        if (found < 0) { ink_keys[nik] = ic; ink_scores[nik] = 0; found = nik++; }
        ink_scores[found] += (double)pairs[i].weight;
    }
    int porder[512], iorder[512], aorder[512];
    for (int i = 0; i < npk; i++) porder[i] = i;
    for (int i = 1; i < npk; i++) {
        int cur = porder[i], j = i;
        while (j > 0 && paper_scores[porder[j - 1]] < paper_scores[cur]) { porder[j] = porder[j - 1]; j--; }
        porder[j] = cur;
    }
    for (int i = 0; i < nik; i++) iorder[i] = i;
    for (int i = 1; i < nik; i++) {
        int cur = iorder[i], j = i;
        while (j > 0 && ink_scores[iorder[j - 1]] < ink_scores[cur]) { iorder[j] = iorder[j - 1]; j--; }
        iorder[j] = cur;
    }
    for (int i = 0; i < npx_colors; i++) aorder[i] = i;
    for (int i = 1; i < npx_colors; i++) {
        int cur = aorder[i], j = i;
        while (j > 0 && px_counts[aorder[j - 1]] < px_counts[cur]) { aorder[j] = aorder[j - 1]; j--; }
        aorder[j] = cur;
    }
    rgba_t ranked_papers[512], ranked_inks[512], ranked_all[512];
    for (int i = 0; i < npk; i++) ranked_papers[i] = paper_keys[porder[i]];
    for (int i = 0; i < nik; i++) ranked_inks[i] = ink_keys[iorder[i]];
    for (int i = 0; i < npx_colors; i++) ranked_all[i] = px_colors[aorder[i]];

    if (mask == 0xFF) {
        int in = 0;
        int limit = 256;
        legacy_extend_unique(ink_bank, &in, limit, ranked_inks, nik);
        legacy_extend_unique(ink_bank, &in, limit, ranked_all, npx_colors);
        rgba_t black = {.p = {0, 0, 0, 255}};
        legacy_extend_unique(ink_bank, &in, limit, &black, 1);
        while (in < limit) ink_bank[in++] = (rgba_t){.p = {0, 0, 0, 255}};
        rgba_t sp = npk > 0 ? ranked_papers[0] : (rgba_t){.p = {0, 0, 0, 255}};
        paper_bank[0] = zxn_quantize_8bit(sp);
        *ink_n_out = 256;
        *paper_n_out = 1;
        return 0;
    }
    rgba_t black = {.p = {0, 0, 0, 255}};
    int in = 0;
    legacy_extend_unique(ink_bank, &in, n_ink, ranked_inks, nik);
    legacy_extend_unique(ink_bank, &in, n_ink, ranked_all, npx_colors);
    legacy_extend_unique(ink_bank, &in, n_ink, &black, 1);
    while (in < n_ink) ink_bank[in++] = (rgba_t){.p = {0, 0, 0, 255}};
    int pn = 0;
    legacy_extend_unique(paper_bank, &pn, n_pap, ranked_papers, npk);
    legacy_extend_unique(paper_bank, &pn, n_pap, ranked_all, npx_colors);
    legacy_extend_unique(paper_bank, &pn, n_pap, &black, 1);
    while (pn < n_pap) paper_bank[pn++] = (rgba_t){.p = {0, 0, 0, 255}};
    *ink_n_out = n_ink;
    *paper_n_out = n_pap;
    return 0;
}
