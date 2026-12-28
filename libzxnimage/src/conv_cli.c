#include "conv_internal.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void print_usage(FILE *fp, const conv_cmd_t *cmd) {
    const char *in_ext = cmd->decode ? conv_format_name(cmd->fmt) : "ppm";
    const char *out_ext = cmd->decode ? "ppm" : conv_format_name(cmd->fmt);
    if (!fp)
        fp = stderr;
    fprintf(fp, "Usage: %s [options] input.%s [output.%s]\n",
            cmd->name, in_ext, out_ext);
}

void print_version(const conv_cmd_t *cmd) {
    const retro_version_t *rv = retro_version_info();
    const retro_version_t *zv = zxn_version_info();
    fprintf(stdout, "%s 3.0.0 (20261228)\n", cmd->name);
    fprintf(stdout, "%s %s (%s)\n", rv->name, rv->string, rv->date);
    fprintf(stdout, "%s %s (%s)\n", zv->name, zv->string, zv->date);
}

int reject_option(const conv_cmd_t *cmd, const char *opt) {
    fprintf(stderr, "%s: option '%s' is not valid for this command\n",
            cmd->name, opt);
    print_usage(stderr, cmd);
    return -1;
}

int set_dither(conv_cfg_t *cfg, const char *arg) {
    const char *canon = zxn_dither_canonical(arg);
    if (!canon) {
        fprintf(stderr, "Unknown dither mode '%s'\n", arg ? arg : "");
        return -1;
    }
    snprintf(cfg->dither_name, sizeof(cfg->dither_name), "%s", canon);
    return 0;
}

int parse_metric(const char *arg, zxn_metric_t *out) {
    if (strcmp(arg, "oklab") == 0) *out = ZXN_METRIC_OKLAB;
    else if (strcmp(arg, "linear") == 0) *out = ZXN_METRIC_LINEAR;
    else if (strcmp(arg, "rgb") == 0) *out = ZXN_METRIC_RGB;
    else {
        fprintf(stderr, "Unknown palette metric '%s'\n", arg);
        return -1;
    }
    return 0;
}

int parse_double_arg(const char *name, const char *arg, double *out) {
    char *end = NULL;
    double v = strtod(arg, &end);
    if (!arg || end == arg || *end != '\0' || !isfinite(v)) {
        fprintf(stderr, "Invalid value for %s: '%s'\n", name, arg ? arg : "");
        return -1;
    }
    *out = v;
    return 0;
}
