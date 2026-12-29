#include "conv_internal.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void print_help(FILE *fp, const conv_cmd_t *cmd) {
    if (!fp)
        fp = stdout;
    if (cmd->summary)
        fprintf(fp, "%s - %s\n\n", cmd->name, cmd->summary);
    print_usage(fp, cmd);
    fprintf(fp,
            "\nCommon options:\n"
            "  -o, --output PATH        Output path (default: stdout)\n"
            "  -p, --palette PATH       Load external palette file\n"
            "  -P, --pal-out PATH       Write companion palette file\n"
            "  -8, --pal-bits 8         8-bit palette encoding\n"
            "  -9                       9-bit palette encoding\n"
            "  -v, --verbose            Increase verbosity\n"
            "  -V, --version            Print version\n"
            "  -h, --help               Show this help\n");
    if (cmd->options & CONV_OPT_ENCODE) {
        fprintf(fp,
                "\nEncoding options:\n"
                "  -I, --img-out PATH       Write preview image (PPM)\n"
                "  -D, --dither MODE        Dither algorithm (all libzxnimage names)\n"
                "  -N -B -F -J -S -A -O -R  Dither shortcuts\n"
                "  -b, --bayer-size N       Bayer matrix size (2, 4, 8, 16)\n"
                "  -c, --err-clamp VAL      Error clamp, 0-255 units\n"
                "  --dither-gamma           New engine: mix in gamma-encoded sRGB\n"
                "  --dither-strength X      New engine: threshold/diffusion strength\n"
                "  --dither-clamp X         New engine: mixing-space error clamp\n"
                "  --dither-seed N          New engine: random seed\n"
                "  --pal-method METHOD      auto (default), kmeans or cube\n"
                "  --pal-metric NAME        oklab (default), linear or rgb\n"
                "  --pal-beta X             ULANext dither-noise weight (0.25)\n"
                "  --pal-weight-power X     Palette weight exponent\n"
                "  --pal-seed N             Random seed for palette methods\n"
                "  --pal-pixel-iters N      Banks: pixel solver passes (6)\n"
                "  --pal-paper-shortlist N  Banks/paper shortlist (16)\n"
                "  --no-paper-exhaustive    Banks/paper: use shortlist only\n"
                "  --no-pal-assign          ULANext: use default attribute chooser\n"
                "  --pal-bank-weight-power X  Banks/pair weight power (1.0)\n"
                "  --pal-bank-min-share X     Banks/pair minority share (0.0)\n"
                "  --perceptual             Use perceptual color matching\n");
    }
    if (cmd->options & CONV_OPT_DOUBLE) {
        if (cmd->fmt == FMT_SHR)
            fprintf(fp, "  -2, --double             Skip every other input line\n");
        else
            fprintf(fp, "  --double                 Skip every other input line (640x256 only)\n");
    }
    if (cmd->options & CONV_OPT_ULA) {
        fprintf(fp,
                "\nULA options:\n"
                "  -U, --ulaplus            ULA+ mode\n"
                "  -u, --ulanext            ULANext mode\n"
                "  -i, --ink-colors N       ULANext ink color count\n"
                "  -a, --pap-colors N       ULANext paper color count\n"
                "  --ulanext-method M       auto (default), pair, pixel,\n"
                "                           independent or paper\n");
    }
    if (cmd->options & CONV_OPT_SL2_RES) {
        fprintf(fp,
                "\nLayer 2 resolution:\n"
                "  -2, --256x192            256x192 (default)\n"
                "  -3, --320x256            320x256\n"
                "  -6, --640x256            640x256\n");
    }
    if (cmd->options & CONV_OPT_PAL_APPEND)
        fprintf(fp, "\n  --no-pal-append          Omit palette suffix\n");
    if (cmd->options & CONV_OPT_NXI_PREFIX)
        fprintf(fp, "\n  --no-nxi-pal-prefix      Omit palette prefix\n");
}
