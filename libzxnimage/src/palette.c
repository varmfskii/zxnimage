#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void zxn_classic_16_palette(zxn_rgb_t out[16], zxn_rgb_t bright_black)
{
    static const zxn_rgb_t p[16] = {
        {0, 0, 0},       {0, 0, 215},     {215, 0, 0},     {215, 0, 215},
        {0, 215, 0},     {0, 215, 215},   {215, 215, 0},   {215, 215, 215},
        {0, 0, 0},       {0, 0, 255},     {255, 0, 0},     {255, 0, 255},
        {0, 255, 0},     {0, 255, 255},   {255, 255, 0},   {255, 255, 255}
    };
    memcpy(out, p, sizeof(p));
    out[8] = bright_black;
}

/* --------------------------------------------------------- median cut ---- */

typedef struct {
    zxn_rgb_t rgb;
    uint32_t w;
    int ord;
} mitem_t;

typedef struct {
    int start, end;
} mbox_t;

static zxn_rgb_t idx9_rgb(uint16_t idx)
{
    zxn_rgb_t c;
    c.r = zxn_expand3((uint8_t)((idx >> 6) & 7u));
    c.g = zxn_expand3((uint8_t)((idx >> 3) & 7u));
    c.b = zxn_expand3((uint8_t)(idx & 7u));
    return c;
}

/* Build weighted 9-bit colour items in first-appearance order. */
static int build_items_9bit(const zxn_image_t *img, mitem_t *items)
{
    uint32_t counts[512];
    int seen[512];
    int order[512];
    int n = 0;
    memset(counts, 0, sizeof(counts));
    memset(seen, 0, sizeof(seen));
    if (!img || !img->px || img->w <= 0 || img->h <= 0)
        return 0;
    size_t total = (size_t)img->w * (size_t)img->h;
    for (size_t i = 0; i < total; i++) {
        zxn_rgb_t c = img->px[i];
        uint16_t idx = (uint16_t)((zxn_q3(c.r) << 6) | (zxn_q3(c.g) << 3) | zxn_q3(c.b));
        counts[idx]++;
        if (!seen[idx]) {
            seen[idx] = 1;
            order[n++] = idx;
        }
    }
    for (int i = 0; i < n; i++) {
        items[i].rgb = idx9_rgb((uint16_t)order[i]);
        items[i].w = counts[order[i]];
        items[i].ord = i;
    }
    return n;
}

static void sort_items_channel(mitem_t *items, int start, int end, int ch, mitem_t *tmp)
{
    int n = end - start;
    if (n <= 1)
        return;
    int mid = n / 2;
    sort_items_channel(items, start, start + mid, ch, tmp);
    sort_items_channel(items, start + mid, end, ch, tmp);
    int i = start, j = start + mid, k = 0;
    while (i < start + mid && j < end) {
        uint8_t vi = ch == 0 ? items[i].rgb.r : (ch == 1 ? items[i].rgb.g : items[i].rgb.b);
        uint8_t vj = ch == 0 ? items[j].rgb.r : (ch == 1 ? items[j].rgb.g : items[j].rgb.b);
        if (vi <= vj)
            tmp[k++] = items[i++];
        else
            tmp[k++] = items[j++];
    }
    while (i < start + mid) tmp[k++] = items[i++];
    while (j < end) tmp[k++] = items[j++];
    for (int t = 0; t < n; t++)
        items[start + t] = tmp[t];
}

