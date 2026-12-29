#include "retro_internal.h"
#include "legacy_pam.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#ifdef USE_NETPBM
#include <pnm.h>

int pam_read_header(FILE *fp, struct pam *pam)
{
    if (!fp || !pam)
        return -1;
    pnm_readpaminit(fp, pam, (int)sizeof(*pam));
    return 0;
}

#else

static int header_whitespace(FILE *fp)
{
    int c = fgetc(fp);
    if (c == EOF)
        return -1;
    if (c == '\r') {
        int c2 = fgetc(fp);
        if (c2 != '\n' && c2 != EOF)
            ungetc(c2, fp);
        return 0;
    }
    return isspace((unsigned char)c) ? 0 : -1;
}

static char *trim_line(char *line)
{
    char *end;
    while (*line && isspace((unsigned char)*line))
        line++;
    end = line + strlen(line);
    while (end > line && isspace((unsigned char)end[-1]))
        end--;
    *end = '\0';
    return line;
}

int pam_read_header(FILE *fp, struct pam *pam)
{
    char magic[8];
    int kind, plain;

    if (!fp || !pam)
        return -1;
    memset(pam, 0, sizeof(*pam));
    pam->file = fp;
    pam->size = (unsigned int)sizeof(*pam);
    pam->len = (unsigned int)sizeof(*pam);
    if (ppm_token(fp, magic, sizeof(magic)) != 0)
        return -1;
    if (magic[0] != 'P' || magic[1] < '1' || magic[1] > '7' ||
        magic[2] != '\0')
        return -1;
    kind = magic[1] - '0';

    if (kind <= 6) {
        int w, h, maxval = 1;

        plain = kind <= 3;
        if (read_int_token(fp, &w) != 0 || read_int_token(fp, &h) != 0 ||
            w <= 0 || h <= 0)
            return -1;
        if (kind == 1 || kind == 4) {
            pam->format = plain ? PBM_FORMAT : RPBM_FORMAT;
            pam->depth = 1;
            pam->maxval = 1;
            strcpy(pam->tuple_type, "BLACKANDWHITE");
        } else {
            if (read_int_token(fp, &maxval) != 0 || maxval <= 0 ||
                maxval > 65535)
                return -1;
            pam->maxval = (sample)maxval;
            if (kind == 2 || kind == 5) {
                pam->format = plain ? PGM_FORMAT : RPGM_FORMAT;
                pam->depth = 1;
                strcpy(pam->tuple_type, "GRAYSCALE");
            } else {
                pam->format = plain ? PPM_FORMAT : RPPM_FORMAT;
                pam->depth = 3;
                strcpy(pam->tuple_type, "RGB");
            }
        }
        pam->width = w;
        pam->height = h;
        pam->plainformat = (unsigned int)plain;
        pam->bytes_per_sample = pam->maxval > 255 ? 2u : 1u;
        if (!plain && header_whitespace(fp) != 0)
            return -1;
        return 0;
    }

    /* PAM (P7): line-based header ending at ENDHDR. */
    {
        char line[512];
        int have_w = 0, have_h = 0, have_d = 0, have_m = 0;
        int width = 0, height = 0, depth = 0, maxval = 0;
        int c;

        c = fgetc(fp);
        if (c == '\r') {
            c = fgetc(fp);
            if (c != '\n') {
                if (c != EOF)
                    ungetc(c, fp);
                return -1;
            }
        } else if (c != '\n') {
            return -1;
        }

        for (;;) {
            char *linep, *key, *val, *p;
            if (!fgets(line, sizeof(line), fp))
                return -1;
            if (!strchr(line, '\n') && !feof(fp))
                return -1;
            linep = trim_line(line);
            if (*linep == '\0' || *linep == '#')
                continue;
            key = linep;
            p = key;
            while (*p && !isspace((unsigned char)*p))
                p++;
            if (*p == '\0') {
                if (strcmp(key, "ENDHDR") == 0)
                    break;
                return -1;
            }
            *p++ = '\0';
            val = trim_line(p);
            if (strcmp(key, "ENDHDR") == 0)
                break;
            if (strcmp(key, "WIDTH") == 0) {
                if (parse_int_token(val, &width) != 0 || width <= 0)
                    return -1;
                have_w = 1;
            } else if (strcmp(key, "HEIGHT") == 0) {
                if (parse_int_token(val, &height) != 0 || height <= 0)
                    return -1;
                have_h = 1;
            } else if (strcmp(key, "DEPTH") == 0) {
                if (parse_int_token(val, &depth) != 0 || depth <= 0)
                    return -1;
                have_d = 1;
            } else if (strcmp(key, "MAXVAL") == 0) {
                if (parse_int_token(val, &maxval) != 0 || maxval <= 0 ||
                    maxval > 65535)
                    return -1;
                have_m = 1;
            } else if (strcmp(key, "TUPLTYPE") == 0) {
                if (strlen(val) < sizeof(pam->tuple_type))
                    strcpy(pam->tuple_type, val);
            }
        }
        if (!have_w || !have_h || !have_d || !have_m)
            return -1;
        pam->format = PAM_FORMAT;
        pam->plainformat = 0;
        pam->width = width;
        pam->height = height;
        pam->depth = (unsigned int)depth;
        pam->maxval = (sample)maxval;
        pam->bytes_per_sample = maxval > 255 ? 2u : 1u;
        return 0;
    }
}

#endif /* USE_NETPBM */
