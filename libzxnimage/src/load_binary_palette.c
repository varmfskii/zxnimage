#include "conv_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int load_binary_palette(const uint8_t *buf, size_t len, rgba_t *out,
			       int max, int *out_n) {
    /* Raw 9-bit palette: two bytes per color, second byte is 0 or 1. */
    if (len >= 2 && len <= (size_t)max * 2u && len % 2 == 0 &&
	all_bytes_at_most(buf, len, 2, 1)) {
	int n = (int)(len / 2);
	for (int i = 0; i < n; i++)
	    out[i] = zxn_9bit_bytes_to_rgb(buf[2 * i], buf[2 * i + 1]);
	*out_n = n;
	return 0;
    }

    /* Raw RGBA palette: four bytes per color, as used by libzxntools.
     * Require at least four colors so short raw 8-bit palettes are not
     * mistaken for RGBA data. */
    if (len >= 16 && len <= (size_t)max * 4u && len % 4 == 0 &&
	all_bytes_equal(buf, len, 4, 0xff)) {
	int n = (int)(len / 4);
	for (int i = 0; i < n; i++) {
	    out[i].p[R] = buf[4 * i];
	    out[i].p[G] = buf[4 * i + 1];
	    out[i].p[B] = buf[4 * i + 2];
	    out[i].p[A] = buf[4 * i + 3];
	}
	*out_n = n;
	return 0;
    }

    /* Raw 8-bit palette: one byte per color. */
    if (len >= 1 && len <= (size_t)max) {
	int n = (int)len;
	for (int i = 0; i < n; i++)
	    out[i] = zxn_8bit_byte_to_rgb(buf[i]);
	*out_n = n;
	return 0;
    }
    return -1;
}