static int median_cut_buckets(mitem_t *items, int n_items, int target, mbox_t *boxes)
{
    int n_boxes = 1;
    mitem_t tmp[512];
    if (target <= 0 || n_items <= 0)
        return 0;
    if (target > 257) target = 257;
    boxes[0].start = 0;
    boxes[0].end = n_items;
    while (n_boxes < target) {
        int best_i = -1, best_span = -1, best_ch = 0;
        for (int b = 0; b < n_boxes; b++) {
            int s = boxes[b].start, e = boxes[b].end;
            if (e - s < 2)
                continue;
            uint8_t minv[3] = {255, 255, 255}, maxv[3] = {0, 0, 0};
            for (int k = s; k < e; k++) {
                uint8_t vals[3] = {items[k].rgb.r, items[k].rgb.g, items[k].rgb.b};
                for (int c = 0; c < 3; c++) {
                    if (vals[c] < minv[c]) minv[c] = vals[c];
                    if (vals[c] > maxv[c]) maxv[c] = vals[c];
                }
            }
            int span = maxv[0] - minv[0];
            int ch = 0;
            if (maxv[1] - minv[1] > span) { span = maxv[1] - minv[1]; ch = 1; }
            if (maxv[2] - minv[2] > span) { span = maxv[2] - minv[2]; ch = 2; }
            if (span > best_span) {
                best_span = span;
                best_i = b;
                best_ch = ch;
            }
        }
        if (best_i < 0 || best_span <= 0)
            break;
        mbox_t box = boxes[best_i];
        /* pop box: shift later boxes left */
        for (int b = best_i; b < n_boxes - 1; b++)
            boxes[b] = boxes[b + 1];
        n_boxes--;

        int s = box.start, e = box.end;
        uint8_t minv[3] = {255, 255, 255}, maxv[3] = {0, 0, 0};
        for (int k = s; k < e; k++) {
            uint8_t vals[3] = {items[k].rgb.r, items[k].rgb.g, items[k].rgb.b};
            for (int c = 0; c < 3; c++) {
                if (vals[c] < minv[c]) minv[c] = vals[c];
                if (vals[c] > maxv[c]) maxv[c] = vals[c];
            }
        }
        int r_span = maxv[0] - minv[0];
        int g_span = maxv[1] - minv[1];
        int b_span = maxv[2] - minv[2];
        int ch;
        if (r_span >= g_span && r_span >= b_span) ch = 0;
        else if (g_span >= r_span && g_span >= b_span) ch = 1;
        else ch = 2;
        (void)best_ch;
        sort_items_channel(items, s, e, ch, tmp);
        double total_w = 0.0;
        for (int k = s; k < e; k++)
            total_w += (double)items[k].w;
        double half_w = total_w / 2.0;
        double acc = 0.0;
        int split_at = 1;
        for (int k = s; k < e - 1; k++) {
            acc += (double)items[k].w;
            if (acc >= half_w) {
                split_at = k + 1 - s;
                break;
            }
        }
        boxes[n_boxes].start = s;
        boxes[n_boxes].end = s + split_at;
        n_boxes++;
        boxes[n_boxes].start = s + split_at;
        boxes[n_boxes].end = e;
        n_boxes++;
    }
    return n_boxes;
}

static zxn_rgb_t bucket_centroid_9bit(const mitem_t *items, int s, int e)
{
    double w_sum = 0.0;
    double a[3] = {0.0, 0.0, 0.0};
    for (int k = s; k < e; k++) {
        w_sum += (double)items[k].w;
        a[0] += (double)items[k].rgb.r * (double)items[k].w;
        a[1] += (double)items[k].rgb.g * (double)items[k].w;
        a[2] += (double)items[k].rgb.b * (double)items[k].w;
    }
    if (w_sum <= 0.0)
        return items[s].rgb;
    zxn_rgb_t c;
    c.r = (uint8_t)rint(a[0] / w_sum);
    c.g = (uint8_t)rint(a[1] / w_sum);
    c.b = (uint8_t)rint(a[2] / w_sum);
    return zxn_quantize_9bit(c);
}

static int rgb_in_list(const zxn_rgb_t *list, int n, zxn_rgb_t c)
{
    for (int i = 0; i < n; i++)
        if (list[i].r == c.r && list[i].g == c.g && list[i].b == c.b)
            return 1;
    return 0;
}

static int build_ranked_items(const mitem_t *items, int n, int *order)
{
    for (int i = 0; i < n; i++)
        order[i] = i;
    /* stable insertion sort descending by weight */
    for (int i = 1; i < n; i++) {
        int cur = order[i];
        int j = i;
        while (j > 0 && items[order[j - 1]].w < items[cur].w) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    return n;
}

int zxn_build_indexed_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n)
{
    int count = size;
    mitem_t items[512];
    int order[512];
    int n;
    if (count < 2) count = 2;
    if (count > ZXN_MAX_ULA_ENTRIES) count = ZXN_MAX_ULA_ENTRIES;
    if (!out || !out_n) return -1;
    n = build_items_9bit(img, items);
    build_ranked_items(items, n, order);
    int pn = 0;
    for (int i = 0; i < n && pn < count; i++) {
        zxn_rgb_t c = items[order[i]].rgb;
        if (!rgb_in_list(out, pn, c))
            out[pn++] = c;
    }
    while (pn < count)
        out[pn++] = (zxn_rgb_t){0, 0, 0};
    *out_n = pn;
    return 0;
}

int zxn_build_nodither_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n)
{
    int count = size;
    mitem_t items[512];
    mbox_t boxes[512];
    int order[512];
    if (!out || !out_n) return -1;
    if (count < 2) count = 2;
    if (count > ZXN_MAX_PALETTE_COLORS) count = ZXN_MAX_PALETTE_COLORS;
    int n = build_items_9bit(img, items);
    if (n == 0) {
        for (int i = 0; i < count; i++) out[i] = (zxn_rgb_t){0, 0, 0};
        *out_n = count;
        return 0;
    }
    int nb = median_cut_buckets(items, n, count, boxes);
    int pn = 0;
    for (int b = 0; b < nb && pn < count; b++) {
        zxn_rgb_t c = bucket_centroid_9bit(items, boxes[b].start, boxes[b].end);
        if (!rgb_in_list(out, pn, c))
            out[pn++] = c;
    }
    if (pn < count) {
        build_ranked_items(items, n, order);
        for (int i = 0; i < n && pn < count; i++) {
            zxn_rgb_t c = items[order[i]].rgb;
            if (!rgb_in_list(out, pn, c))
                out[pn++] = c;
        }
    }
    while (pn < count)
        out[pn++] = (zxn_rgb_t){0, 0, 0};
    *out_n = pn;
    return 0;
}

