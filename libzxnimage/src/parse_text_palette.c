#include "conv_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int parse_text_palette(const uint8_t *buf, size_t len, rgba_t *out,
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
	    out[cnt].p[R] = (uint8_t)vals[0];
	    out[cnt].p[G] = (uint8_t)vals[1];
	    out[cnt].p[B] = (uint8_t)vals[2];
	    out[cnt].p[A] = 255;
	    cnt++;
	}
    }
    free(s);
    if (cnt < 1)
	return -1;
    *out_n = cnt;
    return 0;
}
