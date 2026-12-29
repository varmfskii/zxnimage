#include "zxn_internal.h"

void nextpal(pal_t pal, FILE *out)
{
    uint8_t buf[256 * 2];
    size_t len = 0;
    int n = pal.l < 256 ? pal.l : 256;
    if (get_verbose() > 1)
        fprintf(stderr, "nextpal(pal_t: %d, %p)\n", pal.l, (void *)out);
    if (n <= 0 || !pal.dat || !out)
        return;
    if (encode_palette(pal.dat, n, 9, buf, &len) == 0)
        fwrite(buf, 1, len, out);
}
