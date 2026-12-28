#include "zxnconv.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct {
    int fmt;
    const char *name;
} fmt_names[] = {
    {FMT_SCR, "scr"}, {FMT_SHC, "shc"}, {FMT_SHR, "shr"},
    {FMT_MLT, "mlt"}, {FMT_MC, "mc"},   {FMT_NXI, "nxi"},
    {FMT_SL2, "sl2"}, {FMT_SLR, "slr"}, {FMT_RAD, "rad"},
};

const char *format_name(int fmt) {
    for (size_t i = 0; i < sizeof(fmt_names) / sizeof(fmt_names[0]); i++)
        if (fmt_names[i].fmt == fmt)
            return fmt_names[i].name;
    return "?";
}

int format_from_name(const char *name) {
    if (!name)
        return FMT_AUTO;
    if (strcmp(name, "ml") == 0)
        return FMT_MLT;
    for (size_t i = 0; i < sizeof(fmt_names) / sizeof(fmt_names[0]); i++)
        if (strcmp(fmt_names[i].name, name) == 0)
            return fmt_names[i].fmt;
    return FMT_AUTO;
}

static void usage_fp(FILE *fp, const char *name, int fixed_fmt) {
    if (!fp)
        fp = stderr;
    name = name ? name : "zxnconv";
    if (fixed_fmt != FMT_AUTO) {
        fprintf(fp, "Usage: %s [options] input\n", name);
    } else {
        fprintf(fp,
                "Usage: %s --to FMT [options] input.ppm\n"
                "       %s --from FMT [options] input.scr\n",
                name, name);
    }
    fprintf(fp,
            "  --to FMT / --from FMT   FMT: scr, shc, shr, mlt, mc, nxi,\n"
            "                          sl2, slr, rad\n"
            "  -o PATH     Output path (default: stdout)\n"
            "  -p PATH     Load external palette file\n"
            "  -P PATH     Write companion palette file\n"
            "  -I PATH     Write preview image (encode, PPM)\n"
            "  -2 -3 -6    SL2 resolution: 256x192, 320x256, 640x256\n"
            "  -D MODE     Dither algorithm\n"
            "  -8 -9       Palette bit depth\n"
            "  -U -u       ULA+ / ULANext mode\n"
            "  --no-pal-append / --no-nxi-pal-prefix   Omit Next palettes\n"
            "  -v -V -h    Verbose / version / help\n");
}

void print_usage(FILE *fp) { usage_fp(fp, "zxnconv", FMT_AUTO); }

static void help_fp(FILE *fp, const char *name, int fixed_fmt) {
    if (!fp)
        fp = stdout;
    name = name ? name : "zxnconv";
    if (fixed_fmt != FMT_AUTO) {
        fprintf(fp, "Usage: %s [options] input\n", name);
    } else {
        fprintf(fp,
                "Usage: %s --to FMT [options] input.ppm\n"
                "       %s --from FMT [options] input\n",
                name, name);
    }
    fprintf(fp, "Formats: scr, shc, shr, mlt, mc, nxi, sl2, slr, rad\n");
    if (fixed_fmt == FMT_AUTO)
        fprintf(fp, "  --to FMT, --from FMT     Conversion direction\n");
    fprintf(fp,
            "  -o, --output PATH        Output path (default: stdout)\n"
            "  -p, --palette PATH       Load external palette file\n"
            "  -P, --pal-out PATH       Write companion palette file\n"
            "  -I, --img-out PATH       Write preview image (PPM)\n"
            "  -2, --256x192            SL2 256x192 (default)\n"
            "  -3, --320x256            SL2 320x256\n"
            "  -6, --640x256            SL2 640x256\n"
            "  --no-pal-append          Omit palette suffix (sl2, slr, rad)\n"
            "  --no-nxi-pal-prefix      Omit palette prefix (nxi)\n"
            "  -D, --dither MODE        Dither algorithm (all libzxnimage names)\n"
            "  -N -B -F -J -S -A -O -R  Dither shortcuts\n"
            "  -b, --bayer-size N       Bayer matrix size (2, 4, 8, 16)\n"
            "  -c, --err-clamp VAL      Error clamp, 0-255 units\n"
            "  --dither-engine MODE     auto (default), legacy or new\n"
            "  --dither-gamma           New engine: mix in gamma-encoded sRGB\n"
            "  --dither-strength X      New engine: threshold/diffusion strength\n"
            "  --dither-clamp X         New engine: mixing-space error clamp\n"
            "  --dither-seed N          New engine: random seed\n"
            "  -8, --pal-bits 8         8-bit palette encoding\n"
            "  -9                       9-bit palette encoding\n"
            "  -U, --ulaplus            ULA+ mode (attribute formats, shr)\n"
            "  -u, --ulanext            ULANext mode (attribute formats, shr)\n"
            "  -i, --ink-colors N       ULANext ink color count\n"
            "  -a, --pap-colors N       ULANext paper color count\n"
            "      --pal-method METHOD  legacy (default), auto, kmeans or cube\n"
            "      --ulanext-method M   auto (default), legacy, pair, pixel,\n"
            "                           independent or paper\n"
            "      --pal-metric NAME    oklab (default), linear or rgb\n"
            "      --pal-beta X         ULANext dither-noise weight (0.25)\n"
            "      --pal-weight-power X Palette weight exponent\n"
            "      --pal-seed N         Random seed for palette methods\n"
            "      --pal-pixel-iters N  Banks: pixel solver passes (6)\n"
            "      --pal-paper-shortlist N  Banks/paper shortlist (16)\n"
            "      --no-paper-exhaustive    Banks/paper: use shortlist only\n"
            "      --no-pal-assign      ULANext: use default attribute chooser\n"
            "      --pal-bank-weight-power X  Banks/pair weight power (1.0)\n"
            "      --pal-bank-min-share X     Banks/pair minority share (0.0)\n"
            "      --perceptual         Use perceptual color matching\n"
            "  -v, --verbose            Increase verbosity\n"
            "  -V, --version            Print version\n"
            "  -h, --help               Show this help\n");
}

