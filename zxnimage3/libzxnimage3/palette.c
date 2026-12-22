#include "zxnimage3.h"
#include <stdlib.h>
#include <string.h>

#define HIST8_BINS          256u
#define HIST9_BINS          512u
#define ZXN_MAX_PAL_COLORS  257u
#define ZXN_MAX_ULA_ENTRIES 256u
#define ZXN_PAL_MAX_LEN     2047u

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} rgb8_t;

typedef struct {
    uint16_t idx;
    uint8_t  c0;
    uint8_t  c1;
    uint8_t  c2;
    uint32_t w;
} box_item_t;

typedef struct {
    uint16_t start;
    uint16_t end;
} box_t;

static const rgb8_t CLASSIC_16[16] = {
    {0, 0, 0},       {0, 0, 215},     {215, 0, 0},     {215, 0, 215},
    {0, 215, 0},     {0, 215, 215},   {215, 215, 0},   {215, 215, 215},
    {0, 0, 0},       {0, 0, 255},     {255, 0, 0},     {255, 0, 255},
    {0, 255, 0},     {0, 255, 255},   {255, 255, 0},   {255, 255, 255},
};

static inline uint8_t q3_u8(uint8_t v) {
    uint32_t q = ((uint32_t)v * 7u + 127u) / 255u;
    return (uint8_t)(q > 7u ? 7u : q);
}

static inline uint8_t q2_u8(uint8_t v) {
    uint32_t q = ((uint32_t)v * 3u + 127u) / 255u;
    return (uint8_t)(q > 3u ? 3u : q);
}

static inline uint8_t expand3(uint8_t q3) {
    return (uint8_t)(((uint32_t)q3 * 255u + 3u) / 7u);
}

static inline uint16_t rgb_to_idx9(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)((q3_u8(r) << 6) | (q3_u8(g) << 3) | q3_u8(b));
}

static inline rgb8_t idx9_to_rgb(uint16_t idx) {
    return (rgb8_t){
        expand3((uint8_t)((idx >> 6) & 7u)),
        expand3((uint8_t)((idx >> 3) & 7u)),
        expand3((uint8_t)(idx & 7u)),
    };
}

static inline uint8_t rgb_to_idx8(uint8_t r, uint8_t g, uint8_t b) {
    return (uint8_t)((q3_u8(r) << 5) | (q3_u8(g) << 2) | q2_u8(b));
}

static inline rgb8_t idx8_to_rgb(uint8_t idx) {
    uint8_t r3 = (uint8_t)((idx >> 5) & 7u);
    uint8_t g3 = (uint8_t)((idx >> 2) & 7u);
    uint8_t b2 = (uint8_t)(idx & 3u);
    uint8_t b3 = (uint8_t)((b2 << 1) | (b2 >> 1));
    return (rgb8_t){expand3(r3), expand3(g3), expand3(b3)};
}

static inline rgb8_t quantize_next_8bit_rgb(rgb8_t c) {
    return idx8_to_rgb(rgb_to_idx8(c.r, c.g, c.b));
}

static void build_hist8(rgb_t img, uint32_t hist[HIST8_BINS]) {
    memset(hist, 0, HIST8_BINS * sizeof(hist[0]));
    if (!img.px || img.w <= 0 || img.h <= 0)
        return;

    size_t n = (size_t)img.w * (size_t)img.h;
    for (size_t i = 0; i < n; i++) {
        rgba_t px = img.px[i];
        hist[rgb_to_idx8(px.r, px.g, px.b)]++;
    }
}

static void build_hist9(rgb_t img, uint32_t hist[HIST9_BINS]) {
    memset(hist, 0, HIST9_BINS * sizeof(hist[0]));
    if (!img.px || img.w <= 0 || img.h <= 0)
        return;

    size_t n = (size_t)img.w * (size_t)img.h;
    for (size_t i = 0; i < n; i++) {
        rgba_t px = img.px[i];
        hist[rgb_to_idx9(px.r, px.g, px.b)]++;
    }
}

