#include "zxn_internal.h"
#include <string.h>

int build_ulanext(uint8_t mask, const rgba_t *ink_bank, int ink_n,
                                const rgba_t *paper_bank, int paper_n,
                                int bits, uint8_t *out, size_t *out_len)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "build_ulanext(mask=%u, ink_bank=%p, ink_n=%d, paper_bank=%p, paper_n=%d, bits=%d, out=%p, out_len=%p)\n",
                (unsigned)mask,
                (const void *)ink_bank,
                ink_n,
                (const void *)paper_bank,
                paper_n,
                bits,
                (const void *)out,
                (const void *)out_len);
    int n_ink, n_pap;
    if (!out || ulanext_tier(mask, &n_ink, &n_pap) != 0)
        return -1;
    if (bits != 8 && bits != 9)
        return -1;
    if ((n_ink > 0 && (!ink_bank || ink_n <= 0)) || (n_pap > 0 && (!paper_bank || paper_n <= 0)))
        return -1;
    size_t pos = 0;
    out[pos++] = mask;
    for (int i = 0; i < n_ink; i++) {
        rgba_t c = ink_bank[i % ink_n];
        if (bits == 9) {
            uint8_t b0, b1;
            rgb_to_9bit_bytes(c, &b0, &b1);
            out[pos++] = b0;
            out[pos++] = b1;
        } else {
            out[pos++] = rgb_to_8bit_byte(c);
        }
    }
    if (mask == 0xFF) {
        out[pos++] = rgb_to_8bit_byte(paper_bank[0]);
    } else {
        for (int j = 0; j < n_pap; j++) {
            rgba_t c = paper_bank[j % paper_n];
            if (bits == 9) {
                uint8_t b0, b1;
                rgb_to_9bit_bytes(c, &b0, &b1);
                out[pos++] = b0;
                out[pos++] = b1;
            } else {
                out[pos++] = rgb_to_8bit_byte(c);
            }
        }
    }
    if (out_len) *out_len = pos;
    return 0;
}
