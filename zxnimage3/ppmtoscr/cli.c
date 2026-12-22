#include "ppmtoscr.h"
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage_fp(FILE *fp, const char *name) {
    if (!fp)
	fp = stderr;
    fprintf(fp,
	    "Usage: %s [options] [input.ppm|pam]\n"
	    "  -o PATH     Output .scr path (default: stdout)\n"
	    "  -p PATH     Load external palette\n"
	    "  -P PATH     Write companion palette file\n"
	    "  -I PATH     Write preview image\n"
	    "  -D MODE     Dither mode "
	    "(none|bayer|fs|jjn|stucki|atkinson|ordered|random)\n"
	    "  -N -B -F -J -S -A -O -R   Dither shortcuts\n"
	    "  -b N        Bayer matrix size\n"
	    "  -c VAL      Error clamp\n"
	    "  -8 -9       Palette bit depth\n"
	    "  -U -u       ULA+ / ULANext mode\n"
	    "  -i N -a N   ULANext ink / paper color counts\n"
	    "  -v -V -h    Verbose / version / help\n",
	    (name && *name) ? name : "ppmtoscr");
}

static void help_fp(FILE *fp, const char *name) {
    if (!fp)
	fp = stdout;
    fprintf(fp,
	    "Usage: %s [options] [input.ppm|pam]\n"
	    "  -o, --output PATH        Output .scr path (default: stdout)\n"
	    "  -p, --palette PATH       Load external palette\n"
	    "  -P, --pal-out PATH       Write companion palette file\n"
	    "  -I, --img-out PATH       Write preview image\n"
	    "  -D, --dither MODE        Dither mode "
	    "(none|bayer|fs|jjn|stucki|atkinson|ordered|random)\n"
	    "  -N                       Dither: none\n"
	    "  -B                       Dither: Bayer\n"
	    "  -F                       Dither: Floyd-Steinberg\n"
	    "  -J                       Dither: Jarvis-Judice-Ninke\n"
	    "  -S                       Dither: Stucki\n"
	    "  -A                       Dither: Atkinson\n"
	    "  -O                       Dither: ordered\n"
	    "  -R                       Dither: random\n"
	    "  -b, --bayer-size N       Bayer matrix size\n"
	    "  -c, --err-clamp VAL      Error clamp\n"
	    "      --pal-bits N         Palette bit depth (8 or 9)\n"
	    "  -8                       8-bit palette encoding\n"
	    "  -9                       9-bit palette encoding\n"
	    "  -U, --ulaplus            Enable ULA+ mode\n"
	    "  -u, --ulanext            Enable ULANext mode\n"
	    "  -i, --ink-colors N       ULANext ink color count\n"
	    "  -a, --pap-colors N       ULANext paper color count\n"
	    "      --perceptual         Use perceptual color matching\n"
	    "  -v, --verbose            Increase verbosity\n"
	    "  -V, --version            Print version\n"
	    "  -h, --help               Show this help\n",
	    (name && *name) ? name : "ppmtoscr");
}

void print_usage(FILE *fp) { usage_fp(fp, "ppmtoscr"); }

static void version(void) {
    fprintf(stdout, "ppmtoscr %u.%u.%u (%s)\n", (PPMV >> 16) & 0xffu,
	    (PPMV >> 8) & 0xffu, PPMV & 0xffu, PPMD);
}

static int parse_dither(const char *arg) {
    if (!arg)
	return -1;
    if (strcmp(arg, "none") == 0)
	return DIT_NONE;
    if (strcmp(arg, "bayer") == 0)
	return DIT_BAYER;
    if (strcmp(arg, "fs") == 0 || strcmp(arg, "floyd-steinberg") == 0)
	return DIT_FS;
    if (strcmp(arg, "jjn") == 0)
	return DIT_JJN;
    if (strcmp(arg, "stucki") == 0)
	return DIT_STUCKI;
    if (strcmp(arg, "atkinson") == 0)
	return DIT_ATKINSON;
    if (strcmp(arg, "ordered") == 0)
	return DIT_ORDERED;
    if (strcmp(arg, "random") == 0)
	return DIT_RANDOM;
    return -1;
}