static void classic_16_entries(rgb8_t out[16], const rgb8_t *bright_black) {
    memcpy(out, CLASSIC_16, sizeof(CLASSIC_16));
    if (bright_black)
        out[8] = *bright_black;
}

static uint8_t resolve_ulanext_mask_c(ulactx_t ula) {
    static const struct {
        uint8_t  mask;
        uint32_t inks;
        uint32_t papers;
    } tiers[] = {
        {0x01u, 2,   128},
        {0x03u, 4,   64},
        {0x07u, 8,   32},
        {0x0Fu, 16,  16},
        {0x1Fu, 32,  8},
        {0x3Fu, 64,  4},
        {0x7Fu, 128, 2},
        {0xFFu, 256, 1},
    };

    if (ula.ink_colors > 0) {
        uint32_t n = 2;
        while (n < ula.ink_colors && n < 256)
            n <<= 1;
        for (size_t i = 0; i < sizeof(tiers) / sizeof(tiers[0]); i++) {
            if (tiers[i].inks == n)
                return tiers[i].mask;
        }
        return 0xFFu;
    }
    if (ula.pap_colors > 0) {
        uint32_t n = 1;
        while (n < ula.pap_colors && n < 128)
            n <<= 1;
        for (size_t i = 0; i < sizeof(tiers) / sizeof(tiers[0]); i++) {
            if (tiers[i].papers == n)
                return tiers[i].mask;
        }
        return 0xFFu;
    }
    return 0x0Fu;
}

static int g_sort_axis = 0;

static int cmp_box_item(const void *a, const void *b) {
    const box_item_t *x = (const box_item_t *)a;
    const box_item_t *y = (const box_item_t *)b;
    int vx = (g_sort_axis == 0) ? x->c0 : (g_sort_axis == 1) ? x->c1 : x->c2;
    int vy = (g_sort_axis == 0) ? y->c0 : (g_sort_axis == 1) ? y->c1 : y->c2;
    if (vx != vy)
        return vx - vy;
    return (int)x->idx - (int)y->idx;
}