int zxn_build_corner_mediancut_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n)
{
    int count = size;
    mitem_t items[512];
    mbox_t boxes[512];
    int order[512];
    if (!out || !out_n) return -1;
    if (count < 2) count = 2;
    if (count > ZXN_MAX_PALETTE_COLORS) count = ZXN_MAX_PALETTE_COLORS;
    int n = build_items_9bit(img, items);
    if (n == 0) {
        for (int i = 0; i < count; i++) out[i] = (zxn_rgb_t){0, 0, 0};
        *out_n = count;
        return 0;
    }
    int minv[3] = {255, 255, 255}, maxv[3] = {0, 0, 0};
    for (int i = 0; i < n; i++) {
        int vals[3] = {items[i].rgb.r, items[i].rgb.g, items[i].rgb.b};
        for (int c = 0; c < 3; c++) {
            if (vals[c] < minv[c]) minv[c] = vals[c];
            if (vals[c] > maxv[c]) maxv[c] = vals[c];
        }
    }
    static const int corner_order[8][3] = {
        {0, 0, 0}, {1, 1, 1}, {1, 0, 0}, {0, 1, 0},
        {0, 0, 1}, {1, 1, 0}, {1, 0, 1}, {0, 1, 1}
    };
    int pn = 0;
    int max_corners = count < 8 ? count : 8;
    for (int ci = 0; ci < 8 && pn < max_corners; ci++) {
        zxn_rgb_t target;
        target.r = (uint8_t)(corner_order[ci][0] ? maxv[0] : minv[0]);
        target.g = (uint8_t)(corner_order[ci][1] ? maxv[1] : minv[1]);
        target.b = (uint8_t)(corner_order[ci][2] ? maxv[2] : minv[2]);
        int best = 0;
        long best_d = -1;
        for (int i = 0; i < n; i++) {
            long dr = (long)items[i].rgb.r - target.r;
            long dg = (long)items[i].rgb.g - target.g;
            long db = (long)items[i].rgb.b - target.b;
            long d = dr * dr + dg * dg + db * db;
            if (best_d < 0 || d < best_d) {
                best_d = d;
                best = i;
            }
        }
        zxn_rgb_t c = items[best].rgb;
        if (!rgb_in_list(out, pn, c))
            out[pn++] = c;
    }
    int remaining = count - pn;
    if (remaining > 0) {
        int nb = median_cut_buckets(items, n, remaining, boxes);
        for (int b = 0; b < nb && pn < count; b++) {
            zxn_rgb_t c = bucket_centroid_9bit(items, boxes[b].start, boxes[b].end);
            if (!rgb_in_list(out, pn, c))
                out[pn++] = c;
        }
    }
    if (pn < count) {
        build_ranked_items(items, n, order);
        for (int i = 0; i < n && pn < count; i++) {
            zxn_rgb_t c = items[order[i]].rgb;
            if (!rgb_in_list(out, pn, c))
                out[pn++] = c;
        }
    }
    while (pn < count)
        out[pn++] = (zxn_rgb_t){0, 0, 0};
    *out_n = pn;
    return 0;
}

/* ----------------------------------------------------------- k-means ---- */

static int region_argmin(const double *row, int n)
{
    int best = 0;
    double bd = row[0];
    for (int i = 1; i < n; i++) {
        if (row[i] < bd) {
            bd = row[i];
            best = i;
        }
    }
    return best;
}