int parse_args(int argc, char **argv, ppmtoscr_cfg_t *cfg) {
    enum { OPT_PAL_BITS = 1000, OPT_PERCEPTUAL };

    static const struct option long_opts[] = {
	{"output", required_argument, NULL, 'o'},
	{"palette", required_argument, NULL, 'p'},
	{"pal-out", required_argument, NULL, 'P'},
	{"dither", required_argument, NULL, 'D'},
	{"bayer-size", required_argument, NULL, 'b'},
	{"err-clamp", required_argument, NULL, 'c'},
	{"pal-bits", required_argument, NULL, OPT_PAL_BITS},
	{"ulaplus", no_argument, NULL, 'U'},
	{"ulanext", no_argument, NULL, 'u'},
	{"ink-colors", required_argument, NULL, 'i'},
	{"pap-colors", required_argument, NULL, 'a'},
	{"perceptual", no_argument, NULL, OPT_PERCEPTUAL},
	{"verbose", no_argument, NULL, 'v'},
	{"version", no_argument, NULL, 'V'},
	{"help", no_argument, NULL, 'h'},
	{NULL, 0, NULL, 0}};

    if (!cfg)
	return -1;

    ppmtoscr_cfg_t cfg_temp = {.img_in_path = NULL,
			       .img_out_path = NULL,
			       .pal_in_path = NULL,
			       .pal_out_path = NULL,
			       .ink_colors = 0,
			       .pap_colors = 0,
			       .ulanext = 0,
			       .ulaplus = 0,
			       .x9bit = 0,
			       .perceptual = 0,
			       .dither = DIT_BAYER,
			       .bayer_size = 4,
			       .err_clamp = 128,
			       .verbose = 0};
    memcpy(cfg, &cfg_temp, sizeof(ppmtoscr_cfg_t));

    const char *prog = (argc > 0 && argv && argv[0]) ? argv[0] : "ppmtoscr";

    optind = 1;
    int opt;
    while ((opt = getopt_long(argc, argv, "o:p:P:I:D:NBFJSAORb:c:89Uui:a:vVh",
			      long_opts, NULL)) != -1) {
	switch (opt) {
	    int temp;
	case 'o':
	    cfg->img_out_path = optarg;
	    break;
	case 'p':
	    cfg->pal_in_path = optarg;
	    break;
	case 'P':
	    cfg->pal_out_path = optarg;
	    break;
	case 'D': {
	    int d = parse_dither(optarg);
	    if (d < 0)
		return -1;
	    cfg->dither = d;
	    break;
	}
	case 'N':
	    cfg->dither = DIT_NONE;
	    break;
	case 'B':
	    cfg->dither = DIT_BAYER;
	    break;
	case 'F':
	    cfg->dither = DIT_FS;
	    break;
	case 'J':
	    cfg->dither = DIT_JJN;
	    break;
	case 'S':
	    cfg->dither = DIT_STUCKI;
	    break;
	case 'A':
	    cfg->dither = DIT_ATKINSON;
	    break;
	case 'O':
	    cfg->dither = DIT_ORDERED;
	    break;
	case 'R':
	    cfg->dither = DIT_RANDOM;
	    break;
	case 'b':
	    temp = (int)strtol(optarg, NULL, 0);
	    if (temp != 2 && temp != 4 && temp != 8 && temp != 16) {
		fprintf(stderr, "Illegal bayer size %d, must be 2 or 4 or 8\n",
			temp);
		exit(1);
	    }
	    cfg->bayer_size = (int)strtol(optarg, NULL, 0);
	    cfg->dither = DIT_BAYER;
	    break;
	case 'c':
	    cfg->err_clamp = (int)strtol(optarg, NULL, 0);
	    break;
	case OPT_PAL_BITS:
	    temp = (uint8_t)strtoul(optarg, NULL, 0);
	    if (temp != 8 && temp != 9) {
		fprintf(stderr,
			"Illegal number of palette bits %d, must be 8 or 9\n",
			temp);
		exit(1);
	    }
	    cfg->x9bit = (temp == 9);
	    break;
	case '8':
	    cfg->x9bit = 0;
	    break;
	case '9':
	    cfg->x9bit = 1;
	    break;
	case 'U':
	    if (cfg->ulanext) {
		fputs("Cannot set both ulaplus and ulanext\n", stderr);
		exit(1);
	    }
	    cfg->ulaplus = 1;
	    break;
	case 'u':
	    if (cfg->ulaplus) {
		fputs("Cannot set both ulaplus and ulanext\n", stderr);
		exit(1);
	    }
	    cfg->ulanext = 1;
	    break;
	case 'i':
	    temp = strtoul(optarg, NULL, 0);
	    if (temp != 2 && temp != 4 && temp != 8 && temp != 16 &&
		temp != 32 && temp != 64 && temp != 128 && temp != 256) {
		fprintf(stderr, "Illegal number of ink colors %d\n", temp);
		exit(1);
	    }
	    if (cfg->ulaplus) {
		fputs("Cannot set both ulaplus and ulanext\n", stderr);
		exit(1);
	    }
	    cfg->ink_colors = temp;
	    cfg->pap_colors = 256 / cfg->ink_colors;
	    cfg->ulanext = 1;
	    break;
	case 'a':
	    temp = strtoul(optarg, NULL, 0);
	    if (temp != 1 && temp != 2 && temp != 4 && temp != 8 &&
		temp != 16 && temp != 32 && temp != 64 && temp != 128) {
		fprintf(stderr, "Illegal number of paper colors %d\n", temp);
		exit(1);
	    }
	    if (cfg->ulaplus) {
		fputs("Cannot set both ulaplus and ulanext\n", stderr);
		exit(1);
	    }
	    cfg->pap_colors = temp;
	    cfg->ink_colors = 256 / cfg->pap_colors;
	    cfg->ulanext = 1;
	    break;
	case OPT_PERCEPTUAL:
	    cfg->perceptual = 1;
	    break;
	case 'v':
	    cfg->verbose++;
	    break;
	case 'V':
	    version();
	    exit(0);
	case 'h':
	    help_fp(stdout, prog);
	    exit(0);
	default:
	    usage_fp(stderr, prog);
	    exit(1);
	}
    }

    if (optind < argc)
	cfg->img_in_path = argv[optind];

    return 0;
}