static size_t median_cut_bins(const uint32_t *hist, uint16_t n_bins, int is_9bit,
                              size_t target_count, rgb8_t *out) {
    box_item_t items[HIST9_BINS];
    size_t n_items = 0;

    for (uint16_t idx = 0; idx < n_bins; idx++) {
        if (hist[idx] == 0)
            continue;
        uint8_t c0, c1, c2;
        if (is_9bit) {
            c0 = (uint8_t)((idx >> 6) & 7u);
            c1 = (uint8_t)((idx >> 3) & 7u);
            c2 = (uint8_t)(idx & 7u);
        } else {
            c0 = (uint8_t)((idx >> 5) & 7u);
            c1 = (uint8_t)((idx >> 2) & 7u);
            c2 = (uint8_t)(idx & 3u);
        }
        items[n_items++] = (box_item_t){
            .idx = idx,
            .c0  = c0,
            .c1  = c1,
            .c2  = c2,
            .w   = hist[idx],
        };
    }

    if (n_items == 0) {
        out[0] = (rgb8_t){0, 0, 0};
        return 1;
    }

    if (target_count > ZXN_MAX_ULA_ENTRIES)
        target_count = ZXN_MAX_ULA_ENTRIES;

    box_t *boxes = calloc(target_count, sizeof(*boxes));
    if (!boxes) {
        out[0] = is_9bit ? idx9_to_rgb(items[0].idx) : idx8_to_rgb((uint8_t)items[0].idx);
        return 1;
    }

    size_t n_boxes = 1;
    boxes[0] = (box_t){0, (uint16_t)n_items};

    while (n_boxes < target_count) {
        size_t best_i = (size_t)-1;
        int best_span = -1;
        int best_axis = 0;

        for (size_t i = 0; i < n_boxes; i++) {
            uint16_t s = boxes[i].start;
            uint16_t e = boxes[i].end;
            if (e - s < 2)
                continue;

            uint8_t min0 = 7, max0 = 0, min1 = 7, max1 = 0, min2 = 7, max2 = 0;
            for (uint16_t k = s; k < e; k++) {
                if (items[k].c0 < min0) min0 = items[k].c0;
                if (items[k].c0 > max0) max0 = items[k].c0;
                if (items[k].c1 < min1) min1 = items[k].c1;
                if (items[k].c1 > max1) max1 = items[k].c1;
                if (items[k].c2 < min2) min2 = items[k].c2;
                if (items[k].c2 > max2) max2 = items[k].c2;
            }

            int s0 = (int)max0 - (int)min0;
            int s1 = (int)max1 - (int)min1;
            int s2 = (int)max2 - (int)min2;
            int span = s0;
            int axis = 0;
            if (s1 > span) { span = s1; axis = 1; }
            if (s2 > span) { span = s2; axis = 2; }

            if (span > best_span) {
                best_span = span;
                best_i = i;
                best_axis = axis;
            }
        }

        if (best_i == (size_t)-1 || best_span <= 0)
            break;

        box_t b = boxes[best_i];
        g_sort_axis = best_axis;
        qsort(items + b.start, (size_t)(b.end - b.start), sizeof(items[0]), cmp_box_item);

        uint64_t total_w = 0;
        for (uint16_t k = b.start; k < b.end; k++)
            total_w += items[k].w;

        double half_w = (double)total_w * 0.5;
        double acc = 0.0;
        uint16_t split = (uint16_t)(b.start + 1);
        for (uint16_t k = b.start; k < (uint16_t)(b.end - 1); k++) {
            acc += (double)items[k].w;
            if (acc >= half_w) {
                split = (uint16_t)(k + 1);
                break;
            }
        }

        boxes[best_i].end = split;
        boxes[n_boxes++] = (box_t){split, b.end};
    }

    size_t out_n = 0;
    for (size_t i = 0; i < n_boxes && out_n < target_count; i++) {
        uint16_t s = boxes[i].start;
        uint16_t e = boxes[i].end;
        uint64_t w_sum = 0, a0 = 0, a1 = 0, a2 = 0;
        for (uint16_t k = s; k < e; k++) {
            w_sum += items[k].w;
            a0 += (uint64_t)items[k].c0 * items[k].w;
            a1 += (uint64_t)items[k].c1 * items[k].w;
            a2 += (uint64_t)items[k].c2 * items[k].w;
        }
        rgb8_t c;
        if (w_sum > 0) {
            uint8_t q0 = (uint8_t)((a0 + w_sum / 2u) / w_sum);
            uint8_t q1 = (uint8_t)((a1 + w_sum / 2u) / w_sum);
            uint8_t q2 = (uint8_t)((a2 + w_sum / 2u) / w_sum);
            if (is_9bit) {
                c = (rgb8_t){expand3(q0), expand3(q1), expand3(q2)};
            } else {
                uint8_t b3 = (uint8_t)((q2 << 1) | (q2 >> 1));
                c = (rgb8_t){expand3(q0), expand3(q1), expand3(b3)};
            }
        } else {
            c = is_9bit ? idx9_to_rgb(items[s].idx) : idx8_to_rgb((uint8_t)items[s].idx);
        }
        out[out_n++] = c;
    }

    free(boxes);
    return out_n;
}

static void rank_bins_desc(const uint32_t *hist, uint16_t n_bins, uint16_t *ranked) {
    for (uint16_t i = 0; i < n_bins; i++)
        ranked[i] = i;

    for (size_t i = 1; i < n_bins; i++) {
        uint16_t cur = ranked[i];
        size_t j = i;
        while (j > 0) {
            uint16_t prev = ranked[j - 1];
            int swap = (hist[prev] < hist[cur]) || (hist[prev] == hist[cur] && prev > cur);
            if (!swap)
                break;
            ranked[j] = prev;
            j--;
        }
        ranked[j] = cur;
    }
}