int zxn_build_kmeans_palette(const zxn_image_t *img, int size, int bits,
                             zxn_metric_t metric, double weight_power,
                             unsigned seed, zxn_rgb_t *out, int *out_n)
{
    zxn_rgb_t grid[ZXN_MAX_GRID];
    double w[ZXN_MAX_GRID];
    int present[ZXN_MAX_GRID], P = 0;
    double *d = NULL;
    double *wp = NULL;
    int k, g = zxn_grid_size(bits);
    int centers[ZXN_MAX_GRID], best_centers[ZXN_MAX_GRID];
    int best_n = 0;
    double best_cost = DBL_MAX;
    if (!out || !out_n || !zxn_metric_valid(metric) || (bits != 8 && bits != 9) ||
        !isfinite(weight_power))
        return -1;
    if (size < 1 || size > ZXN_MAX_ULA_ENTRIES)
        return -1;
    zxn_make_grid(bits, grid);
    zxn_grid_histogram(img, bits, w);
    for (int i = 0; i < g; i++)
        if (w[i] > 0.0)
            present[P++] = i;
    if (P == 0) {
        *out_n = 0;
        return 0;
    }
    d = malloc((size_t)g * (size_t)g * sizeof(*d));
    wp = malloc((size_t)P * sizeof(*wp));
    if (!d || !wp) { free(d); free(wp); return -1; }
    if (zxn_distance_matrix(grid, g, metric, d) != 0) {
        free(d); free(wp);
        return -1;
    }
    for (int p = 0; p < P; p++)
        wp[p] = pow(w[present[p]], weight_power);
    k = size < P ? size : P;

    zxn_rng_t rng;
    zxn_rng_seed(&rng, seed);
    for (int restart = 0; restart < 6; restart++) {
        int nc = 0;
        double dmin[ZXN_MAX_GRID];
        /* kmeans++ seeding */
        {
            double prob[ZXN_MAX_GRID];
            double total = 0.0;
            for (int p = 0; p < P; p++) total += wp[p];
            if (total <= 0.0) {
                for (int p = 0; p < P; p++) prob[p] = 1.0 / (double)P;
            } else {
                for (int p = 0; p < P; p++) prob[p] = wp[p] / total;
            }
            int first = zxn_rng_weighted(&rng, prob, P);
            centers[nc++] = present[first];
            for (int p = 0; p < P; p++)
                dmin[p] = d[(size_t)present[p] * (size_t)g + (size_t)centers[0]];
        }
        while (nc < k) {
            double prob[ZXN_MAX_GRID];
            double total = 0.0;
            for (int p = 0; p < P; p++) {
                prob[p] = wp[p] * dmin[p];
                total += prob[p];
            }
            if (total <= 0.0)
                break;
            for (int p = 0; p < P; p++) prob[p] /= total;
            int idx = zxn_rng_weighted(&rng, prob, P);
            if (idx < 0) break;
            int nxt = present[idx];
            centers[nc++] = nxt;
            for (int p = 0; p < P; p++) {
                double dd = d[(size_t)present[p] * (size_t)g + (size_t)nxt];
                if (dd < dmin[p]) dmin[p] = dd;
            }
        }
        while (nc < k) {
            int idx = nc < P ? nc : P - 1;
            centers[nc] = present[idx];
            nc++;
        }
        /* Lloyd iterations with medoid update */
        for (int it = 0; it < 60; it++) {
            int assign[ZXN_MAX_GRID];
            for (int p = 0; p < P; p++) {
                const double *row = d + (size_t)present[p] * (size_t)g;
                int best = 0;
                double bd = row[centers[0]];
                for (int c = 1; c < nc; c++) {
                    double dd = row[centers[c]];
                    if (dd < bd) { bd = dd; best = c; }
                }
                assign[p] = best;
            }
            /* fix duplicate / empty clusters */
            {
                int used[ZXN_MAX_GRID];
                memset(used, 0, sizeof(int) * (size_t)g);
                int bad[ZXN_MAX_GRID], nbad = 0;
                int empty[ZXN_MAX_GRID];
                memset(empty, 0, sizeof(empty));
                for (int p = 0; p < P; p++) empty[assign[p]] = 1;
                for (int c = 0; c < nc; c++) {
                    if (used[centers[c]] || !empty[c])
                        bad[nbad++] = c;
                    else
                        used[centers[c]] = 1;
                }
                if (nbad > 0) {
                    double err[ZXN_MAX_GRID];
                    for (int p = 0; p < P; p++) {
                        const double *row = d + (size_t)present[p] * (size_t)g;
                        double mn = row[centers[0]];
                        for (int c = 1; c < nc; c++)
                            if (row[centers[c]] < mn) mn = row[centers[c]];
                        err[p] = wp[p] * mn;
                    }
                    for (int b = 0; b < nbad; b++) {
                        int c = bad[b];
                        for (int p = 0; p < P; p++) {
                            int j = -1;
                            double best = -1.0;
                            for (int t = 0; t < P; t++) {
                                if (err[t] > best) { best = err[t]; j = t; }
                            }
                            if (j < 0) break;
                            err[j] = -1.0;
                            int cand = present[j];
                            if (!used[cand]) {
                                centers[c] = cand;
                                used[cand] = 1;
                                break;
                            }
                        }
                    }
                    for (int p = 0; p < P; p++) {
                        const double *row = d + (size_t)present[p] * (size_t)g;
                        int best = 0;
                        double bd = row[centers[0]];
                        for (int c = 1; c < nc; c++) {
                            double dd = row[centers[c]];
                            if (dd < bd) { bd = dd; best = c; }
                        }
                        assign[p] = best;
                    }
                }
            }
            int newc[ZXN_MAX_GRID];
            memcpy(newc, centers, sizeof(int) * (size_t)nc);
            for (int c = 0; c < nc; c++) {
                double cost[ZXN_MAX_GRID];
                int any = 0;
                memset(cost, 0, sizeof(double) * (size_t)g);
                for (int p = 0; p < P; p++) {
                    if (assign[p] != c)
                        continue;
                    any = 1;
                    const double *row = d + (size_t)present[p] * (size_t)g;
                    for (int gg = 0; gg < g; gg++)
                        cost[gg] += wp[p] * row[gg];
                }
                if (any)
                    newc[c] = region_argmin(cost, g);
            }
            int same = 1;
            for (int c = 0; c < nc; c++)
                if (newc[c] != centers[c]) { same = 0; break; }
            memcpy(centers, newc, sizeof(int) * (size_t)nc);
            if (same)
                break;
        }
        double cost = 0.0;
        for (int p = 0; p < P; p++) {
            const double *row = d + (size_t)present[p] * (size_t)g;
            double mn = row[centers[0]];
            for (int c = 1; c < nc; c++)
                if (row[centers[c]] < mn) mn = row[centers[c]];
            cost += wp[p] * mn;
        }
        if (cost < best_cost) {
            best_cost = cost;
            best_n = nc;
            memcpy(best_centers, centers, sizeof(int) * (size_t)nc);
        }
    }
    free(d);
    free(wp);

    /* unique, sort by luma */
    int uniq[ZXN_MAX_GRID], un = 0;
    for (int i = 0; i < best_n; i++) {
        int c = best_centers[i];
        int dup = 0;
        for (int j = 0; j < un; j++)
            if (uniq[j] == c) { dup = 1; break; }
        if (!dup) uniq[un++] = c;
    }
    for (int i = 1; i < un; i++) {
        int cur = uniq[i];
        int j = i;
        while (j > 0 && zxn_luma(grid[uniq[j - 1]]) > zxn_luma(grid[cur])) {
            uniq[j] = uniq[j - 1];
            j--;
        }
        uniq[j] = cur;
    }
    for (int i = 0; i < un; i++)
        out[i] = grid[uniq[i]];
    *out_n = un;
    return 0;
}