static void version(const char *name) {
    fprintf(stdout, "%s 3.0.0 (20261228)\n", name ? name : "zxnconv");
}

static int set_dither(conv_cfg_t *cfg, const char *arg) {
    const char *canon = zxn_dither_canonical(arg);
    if (!canon) {
        fprintf(stderr, "Unknown dither mode '%s'\n", arg ? arg : "");
        return -1;
    }
    snprintf(cfg->dither_name, sizeof(cfg->dither_name), "%s", canon);
    return 0;
}

static int parse_simple_method(const char *arg, zxn_method_t *out) {
    if (strcmp(arg, "legacy") == 0) *out = ZXN_METHOD_LEGACY;
    else if (strcmp(arg, "auto") == 0) *out = ZXN_METHOD_AUTO;
    else if (strcmp(arg, "kmeans") == 0) *out = ZXN_METHOD_KMEANS;
    else if (strcmp(arg, "cube") == 0) *out = ZXN_METHOD_CUBE;
    else {
        fprintf(stderr, "Unknown palette method '%s' (choose from legacy, auto, kmeans, cube)\n", arg);
        return -1;
    }
    return 0;
}

static int parse_ulanext_method(const char *arg, zxn_method_t *out) {
    if (strcmp(arg, "legacy") == 0) *out = ZXN_METHOD_LEGACY;
    else if (strcmp(arg, "auto") == 0) *out = ZXN_METHOD_AUTO;
    else if (strcmp(arg, "pair") == 0) *out = ZXN_METHOD_PAIR;
    else if (strcmp(arg, "pixel") == 0) *out = ZXN_METHOD_PIXEL;
    else if (strcmp(arg, "independent") == 0) *out = ZXN_METHOD_INDEPENDENT;
    else if (strcmp(arg, "paper") == 0) *out = ZXN_METHOD_PAPER;
    else {
        fprintf(stderr, "Unknown ULANext method '%s'\n", arg);
        return -1;
    }
    return 0;
}

static int parse_metric(const char *arg, zxn_metric_t *out) {
    if (strcmp(arg, "oklab") == 0) *out = ZXN_METRIC_OKLAB;
    else if (strcmp(arg, "linear") == 0) *out = ZXN_METRIC_LINEAR;
    else if (strcmp(arg, "rgb") == 0) *out = ZXN_METRIC_RGB;
    else {
        fprintf(stderr, "Unknown palette metric '%s'\n", arg);
        return -1;
    }
    return 0;
}

