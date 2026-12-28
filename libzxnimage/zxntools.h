/*
 * libzxnimage compatibility header for the old libzxntools API.
 * The declarations live in zxnimage.h.
 */
#ifndef ZXNTOOLS_H
#define ZXNTOOLS_H

#include <stdio.h>
#include <stdint.h>
#ifdef PAMPREFIX
#include <netpbm/pam.h>
#else
#include <pam.h>
#endif
#include "zxnimage.h"

#endif /* ZXNTOOLS_H */