/* --------------------------------------------------------------- cube ---- */

static void stable_argsort_int(const int *vals, int n, int *order)
{
    for (int i = 0; i < n; i++) order[i] = i;
    /* merge sort by vals */
    int tmp[ZXN_MAX_GRID];
    for (int width = 1; width < n; width *= 2) {
        for (int i = 0; i < n; i += 2 * width) {
            int l = i, m = i + width < n ? i + width : n, r = i + 2 * width < n ? i + 2 * width : n;
            int a = l, b = m, k = l;
            while (a < m && b < r) {
                if (vals[order[a]] <= vals[order[b]]) tmp[k++] = order[a++];
                else tmp[k++] = order[b++];
            }
            while (a < m) tmp[k++] = order[a++];
            while (b < r) tmp[k++] = order[b++];
        }
        memcpy(order, tmp, sizeof(int) * (size_t)n);
    }
}

int zxn_build_cube_palette(const zxn_image_t *img, int size, int bits,
                           zxn_metric_t metric, double weight_power,
                           unsigned seed, zxn_rgb_t *out, int *out_n)
{
    zxn_rgb_t grid[ZXN_MAX_GRID];
    double w[ZXN_MAX_GRID];
    int present[ZXN_MAX_GRID], P = 0;
    double *d = NULL;
    double *wp = NULL;
    int g = zxn_grid_size(bits);
    if (!out || !out_n || !zxn_metric_valid(metric) || (bits != 8 && bits != 9) ||
        !isfinite(weight_power))
        return -1;
    if (size < 1 || size > ZXN_MAX_ULA_ENTRIES)
        return -1;
    zxn_make_grid(bits, grid);
    zxn_grid_histogram(img, bits, w);
    double wtotal = 0.0;
    for (int i = 0; i < g; i++) {
        wtotal += w[i];
        if (w[i] > 0.0) present[P++] = i;
    }
    if (P == 0) { *out_n = 0; return 0; }
    if (P <= size) {
        int idx[ZXN_MAX_GRID];
        for (int i = 0; i < P; i++) idx[i] = present[i];
        for (int i = 1; i < P; i++) {
            int cur = idx[i];
            int j = i;
            while (j > 0 && zxn_luma(grid[idx[j - 1]]) > zxn_luma(grid[cur])) {
                idx[j] = idx[j - 1];
                j--;
            }
            idx[j] = cur;
        }
        for (int i = 0; i < P; i++) out[i] = grid[idx[i]];
        *out_n = P;
        return 0;
    }
    d = malloc((size_t)g * (size_t)g * sizeof(*d));
    wp = malloc((size_t)P * sizeof(*wp));
    if (!d || !wp) { free(d); free(wp); return -1; }
    if (zxn_distance_matrix(grid, g, metric, d) != 0) {
        free(d); free(wp);
        return -1;
    }
    for (int p = 0; p < P; p++)
        wp[p] = pow(w[present[p]], weight_power);

    /* robust box trim quantiles */
    double trim = 0.005;
    int lo[3], hi[3];
    for (int ch = 0; ch < 3; ch++) {
        int vals[ZXN_MAX_GRID], order[ZXN_MAX_GRID];
        for (int i = 0; i < g; i++)
            vals[i] = ch == 0 ? grid[i].r : (ch == 1 ? grid[i].g : grid[i].b);
        stable_argsort_int(vals, g, order);
        double cum[ZXN_MAX_GRID];
        double acc = 0.0;
        for (int i = 0; i < g; i++) {
            acc += w[order[i]] / wtotal;
            cum[i] = acc;
        }
        int ilo = 0;
        while (ilo < g - 1 && cum[ilo] < trim) ilo++;
        int ihi = 0;
        while (ihi < g - 1 && cum[ihi] < 1.0 - trim) ihi++;
        lo[ch] = vals[order[ilo]];
        hi[ch] = vals[order[ihi]];
    }

    /* solid colours */
    int solid[ZXN_MAX_GRID], nsolid = 0;
    double min_weight = wtotal * 5e-4;
    for (int p = 0; p < P; p++)
        if (w[present[p]] >= min_weight)
            solid[nsolid++] = present[p];
    int *pool = nsolid > 0 ? solid : present;
    int npool = nsolid > 0 ? nsolid : P;

    int corners[8], ncorners = 0;
    for (int ir = 0; ir < 2; ir++) {
        int r = ir ? hi[0] : lo[0];
        for (int ig = 0; ig < 2; ig++) {
            int gg = ig ? hi[1] : lo[1];
            for (int ib = 0; ib < 2; ib++) {
                int b = ib ? hi[2] : lo[2];
                int best = pool[0];
                long best_d = -1;
                for (int k = 0; k < npool; k++) {
                    zxn_rgb_t c = grid[pool[k]];
                    long dr = (long)c.r - r, dg = (long)c.g - gg, db = (long)c.b - b;
                    long dd = dr * dr + dg * dg + db * db;
                    if (best_d < 0 || dd < best_d) { best_d = dd; best = pool[k]; }
                }
                int dup = 0;
                for (int k = 0; k < ncorners; k++)
                    if (corners[k] == best) { dup = 1; break; }
                if (!dup) corners[ncorners++] = best;
            }
        }
    }

    int centers[ZXN_MAX_GRID], nc = 0;
    if (size <= ncorners) {
        centers[nc++] = corners[0];
        while (nc < size) {
            int best = -1;
            double best_dm = -1.0;
            for (int ci = 0; ci < ncorners; ci++) {
                int c = corners[ci];
                double dm = DBL_MAX;
                for (int j = 0; j < nc; j++) {
                    double dd = d[(size_t)c * (size_t)g + (size_t)centers[j]];
                    if (dd < dm) dm = dd;
                }
                if (dm > best_dm) { best_dm = dm; best = c; }
            }
            if (best < 0) break;
            centers[nc++] = best;
        }
    } else {
        for (int i = 0; i < ncorners; i++) centers[nc++] = corners[i];
        double dmin[ZXN_MAX_GRID];
        for (int p = 0; p < P; p++) {
            double mn = DBL_MAX;
            for (int c = 0; c < nc; c++) {
                double dd = d[(size_t)present[p] * (size_t)g + (size_t)centers[c]];
                if (dd < mn) mn = dd;
            }
            dmin[p] = mn;
        }
        zxn_rng_t rng;
        zxn_rng_seed(&rng, seed);
        while (nc < size) {
            double prob[ZXN_MAX_GRID];
            double total = 0.0;
            for (int p = 0; p < P; p++) {
                prob[p] = wp[p] * dmin[p];
                total += prob[p];
            }
            if (total <= 0.0) break;
            for (int p = 0; p < P; p++) prob[p] /= total;
            int idx = zxn_rng_weighted(&rng, prob, P);
            if (idx < 0) break;
            int nxt = present[idx];
            int exists = 0;
            for (int c = 0; c < nc; c++) if (centers[c] == nxt) { exists = 1; break; }
            if (exists) {
                dmin[idx] = 0.0;
                continue;
            }
            centers[nc++] = nxt;
            for (int p = 0; p < P; p++) {
                double dd = d[(size_t)present[p] * (size_t)g + (size_t)nxt];
                if (dd < dmin[p]) dmin[p] = dd;
            }
        }
        int n_fixed = ncorners;
        for (int it = 0; it < 60; it++) {
            int assign[ZXN_MAX_GRID];
            for (int p = 0; p < P; p++) {
                int best = 0;
                double bd = d[(size_t)present[p] * (size_t)g + (size_t)centers[0]];
                for (int c = 1; c < nc; c++) {
                    double dd = d[(size_t)present[p] * (size_t)g + (size_t)centers[c]];
                    if (dd < bd) { bd = dd; best = c; }
                }
                assign[p] = best;
            }
            int newc[ZXN_MAX_GRID];
            memcpy(newc, centers, sizeof(int) * (size_t)nc);
            for (int c = n_fixed; c < nc; c++) {
                double cost[ZXN_MAX_GRID];
                int any = 0;
                for (int gg = 0; gg < g; gg++) cost[gg] = 0.0;
                for (int p = 0; p < P; p++) {
                    if (assign[p] != c) continue;
                    any = 1;
                    for (int gg = 0; gg < g; gg++)
                        cost[gg] += wp[p] * d[(size_t)present[p] * (size_t)g + (size_t)gg];
                }
                if (!any) continue;
                for (int j = 0; j < nc; j++) {
                    if (j != c) cost[newc[j]] = DBL_MAX;
                }
                int best = 0;
                for (int gg = 1; gg < g; gg++)
                    if (cost[gg] < cost[best]) best = gg;
                newc[c] = best;
            }
            int same = 1;
            for (int c = 0; c < nc; c++)
                if (newc[c] != centers[c]) { same = 0; break; }
            memcpy(centers, newc, sizeof(int) * (size_t)nc);
            if (same) break;
        }
    }

    int uniq[ZXN_MAX_GRID], un = 0;
    for (int i = 0; i < nc; i++) {
        int dup = 0;
        for (int j = 0; j < un; j++) if (uniq[j] == centers[i]) { dup = 1; break; }
        if (!dup) uniq[un++] = centers[i];
    }
    for (int i = 1; i < un; i++) {
        int cur = uniq[i];
        int j = i;
        while (j > 0 && zxn_luma(grid[uniq[j - 1]]) > zxn_luma(grid[cur])) {
            uniq[j] = uniq[j - 1];
            j--;
        }
        uniq[j] = cur;
    }
    int maxout = size < ZXN_MAX_ULA_ENTRIES ? size : ZXN_MAX_ULA_ENTRIES;
    if (un > maxout) un = maxout;
    for (int i = 0; i < un; i++) out[i] = grid[uniq[i]];
    *out_n = un;
    free(d);
    free(wp);
    return 0;
}