static int parse_double_arg(const char *name, const char *arg, double *out) {
    char *end = NULL;
    double v = strtod(arg, &end);
    if (!arg || end == arg || *end != '\0' || !isfinite(v)) {
        fprintf(stderr, "Invalid value for %s: '%s'\n", name, arg ? arg : "");
        return -1;
    }
    *out = v;
    return 0;
}

static void init_defaults(conv_cfg_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->fmt = FMT_AUTO;
    cfg->decode = 0;
    cfg->sl2_res = 0;
    cfg->pal_append = 1;
    cfg->nxi_pal_prefix = 1;
    cfg->bayer_size = 4;
    cfg->err_clamp = 128;
    cfg->dither_strength = 1.0;
    cfg->pal_method = ZXN_METHOD_LEGACY;
    cfg->ulanext_method = ZXN_METHOD_AUTO;
    cfg->pal_metric = ZXN_METRIC_OKLAB;
    cfg->pal_beta = 0.25;
    cfg->pal_bank_weight_power = 1.0;
    cfg->pal_pixel_iters = 6;
    cfg->pal_exhaustive_paper = 1;
    cfg->pal_paper_shortlist = 16;
    cfg->pal_assign = 1;
    snprintf(cfg->dither_name, sizeof(cfg->dither_name), "bayer");
}

static void apply_program_name(const char *prog, conv_cfg_t *cfg) {
    const char *base = strrchr(prog, '/');
    base = base ? base + 1 : prog;
    if (strncmp(base, "ppmto", 5) == 0) {
        int f = format_from_name(base + 5);
        if (f != FMT_AUTO) {
            cfg->fmt = f;
            cfg->decode = 0;
        }
    } else if (strcmp(base, "pptonxi") == 0) {
        cfg->fmt = FMT_NXI;
        cfg->decode = 0;
    } else if (strlen(base) > 5 && strcmp(base + strlen(base) - 5, "toppm") == 0) {
        char name[16];
        size_t n = strlen(base) - 5;
        if (n < sizeof(name)) {
            memcpy(name, base, n);
            name[n] = '\0';
            int f = format_from_name(name);
            if (f != FMT_AUTO) {
                cfg->fmt = f;
                cfg->decode = 1;
            }
        }
    }
}

