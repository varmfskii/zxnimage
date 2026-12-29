#include "conv_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int conv_palette_load(const char *path, rgba_t *out, int max, int *out_n) {
    if (get_verbose() > 1)
        fprintf(stderr,
                "conv_palette_load(path=%s, out=%p, max=%d, out_n=%p)\n",
                path ? path : "(null)",
                (const void *)out,
                max,
                (const void *)out_n);
    if (!path || !out || !out_n || max < 1)
	return -1;
    FILE *fp = fopen(path, "rb");
    if (!fp) {
	fprintf(stderr, "cannot open palette file: %s\n", path);
	return -1;
    }

    size_t cap = (size_t)max * 4u + 1u;
    uint8_t *buf = malloc(cap);
    if (!buf) {
	fclose(fp);
	return -1;
    }
    size_t len = fread(buf, 1, cap, fp);
    int bad = ferror(fp) || len == 0 || len > (size_t)max * 4u;
    fclose(fp);

    int rc = -1;
    if (!bad) {
	if (is_text(buf, len))
	    rc = parse_text_palette(buf, len, out, max, out_n);
	else
	    rc = load_binary_palette(buf, len, out, max, out_n);
    }
    if (rc != 0)
	fprintf(stderr, "invalid palette file: %s\n", path);
    free(buf);
    return rc;
}