/* --------------------------------------------------- options / chooser ---- */

void zxn_palette_options_default(zxn_palette_options_t *opt)
{
    if (!opt) return;
    memset(opt, 0, sizeof(*opt));
    opt->size = 16;
    opt->ulanext_mask = 0;
    opt->mode = "scr";
    opt->bits = 9;
    opt->dither = "bayer";
    opt->method = ZXN_METHOD_AUTO;
    opt->metric = ZXN_METRIC_OKLAB;
    opt->beta = 0.25;
    opt->weight_power = 0.0;
    opt->seed = 0;
    opt->pixel_iters = 6;
    opt->exhaustive_paper = 1;
    opt->paper_shortlist = 16;
    opt->assign = 1;
    opt->bank_weight_power = 1.0;
    opt->bank_min_share = 0.0;
}

static const char *method_name(zxn_method_t m)
{
    switch (m) {
    case ZXN_METHOD_LEGACY: return "legacy";
    case ZXN_METHOD_KMEANS: return "kmeans";
    case ZXN_METHOD_CUBE: return "cube";
    case ZXN_METHOD_GRID: return "grid";
    case ZXN_METHOD_PAIR: return "pair";
    case ZXN_METHOD_PIXEL: return "pixel";
    case ZXN_METHOD_INDEPENDENT: return "independent";
    case ZXN_METHOD_PAPER: return "paper";
    default: return "auto";
    }
}