static pal_t pal_from_rgb8(const rgb8_t *entries, size_t n, uint16_t type, uint8_t x9bit) {
    pal_t pal = {0};
    if (!entries || n == 0 || n > ZXN_PAL_MAX_LEN)
        return pal;

    pal.dat = calloc(n, sizeof(rgba_t));
    if (!pal.dat)
        return pal;

    pal.l = (uint16_t)n;
    pal.type = type;
    pal.x9bit = x9bit ? 1u : 0u;
    for (size_t i = 0; i < n; i++) {
        rgb8_t c = (type == PAL_TYPE_ULAPLUS) ? quantize_next_8bit_rgb(entries[i]) : entries[i];
        pal.dat[i] = (rgba_t){c.r, c.g, c.b, 255u};
    }
    return pal;
}

pal_t make_ula_pal(rgb_t img, ulactx_t ula) {
    rgb8_t entries[ZXN_MAX_ULA_ENTRIES];
    size_t n = 0;

    rgb8_t base16[16];
    rgb8_t bb;
    const rgb8_t *bb_ptr = NULL;
    if (ula.bright_black) {
        bb = (rgb8_t){ula.bright_black->r, ula.bright_black->g, ula.bright_black->b};
        bb_ptr = &bb;
    }
    classic_16_entries(base16, bb_ptr);
    for (size_t i = 0; i < 16; i++)
        entries[n++] = ula.x9bit ? base16[i] : quantize_next_8bit_rgb(base16[i]);

    rgb8_t cut[ZXN_MAX_ULA_ENTRIES];
    size_t cut_n = 0;
    uint16_t ranked[HIST9_BINS];
    uint16_t n_bins = ula.x9bit ? HIST9_BINS : HIST8_BINS;

    if (ula.x9bit) {
        uint32_t hist9[HIST9_BINS];
        build_hist9(img, hist9);
        cut_n = median_cut_bins(hist9, HIST9_BINS, 1, ZXN_MAX_ULA_ENTRIES, cut);
        rank_bins_desc(hist9, HIST9_BINS, ranked);
        for (size_t i = 0; i < cut_n && n < ZXN_MAX_ULA_ENTRIES; i++) {
            rgb8_t cand = cut[i];
            int dup = 0;
            for (size_t j = 0; j < n; j++) {
                if (entries[j].r == cand.r && entries[j].g == cand.g && entries[j].b == cand.b) {
                    dup = 1;
                    break;
                }
            }
            if (!dup)
                entries[n++] = cand;
        }
        for (size_t i = 0; i < n_bins && n < ZXN_MAX_ULA_ENTRIES; i++) {
            if (hist9[ranked[i]] == 0)
                break;
            rgb8_t cand = idx9_to_rgb(ranked[i]);
            int dup = 0;
            for (size_t j = 0; j < n; j++) {
                if (entries[j].r == cand.r && entries[j].g == cand.g && entries[j].b == cand.b) {
                    dup = 1;
                    break;
                }
            }
            if (!dup)
                entries[n++] = cand;
        }
    } else {
        uint32_t hist8[HIST8_BINS];
        build_hist8(img, hist8);
        cut_n = median_cut_bins(hist8, HIST8_BINS, 0, ZXN_MAX_ULA_ENTRIES, cut);
        rank_bins_desc(hist8, HIST8_BINS, ranked);
        for (size_t i = 0; i < cut_n && n < ZXN_MAX_ULA_ENTRIES; i++) {
            rgb8_t cand = cut[i];
            int dup = 0;
            for (size_t j = 0; j < n; j++) {
                if (entries[j].r == cand.r && entries[j].g == cand.g && entries[j].b == cand.b) {
                    dup = 1;
                    break;
                }
            }
            if (!dup)
                entries[n++] = cand;
        }
        for (size_t i = 0; i < n_bins && n < ZXN_MAX_ULA_ENTRIES; i++) {
            if (hist8[ranked[i]] == 0)
                break;
            rgb8_t cand = idx8_to_rgb((uint8_t)ranked[i]);
            int dup = 0;
            for (size_t j = 0; j < n; j++) {
                if (entries[j].r == cand.r && entries[j].g == cand.g && entries[j].b == cand.b) {
                    dup = 1;
                    break;
                }
            }
            if (!dup)
                entries[n++] = cand;
        }
    }

    while (n < ZXN_MAX_ULA_ENTRIES)
        entries[n++] = (rgb8_t){0, 0, 0};

    return pal_from_rgb8(entries, ZXN_MAX_ULA_ENTRIES, PAL_TYPE_ULA, (uint8_t)ula.x9bit);
}

