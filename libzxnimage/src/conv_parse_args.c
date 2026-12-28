#include "conv_internal.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int conv_parse_args(int argc, char **argv, conv_cfg_t *cfg,
                    const conv_cmd_t *cmd) {
    enum {
        OPT_PAL_METHOD = 1000, OPT_ULANEXT_METHOD,
        OPT_PAL_METRIC, OPT_PAL_BETA, OPT_PAL_WEIGHT_POWER, OPT_PAL_SEED,
        OPT_PAL_PIXEL_ITERS, OPT_PAL_PAPER_SHORTLIST, OPT_NO_PAPER_EXHAUSTIVE,
        OPT_NO_PAL_ASSIGN, OPT_PAL_BANK_WEIGHT_POWER, OPT_PAL_BANK_MIN_SHARE,
        OPT_PERCEPTUAL, OPT_DITHER_ENGINE, OPT_DITHER_GAMMA,
        OPT_DITHER_STRENGTH, OPT_DITHER_CLAMP, OPT_DITHER_SEED,
        OPT_PAL_BITS, OPT_NO_PAL_APPEND, OPT_NO_NXI_PAL_PREFIX
    };
    static const struct option long_opts[] = {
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

    if (!cfg || !cmd || argc < 1 || !argv)
        return -1;
    init_defaults(cfg, cmd);
    unsigned allowed = cmd->options;
    if (cmd->decode)
        allowed &= ~CONV_OPT_ENCODE;

    optind = 1;
    int opt;
    while ((opt = getopt_long(argc, argv, "o:p:P:I:236D:NBFJSAORb:c:89Uui:a:vVh",
                              long_opts, NULL)) != -1) {
        int temp;
        long ltemp;
        double dtemp;
        char namebuf[48];
        if (opt > 0 && opt < 256) {
            snprintf(namebuf, sizeof(namebuf), "-%c", opt);
        } else {
            const struct option *lo = long_opts;
            while (lo->name && lo->val != opt)
                lo++;
            if (lo->name)
                snprintf(namebuf, sizeof(namebuf), "--%s", lo->name);
            else
                snprintf(namebuf, sizeof(namebuf), "%d", opt);
        }
        switch (opt) {
        case 'o': cfg->img_out_path = optarg; break;
        case 'p': cfg->pal_in_path = optarg; break;
        case 'P': cfg->pal_out_path = optarg; break;
        case '2':
            if (!(allowed & CONV_OPT_SL2_RES))
                return reject_option(cmd, namebuf);
            cfg->sl2_res = 0;
            break;
        case '3':
            if (!(allowed & CONV_OPT_SL2_RES))
                return reject_option(cmd, namebuf);
            cfg->sl2_res = 1;
            break;
        case '6':
            if (!(allowed & CONV_OPT_SL2_RES))
                return reject_option(cmd, namebuf);
            cfg->sl2_res = 2;
            break;
        case OPT_NO_PAL_APPEND:
            if (!(allowed & CONV_OPT_PAL_APPEND))
                return reject_option(cmd, namebuf);
            cfg->pal_append = 0;
            break;
        case OPT_NO_NXI_PAL_PREFIX:
            if (!(allowed & CONV_OPT_NXI_PREFIX))
                return reject_option(cmd, namebuf);
            cfg->nxi_pal_prefix = 0;
            break;
        case 'I':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            cfg->preview_path = optarg;
            break;
        case 'D':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (set_dither(cfg, optarg) != 0)
                return -1;
            break;
        case 'N':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "none");
            break;
        case 'B':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "bayer");
            break;
        case 'F':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "floyd-steinberg");
            break;
        case 'J':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "jarvis");
            break;
        case 'S':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "stucki");
            break;
        case 'A':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "atkinson");
            break;
        case 'O':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "bayer");
            break;
        case 'R':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            set_dither(cfg, "noise");
            break;
        case 'b':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            temp = (int)strtol(optarg, NULL, 0);
            if (temp != 2 && temp != 4 && temp != 8 && temp != 16) {
                fprintf(stderr, "Illegal bayer size %d, must be 2, 4, 8 or 16\n", temp);
                return -1;
            }
            cfg->bayer_size = (unsigned)temp;
            snprintf(cfg->dither_name, sizeof(cfg->dither_name), "bayer%d", temp);
            break;
        case 'c':
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            ltemp = strtol(optarg, NULL, 0);
            if (ltemp < 0 || ltemp > 255) {
                fprintf(stderr, "Illegal error clamp %ld, must be 0..255\n", ltemp);
                return -1;
            }
            cfg->err_clamp = (unsigned)ltemp;
            cfg->err_clamp_set = 1;
            break;
        case OPT_DITHER_ENGINE:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (strcmp(optarg, "auto") == 0) cfg->dither_engine = 0;
            else if (strcmp(optarg, "legacy") == 0) cfg->dither_engine = 1;
            else if (strcmp(optarg, "new") == 0) cfg->dither_engine = 2;
            else {
                fprintf(stderr, "Unknown dither engine '%s'\n", optarg);
                return -1;
            }
            break;
        case OPT_DITHER_GAMMA:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            cfg->dither_gamma = 1;
            break;
        case OPT_DITHER_STRENGTH:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_double_arg("--dither-strength", optarg, &dtemp) != 0)
                return -1;
            if (dtemp < 0.0 || dtemp > 2.0) {
                fputs("Dither strength must be in 0..2\n", stderr);
                return -1;
            }
            cfg->dither_strength = dtemp;
            break;
        case OPT_DITHER_CLAMP:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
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
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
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
            if (!(allowed & CONV_OPT_ULA))
                return reject_option(cmd, namebuf);
            if (cfg->ulanext) {
                fputs("Cannot set both ulaplus and ulanext\n", stderr);
                return -1;
            }
            cfg->ulaplus = 1;
            break;
        case 'u':
            if (!(allowed & CONV_OPT_ULA))
                return reject_option(cmd, namebuf);
            if (cfg->ulaplus) {
                fputs("Cannot set both ulaplus and ulanext\n", stderr);
                return -1;
            }
            cfg->ulanext = 1;
            break;
        case 'i':
            if (!(allowed & CONV_OPT_ULA) || !(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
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
            if (!(allowed & CONV_OPT_ULA) || !(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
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
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_simple_method(optarg, &cfg->pal_method) != 0)
                return -1;
            break;
        case OPT_ULANEXT_METHOD:
            if (!(allowed & CONV_OPT_ULA) || !(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_ulanext_method(optarg, &cfg->ulanext_method) != 0)
                return -1;
            break;
        case OPT_PAL_METRIC:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_metric(optarg, &cfg->pal_metric) != 0)
                return -1;
            break;
        case OPT_PAL_BETA:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_double_arg("--pal-beta", optarg, &dtemp) != 0)
                return -1;
            cfg->pal_beta = dtemp;
            break;
        case OPT_PAL_WEIGHT_POWER:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_double_arg("--pal-weight-power", optarg, &dtemp) != 0)
                return -1;
            if (dtemp < 0.0) {
                fputs("Palette weight power must be >= 0\n", stderr);
                return -1;
            }
            cfg->pal_weight_power = dtemp;
            break;
        case OPT_PAL_SEED:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            cfg->pal_seed = (unsigned)strtoul(optarg, NULL, 0);
            break;
        case OPT_PAL_PIXEL_ITERS:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            ltemp = strtol(optarg, NULL, 0);
            if (ltemp < 0 || ltemp > 1000) {
                fputs("Invalid pixel iterations\n", stderr);
                return -1;
            }
            cfg->pal_pixel_iters = (int)ltemp;
            break;
        case OPT_PAL_PAPER_SHORTLIST:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            ltemp = strtol(optarg, NULL, 0);
            if (ltemp < 1 || ltemp > 256) {
                fputs("Invalid paper shortlist size\n", stderr);
                return -1;
            }
            cfg->pal_paper_shortlist = (int)ltemp;
            break;
        case OPT_NO_PAPER_EXHAUSTIVE:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            cfg->pal_exhaustive_paper = 0;
            break;
        case OPT_NO_PAL_ASSIGN:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            cfg->pal_assign = 0;
            break;
        case OPT_PAL_BANK_WEIGHT_POWER:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_double_arg("--pal-bank-weight-power", optarg, &dtemp) != 0)
                return -1;
            if (dtemp <= 0.0) {
                fputs("Bank weight power must be > 0\n", stderr);
                return -1;
            }
            cfg->pal_bank_weight_power = dtemp;
            break;
        case OPT_PAL_BANK_MIN_SHARE:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            if (parse_double_arg("--pal-bank-min-share", optarg, &dtemp) != 0)
                return -1;
            if (dtemp < 0.0 || dtemp > 0.5) {
                fputs("Bank minimum share must be in 0..0.5\n", stderr);
                return -1;
            }
            cfg->pal_bank_min_share = dtemp;
            break;
        case OPT_PERCEPTUAL:
            if (!(allowed & CONV_OPT_ENCODE))
                return reject_option(cmd, namebuf);
            cfg->perceptual = 1;
            cfg->pal_metric = ZXN_METRIC_OKLAB;
            break;
        case 'v': cfg->verbose++; break;
        case 'V': print_version(cmd); exit(0);
        case 'h': print_help(stdout, cmd); exit(0);
        default:
            print_usage(stderr, cmd);
            exit(1);
        }
    }

    if (cfg->dither_engine == 1 && !zxn_dither_is_legacy(cfg->dither_name)) {
        fprintf(stderr, "Dither '%s' needs the new engine (use --dither-engine auto or new)\n",
                cfg->dither_name);
        return -1;
    }
    if (optind >= argc) {
        fprintf(stderr, "%s: missing input file\n", cmd->name);
        return -1;
    }
    cfg->img_in_path = argv[optind++];
    if (optind < argc && !cfg->img_out_path)
        cfg->img_out_path = argv[optind++];
    if (optind < argc) {
        fprintf(stderr, "%s: too many file names\n", cmd->name);
        return -1;
    }
    return 0;
}