static int method_valid_simple(zxn_method_t m)
{
    return m == ZXN_METHOD_AUTO || m == ZXN_METHOD_LEGACY ||
           m == ZXN_METHOD_KMEANS || m == ZXN_METHOD_CUBE;
}

static int method_valid_banks(zxn_method_t m)
{
    return m == ZXN_METHOD_AUTO || m == ZXN_METHOD_LEGACY ||
           m == ZXN_METHOD_PAIR || m == ZXN_METHOD_PIXEL ||
           m == ZXN_METHOD_INDEPENDENT || m == ZXN_METHOD_PAPER;
}

const char *zxn_palette_resolve_method(const zxn_palette_options_t *opt)
{
    const char *d;
    if (!opt)
        return NULL;
    if (opt->bits != 8 && opt->bits != 9)
        return NULL;
    if (!zxn_metric_valid(opt->metric))
        return NULL;
    if (!isfinite(opt->beta) || !isfinite(opt->weight_power) ||
        !isfinite(opt->bank_weight_power) || !isfinite(opt->bank_min_share))
        return NULL;
    d = zxn_dither_canonical(opt->dither);
    if (!d)
        return NULL;
    if (opt->bank_weight_power <= 0.0)
        return NULL;
    if (opt->bank_min_share < 0.0 || opt->bank_min_share > 0.5)
        return NULL;
    if (opt->ulanext_mask < 0 || opt->ulanext_mask > 0xFF)
        return NULL;
    if (opt->ulanext_mask == 0) {
        if (opt->size < 2 || opt->size > 256)
            return NULL;
        if (!method_valid_simple(opt->method))
            return NULL;
        if (opt->method != ZXN_METHOD_AUTO)
            return method_name(opt->method);
        if (opt->size >= zxn_grid_size(opt->bits))
            return "grid";
        return zxn_dither_classify(d) == 2 ? "cube" : "kmeans";
    } else {
        int n_ink, n_pap;
        if (zxn_ulanext_tier((uint8_t)opt->ulanext_mask, &n_ink, &n_pap) != 0)
            return NULL;
        if (!zxn_mode_valid(opt->mode))
            return NULL;
        if (!method_valid_banks(opt->method))
            return NULL;
        if (opt->method == ZXN_METHOD_PAPER && opt->ulanext_mask != 0xFF)
            return NULL;
        if (opt->method != ZXN_METHOD_AUTO)
            return method_name(opt->method);
        return opt->ulanext_mask == 0xFF ? "paper" : "pair";
    }
}

