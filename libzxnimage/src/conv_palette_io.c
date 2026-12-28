#include "conv_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int all_bytes_at_most(const uint8_t *buf, size_t len, size_t stride,
			     uint8_t max_value) {
    for (size_t i = stride - 1; i < len; i += stride) {
	if (buf[i] > max_value)
	    return 0;
    }
    return 1;
}

int all_bytes_equal(const uint8_t *buf, size_t len, size_t stride,
			   uint8_t value) {
    for (size_t i = stride - 1; i < len; i += stride) {
	if (buf[i] != value)
	    return 0;
    }
    return 1;
}

int is_text(const uint8_t *buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
	uint8_t c = buf[i];
	if (c >= 127 || (c < 32 && c != '\t' && c != '\n' && c != '\r'))
	    return 0;
    }
    return 1;
}
