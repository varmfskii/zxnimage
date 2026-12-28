#include "palette_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Text palette: one color per line, three integers in 0..255 separated by
 * spaces or commas. Blank lines, comments and header lines are skipped. */
static int parse_text_palette(const uint8_t *buf, size_t len, zxn_rgb_t *out,
			      int max, int *out_n) {
    char *s = malloc(len + 1);
    if (!s)
	return -1;
    memcpy(s, buf, len);
    s[len] = '\0';

    int cnt = 0;
    char *p = s;
    while (p && *p && cnt < max) {
	char *line = p;
	char *nl = strchr(p, '\n');
	if (nl) {
	    *nl = '\0';
	    p = nl + 1;
	} else {
	    p = NULL;
	}
	char *q = line;
	while (*q == ' ' || *q == '\t' || *q == '\r')
	    q++;
	if (*q == '\0' || *q == '#' || *q == ';')
	    continue;

	long vals[3];
	int got = 0;
	while (got < 3) {
	    while (*q == ' ' || *q == '\t' || *q == '\r' || *q == ',')
		q++;
	    if (*q == '\0')
		break;
	    char *end = NULL;
	    long v = strtol(q, &end, 10);
	    if (end == q || v < 0 || v > 255)
		break;
	    vals[got++] = v;
	    q = end;
	}
	if (got == 3) {
	    out[cnt].r = (uint8_t)vals[0];
	    out[cnt].g = (uint8_t)vals[1];
	    out[cnt].b = (uint8_t)vals[2];
	    cnt++;
	}
    }
    free(s);
    if (cnt < 1)
	return -1;
    *out_n = cnt;
    return 0;
}

static int all_bytes_at_most(const uint8_t *buf, size_t len, size_t stride,
			     uint8_t max_value) {
    for (size_t i = stride - 1; i < len; i += stride) {
	if (buf[i] > max_value)
	    return 0;
    }
    return 1;
}

static int all_bytes_equal(const uint8_t *buf, size_t len, size_t stride,
			   uint8_t value) {
    for (size_t i = stride - 1; i < len; i += stride) {
	if (buf[i] != value)
	    return 0;
    }
    return 1;
}

static int load_binary_palette(const uint8_t *buf, size_t len, zxn_rgb_t *out,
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
	    out[i].r = buf[4 * i];
	    out[i].g = buf[4 * i + 1];
	    out[i].b = buf[4 * i + 2];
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

static int is_text(const uint8_t *buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
	uint8_t c = buf[i];
	if (c >= 127 || (c < 32 && c != '\t' && c != '\n' && c != '\r'))
	    return 0;
    }
    return 1;
}

int pal_load_file(const char *path, zxn_rgb_t *out, int max, int *out_n) {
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