void zxn_palette_result_free(zxn_palette_result_t *r)
{
    if (!r) return;
    free(r->attributes);
    r->attributes = NULL;
}

static void pad_palette(zxn_rgb_t *pal, int *pn, int size, char *note)
{
    if (*pn < size) {
        if (note)
            snprintf(note, 160, "image supports only %d distinct colours; padded to %d with black",
                     *pn, size);
        while (*pn < size)
            pal[(*pn)++] = (zxn_rgb_t){0, 0, 0};
    }
}

int zxn_choose_palette(const zxn_image_t *img, const zxn_palette_options_t *opt_in,
                       zxn_palette_result_t *out)
{
    zxn_palette_options_t defopt;
    const zxn_palette_options_t *opt = opt_in;
    const char *method;
    if (!out)
        return -1;
    memset(out, 0, sizeof(*out));
    if (!opt) {
        zxn_palette_options_default(&defopt);
        opt = &defopt;
    }
    if (!img || !img->px || img->w <= 0 || img->h <= 0)
        return -1;
    method = zxn_palette_resolve_method(opt);
    if (!method)
        return -1;
    snprintf(out->method, sizeof(out->method), "%s", method);

    if (opt->ulanext_mask == 0) {
        zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
        int pn = 0;
        const char *d = zxn_dither_canonical(opt->dither);
        if (strcmp(method, "grid") == 0) {
            zxn_rgb_t grid[ZXN_MAX_GRID];
            int g = zxn_grid_size(opt->bits);
            zxn_make_grid(opt->bits, grid);
            for (int i = 1; i < g; i++) {
                zxn_rgb_t cur = grid[i];
                int j = i;
                while (j > 0 && zxn_luma(grid[j - 1]) > zxn_luma(cur)) {
                    grid[j] = grid[j - 1];
                    j--;
                }
                grid[j] = cur;
            }
            pn = g < opt->size ? g : opt->size;
            for (int i = 0; i < pn; i++) pal[i] = grid[i];
            snprintf(out->note, sizeof(out->note),
                     "requested size covers the whole colour grid; returning the grid");
        } else if (strcmp(method, "legacy") == 0) {
            int n = 0;
            if (strcmp(d, "none") == 0) {
                if (zxn_build_nodither_palette(img, opt->size, pal, &n) != 0)
                    return -1;
            } else if (opt->size > 8) {
                if (zxn_build_corner_mediancut_palette(img, opt->size, pal, &n) != 0)
                    return -1;
            } else {
                if (zxn_build_indexed_palette(img, opt->size, pal, &n) != 0)
                    return -1;
            }
            if (opt->bits == 8) {
                for (int i = 0; i < n; i++)
                    pal[i] = zxn_quantize_8bit(pal[i]);
            }
            pn = n;
        } else if (strcmp(method, "kmeans") == 0) {
            double power = opt->weight_power > 0.0 ? opt->weight_power : 1.0;
            if (zxn_build_kmeans_palette(img, opt->size, opt->bits, opt->metric,
                                         power, opt->seed, pal, &pn) != 0)
                return -1;
        } else if (strcmp(method, "cube") == 0) {
            double power = opt->weight_power > 0.0 ? opt->weight_power :
                           (opt->size <= 32 ? 0.5 : 1.0);
            if (zxn_build_cube_palette(img, opt->size, opt->bits, opt->metric,
                                       power, opt->seed, pal, &pn) != 0)
                return -1;
        } else {
            return -1;
        }
        if (pn > opt->size) pn = opt->size;
        pad_palette(pal, &pn, opt->size, out->note);
        out->palette_n = pn;
        memcpy(out->palette, pal, sizeof(zxn_rgb_t) * (size_t)pn);
        return 0;
    }
    return zxn_choose_banks_impl(img, opt, method, out);
}