static int parse_args_common(int argc, char **argv, conv_cfg_t *cfg,
                             const char *fixed_name, int fixed_fmt,
                             int fixed_decode) {
    enum {
        OPT_TO = 1000, OPT_FROM, OPT_PAL_METHOD, OPT_ULANEXT_METHOD,
        OPT_PAL_METRIC, OPT_PAL_BETA, OPT_PAL_WEIGHT_POWER, OPT_PAL_SEED,
        OPT_PAL_PIXEL_ITERS, OPT_PAL_PAPER_SHORTLIST, OPT_NO_PAPER_EXHAUSTIVE,
        OPT_NO_PAL_ASSIGN, OPT_PAL_BANK_WEIGHT_POWER, OPT_PAL_BANK_MIN_SHARE,
        OPT_PERCEPTUAL, OPT_DITHER_ENGINE, OPT_DITHER_GAMMA,
        OPT_DITHER_STRENGTH, OPT_DITHER_CLAMP, OPT_DITHER_SEED,
        OPT_PAL_BITS, OPT_NO_PAL_APPEND, OPT_NO_NXI_PAL_PREFIX
    };
    static const struct option long_opts[] = {
        {"to", required_argument, NULL, OPT_TO},
        {"from", required_argument, NULL, OPT_FROM},
        {"output", required_argument, NULL, 'o'},
        {"palette", required_argument, NULL, 'p'},
        {"pal-out", required_argument, NULL, 'P'},
        {"img-out", required_argument, NULL, 'I'},
        {"256x192", no_argument, NULL, '2'},
        {"320x256", no_argument, NULL, '3'},
        {"640x256", no_argument, NULL, '6'},
        {"no-pal-append", no_argument, NULL, OPT_NO_PAL_APPEND},
        {"no-nxi-pal-prefix", no_argument, NULL, OPT_NO_NXI_PAL_PREFIX},
        {"dither", required_argument, NULL, 'D'},
        {"bayer-size", required_argument, NULL, 'b'},
        {"err-clamp", required_argument, NULL, 'c'},
        {"dither-engine", required_argument, NULL, OPT_DITHER_ENGINE},
        {"dither-gamma", no_argument, NULL, OPT_DITHER_GAMMA},
        {"dither-strength", required_argument, NULL, OPT_DITHER_STRENGTH},
        {"dither-clamp", required_argument, NULL, OPT_DITHER_CLAMP},
        {"dither-seed", required_argument, NULL, OPT_DITHER_SEED},
        {"pal-bits", required_argument, NULL, OPT_PAL_BITS},
        {"ulaplus", no_argument, NULL, 'U'},
        {"ulanext", no_argument, NULL, 'u'},
        {"ink-colors", required_argument, NULL, 'i'},
        {"pap-colors", required_argument, NULL, 'a'},
        {"pal-method", required_argument, NULL, OPT_PAL_METHOD},
        {"ulanext-method", required_argument, NULL, OPT_ULANEXT_METHOD},
        {"pal-metric", required_argument, NULL, OPT_PAL_METRIC},
        {"pal-beta", required_argument, NULL, OPT_PAL_BETA},
        {"pal-weight-power", required_argument, NULL, OPT_PAL_WEIGHT_POWER},
        {"pal-seed", required_argument, NULL, OPT_PAL_SEED},
        {"pal-pixel-iters", required_argument, NULL, OPT_PAL_PIXEL_ITERS},
        {"pal-paper-shortlist", required_argument, NULL, OPT_PAL_PAPER_SHORTLIST},
        {"no-paper-exhaustive", no_argument, NULL, OPT_NO_PAPER_EXHAUSTIVE},
        {"no-pal-assign", no_argument, NULL, OPT_NO_PAL_ASSIGN},
        {"pal-bank-weight-power", required_argument, NULL, OPT_PAL_BANK_WEIGHT_POWER},
        {"pal-bank-min-share", required_argument, NULL, OPT_PAL_BANK_MIN_SHARE},
        {"perceptual", no_argument, NULL, OPT_PERCEPTUAL},
        {"verbose", no_argument, NULL, 'v'},
        {"version", no_argument, NULL, 'V'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    if (!cfg || argc < 1 || !argv)
        return -1;
    init_defaults(cfg);
    const char *prog = argv[0] ? argv[0] : "zxnconv";
    const char *base = strrchr(prog, '/');
    base = base ? base + 1 : prog;
    if (fixed_fmt != FMT_AUTO) {
        cfg->fmt = fixed_fmt;
        cfg->decode = fixed_decode;
        cfg->prog = fixed_name ? fixed_name : base;
    } else {
        apply_program_name(prog, cfg);
        cfg->prog = base;
    }

    optind = 1;
    int opt;
    while ((opt = getopt_long(argc, argv, "o:p:P:I:236D:NBFJSAORb:c:89Uui:a:vVh",
                              long_opts, NULL)) != -1) {
        int temp;
        long ltemp;
        double dtemp;
        switch (opt) {
        case OPT_TO: {
            if (fixed_fmt != FMT_AUTO) {
                fprintf(stderr, "%s has a fixed direction; use zxnconv for --to/--from\n",
                        cfg->prog);
                return -1;
            }
            int f = format_from_name(optarg);
            if (f == FMT_AUTO) {
                fprintf(stderr, "Unknown format '%s'\n", optarg);
                return -1;
            }
            cfg->fmt = f;
            cfg->decode = 0;
            break;
        }
        case OPT_FROM: {
            if (fixed_fmt != FMT_AUTO) {
                fprintf(stderr, "%s has a fixed direction; use zxnconv for --to/--from\n",
                        cfg->prog);
                return -1;
            }
            int f = format_from_name(optarg);
            if (f == FMT_AUTO) {
                fprintf(stderr, "Unknown format '%s'\n", optarg);
                return -1;
            }
            cfg->fmt = f;
            cfg->decode = 1;
            break;
        }
        case 'o': cfg->img_out_path = optarg; break;
        case 'p': cfg->pal_in_path = optarg; break;
        case 'P': cfg->pal_out_path = optarg; break;
        case 'I': cfg->preview_path = optarg; break;
        case '2': cfg->sl2_res = 0; break;
        case '3': cfg->sl2_res = 1; break;
        case '6': cfg->sl2_res = 2; break;
        case OPT_NO_PAL_APPEND: cfg->pal_append = 0; break;
        case OPT_NO_NXI_PAL_PREFIX: cfg->nxi_pal_prefix = 0; break;
        case 'D':
            if (set_dither(cfg, optarg) != 0)
                return -1;
            break;
        case 'N': set_dither(cfg, "none"); break;
        case 'B': set_dither(cfg, "bayer"); break;
        case 'F': set_dither(cfg, "floyd-steinberg"); break;
        case 'J': set_dither(cfg, "jarvis"); break;
        case 'S': set_dither(cfg, "stucki"); break;
        case 'A': set_dither(cfg, "atkinson"); break;
        case 'O': set_dither(cfg, "bayer"); break;
        case 'R': set_dither(cfg, "noise"); break;
        case 'b':
            temp = (int)strtol(optarg, NULL, 0);
            if (temp != 2 && temp != 4 && temp != 8 && temp != 16) {
                fprintf(stderr, "Illegal bayer size %d, must be 2, 4, 8 or 16\n", temp);
                return -1;
            }
            cfg->bayer_size = (unsigned)temp;
            snprintf(cfg->dither_name, sizeof(cfg->dither_name), "bayer%d", temp);
            break;
        case 'c':
            ltemp = strtol(optarg, NULL, 0);
            if (ltemp < 0 || ltemp > 255) {
                fprintf(stderr, "Illegal error clamp %ld, must be 0..255\n", ltemp);
                return -1;
            }
            cfg->err_clamp = (unsigned)ltemp;
            cfg->err_clamp_set = 1;
            break;
        case OPT_DITHER_ENGINE:
            if (strcmp(optarg, "auto") == 0) cfg->dither_engine = 0;
            else if (strcmp(optarg, "legacy") == 0) cfg->dither_engine = 1;
            else if (strcmp(optarg, "new") == 0) cfg->dither_engine = 2;
            else {
                fprintf(stderr, "Unknown dither engine '%s'\n", optarg);
                return -1;
            }
            break;
        case OPT_DITHER_GAMMA: cfg->dither_gamma = 1; break;
        case OPT_DITHER_STRENGTH:
            if (parse_double_arg("--dither-strength", optarg, &dtemp) != 0)
                return -1;
            if (dtemp < 0.0 || dtemp > 2.0) {
                fputs("Dither strength must be in 0..2\n", stderr);
                return -1;
            }
            cfg->dither_strength = dtemp;
            break;
        case OPT_DITHER_CLAMP:
            if (parse_double_arg("--dither-clamp", optarg, &dtemp) != 0)
                return -1;
            if (dtemp <= 0.0) {
                fputs("Dither clamp must be greater than 0\n", stderr);
                return -1;
            }
            cfg->dither_clamp = dtemp;
            cfg->dither_clamp_set = 1;
            break;
        case OPT_DITHER_SEED:
            cfg->dither_seed = (unsigned)strtoul(optarg, NULL, 0);
            break;
        case OPT_PAL_BITS:
            temp = (int)strtoul(optarg, NULL, 0);
            if (temp != 8 && temp != 9) {
                fprintf(stderr, "Illegal palette bits %d, must be 8 or 9\n", temp);
                return -1;
            }
            cfg->x9bit = (temp == 9);
            break;
        case '8': cfg->x9bit = 0; break;
        case '9': cfg->x9bit = 1; break;
        case 'U':
            if (cfg->ulanext) {
                fputs("Cannot set both ulaplus and ulanext\n", stderr);
                return -1;
            }
            cfg->ulaplus = 1;
            break;
        case 'u':
            if (cfg->ulaplus) {
                fputs("Cannot set both ulaplus and ulanext\n", stderr);
                return -1;
            }
            cfg->ulanext = 1;
            break;
        case 'i':
            temp = (int)strtoul(optarg, NULL, 0);
            if (temp != 2 && temp != 4 && temp != 8 && temp != 16 &&
                temp != 32 && temp != 64 && temp != 128 && temp != 256) {
                fprintf(stderr, "Illegal number of ink colors %d\n", temp);
                return -1;
            }
            cfg->ink_colors = (unsigned)temp;
            cfg->pap_colors = 256u / cfg->ink_colors;
            cfg->ulanext = 1;
            break;
        case 'a':
            temp = (int)strtoul(optarg, NULL, 0);
            if (temp != 1 && temp != 2 && temp != 4 && temp != 8 &&
                temp != 16 && temp != 32 && temp != 64 && temp != 128) {
                fprintf(stderr, "Illegal number of paper colors %d\n", temp);
                return -1;
            }
            cfg->pap_colors = (unsigned)temp;
            cfg->ink_colors = 256u / cfg->pap_colors;
            cfg->ulanext = 1;
            break;
        case OPT_PAL_METHOD:
            if (parse_simple_method(optarg, &cfg->pal_method) != 0)
                return -1;
            break;
        case OPT_ULANEXT_METHOD:
            if (parse_ulanext_method(optarg, &cfg->ulanext_method) != 0)
                return -1;
            break;
        case OPT_PAL_METRIC:
            if (parse_metric(optarg, &cfg->pal_metric) != 0)
                return -1;
            break;
        case OPT_PAL_BETA:
            if (parse_double_arg("--pal-beta", optarg, &dtemp) != 0)
                return -1;
            cfg->pal_beta = dtemp;
            break;
        case OPT_PAL_WEIGHT_POWER:
            if (parse_double_arg("--pal-weight-power", optarg, &dtemp) != 0)
                return -1;
            if (dtemp < 0.0) {
                fputs("Palette weight power must be >= 0\n", stderr);
                return -1;
            }
            cfg->pal_weight_power = dtemp;
            break;
        case OPT_PAL_SEED:
            cfg->pal_seed = (unsigned)strtoul(optarg, NULL, 0);
            break;
        case OPT_PAL_PIXEL_ITERS:
            ltemp = strtol(optarg, NULL, 0);
            if (ltemp < 0 || ltemp > 1000) {
                fputs("Invalid pixel iterations\n", stderr);
                return -1;
            }
            cfg->pal_pixel_iters = (int)ltemp;
            break;
        case OPT_PAL_PAPER_SHORTLIST:
            ltemp = strtol(optarg, NULL, 0);
            if (ltemp < 1 || ltemp > 256) {
                fputs("Invalid paper shortlist size\n", stderr);
                return -1;
            }
            cfg->pal_paper_shortlist = (int)ltemp;
            break;
        case OPT_NO_PAPER_EXHAUSTIVE: cfg->pal_exhaustive_paper = 0; break;
        case OPT_NO_PAL_ASSIGN: cfg->pal_assign = 0; break;
        case OPT_PAL_BANK_WEIGHT_POWER:
            if (parse_double_arg("--pal-bank-weight-power", optarg, &dtemp) != 0)
                return -1;
            if (dtemp <= 0.0) {
                fputs("Bank weight power must be > 0\n", stderr);
                return -1;
            }
            cfg->pal_bank_weight_power = dtemp;
            break;
        case OPT_PAL_BANK_MIN_SHARE:
            if (parse_double_arg("--pal-bank-min-share", optarg, &dtemp) != 0)
                return -1;
            if (dtemp < 0.0 || dtemp > 0.5) {
                fputs("Bank minimum share must be in 0..0.5\n", stderr);
                return -1;
            }
            cfg->pal_bank_min_share = dtemp;
            break;
        case OPT_PERCEPTUAL:
            cfg->perceptual = 1;
            cfg->pal_metric = ZXN_METRIC_OKLAB;
            break;
        case 'v': cfg->verbose++; break;
        case 'V': version(cfg->prog); exit(0);
        case 'h': help_fp(stdout, cfg->prog, fixed_fmt); exit(0);
        default: usage_fp(stderr, cfg->prog, fixed_fmt); exit(1);
        }
    }

    if (cfg->dither_engine == 1 && !zxn_dither_is_legacy(cfg->dither_name)) {
        fprintf(stderr, "Dither '%s' needs the new engine (use --dither-engine auto or new)\n",
                cfg->dither_name);
        return -1;
    }
    if (cfg->fmt == FMT_AUTO) {
        fprintf(stderr, "You must give --to FMT or --from FMT\n");
        return -1;
    }
    if (optind >= argc) {
        fprintf(stderr, "Missing input file\n");
        return -1;
    }
    cfg->img_in_path = argv[optind++];
    if (optind < argc && !cfg->img_out_path)
        cfg->img_out_path = argv[optind++];
    return 0;
}

int parse_args(int argc, char **argv, conv_cfg_t *cfg) {
    return parse_args_common(argc, argv, cfg, NULL, FMT_AUTO, 0);
}

int parse_args_cmd(int argc, char **argv, conv_cfg_t *cfg,
                   const char *name, int fmt, int decode) {
    return parse_args_common(argc, argv, cfg, name, fmt, decode);
}