pal_t make_ulaplus_pal(rgb_t img, ulactx_t ula) {
    (void)ula;
    uint32_t hist8[HIST8_BINS];
    build_hist8(img, hist8);

    uint16_t ranked[HIST8_BINS];
    rank_bins_desc(hist8, HIST8_BINS, ranked);

    rgb8_t entries[64];
    size_t active = 0;
    for (size_t i = 0; i < HIST8_BINS && active < 64; i++) {
        if (hist8[ranked[i]] == 0)
            break;
        entries[active++] = idx8_to_rgb((uint8_t)ranked[i]);
    }
    if (active == 0) {
        for (size_t i = 0; i < 64; i++)
            entries[i] = quantize_next_8bit_rgb(CLASSIC_16[i % 16]);
    } else {
        for (size_t i = active; i < 64; i++)
            entries[i] = entries[i % active];
    }

    return pal_from_rgb8(entries, 64, PAL_TYPE_ULAPLUS, 0);
}

pal_t make_ulanext_pal(rgb_t img, ulactx_t ula) {
    uint8_t mask = resolve_ulanext_mask_c(ula);
    rgb8_t inks[ZXN_MAX_ULA_ENTRIES];
    size_t n_ink = 0;
    rgb8_t shared_paper = {0, 0, 0};

    if (ula.x9bit) {
        uint32_t hist9[HIST9_BINS];
        build_hist9(img, hist9);
        uint16_t ranked[HIST9_BINS];
        rank_bins_desc(hist9, HIST9_BINS, ranked);
        for (size_t i = 0; i < HIST9_BINS && n_ink < ZXN_MAX_ULA_ENTRIES; i++) {
            if (hist9[ranked[i]] == 0)
                break;
            inks[n_ink++] = idx9_to_rgb(ranked[i]);
        }
        if (hist9[ranked[0]] > 0)
            shared_paper = quantize_next_8bit_rgb(idx9_to_rgb(ranked[0]));
    } else {
        uint32_t hist8[HIST8_BINS];
        build_hist8(img, hist8);
        uint16_t ranked[HIST8_BINS];
        rank_bins_desc(hist8, HIST8_BINS, ranked);
        for (size_t i = 0; i < HIST8_BINS && n_ink < ZXN_MAX_ULA_ENTRIES; i++) {
            if (hist8[ranked[i]] == 0)
                break;
            inks[n_ink++] = idx8_to_rgb((uint8_t)ranked[i]);
        }
        if (hist8[ranked[0]] > 0)
            shared_paper = idx8_to_rgb((uint8_t)ranked[0]);
    }

    while (n_ink < ZXN_MAX_ULA_ENTRIES)
        inks[n_ink++] = (rgb8_t){0, 0, 0};

    if (mask == 0xFFu) {
        rgb8_t full[ZXN_MAX_PAL_COLORS];
        memcpy(full, inks, ZXN_MAX_ULA_ENTRIES * sizeof(rgb8_t));
        full[ZXN_MAX_ULA_ENTRIES] = shared_paper;
        pal_t pal = pal_from_rgb8(full, ZXN_MAX_PAL_COLORS, PAL_TYPE_ULANEXT, (uint8_t)ula.x9bit);
        pal.ink = 255;
        pal.paper = 0;
        return pal;
    }

    pal_t pal = pal_from_rgb8(inks, ZXN_MAX_ULA_ENTRIES, PAL_TYPE_ULANEXT, (uint8_t)ula.x9bit);
    pal.ink = (uint8_t)(ula.ink_colors ? (ula.ink_colors - 1u) : 15u);
    pal.paper = (uint8_t)(ula.pap_colors ? (ula.pap_colors - 1u) : 15u);
    return pal;
}
