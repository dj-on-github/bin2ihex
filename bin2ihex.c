/*
 * bin2ihex - convert a binary file to Intel HEX format.
 *
 * The input is assumed to be located at address 0. Files larger than 64K are
 * handled by emitting Extended Linear Address (type 04) records, which give a
 * full 32 bit address space.
 *
 * Usage: bin2ihex [-o outfile] [-l len] [infile]
 *        With no infile, the binary is read from stdin.
 *        With no -o, the hex is written to stdout.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define DEFAULT_RECLEN 16
#define MAX_RECLEN     255

static const char *progname = "bin2ihex";

static void usage(FILE *fp)
{
    fprintf(fp,
        "Usage: %s [-o outfile] [-l len] [infile]\n"
        "  -o <file>  write Intel HEX to <file> instead of stdout\n"
        "  -l <len>   data bytes per record (1-%d, default %d)\n"
        "  -h         show this help\n"
        "  With no <infile>, binary data is read from stdin.\n",
        progname, MAX_RECLEN, DEFAULT_RECLEN);
}

/*
 * Emit one Intel HEX record. addr is the 16 bit load offset, type the record
 * type, data/len the payload (which may be NULL/0).
 */
static int emit_record(FILE *out, unsigned addr, unsigned type,
                       const unsigned char *data, unsigned len)
{
    unsigned sum;
    unsigned i;

    if (fprintf(out, ":%02X%04X%02X", len, addr & 0xFFFFu, type) < 0)
        return -1;

    sum = len + ((addr >> 8) & 0xFFu) + (addr & 0xFFu) + type;
    for (i = 0; i < len; i++) {
        if (fprintf(out, "%02X", data[i]) < 0)
            return -1;
        sum += data[i];
    }

    if (fprintf(out, "%02X\n", (unsigned)((~sum + 1) & 0xFFu)) < 0)
        return -1;

    return 0;
}

/* Emit an Extended Linear Address record selecting the upper 16 address bits. */
static int emit_ela(FILE *out, unsigned upper)
{
    unsigned char d[2];

    d[0] = (unsigned char)((upper >> 8) & 0xFFu);
    d[1] = (unsigned char)(upper & 0xFFu);
    return emit_record(out, 0, 0x04, d, 2);
}

static int convert(FILE *in, FILE *out, unsigned reclen)
{
    unsigned char buf[MAX_RECLEN];
    unsigned long addr = 0;         /* absolute address of the next byte */
    unsigned upper = 0;             /* upper 16 bits currently selected */
    size_t got;

    for (;;) {
        unsigned long room;
        size_t want;

        /*
         * A record must not straddle a 64K boundary, since the record only
         * carries the low 16 bits of the address.
         */
        room = 0x10000UL - (addr & 0xFFFFUL);
        want = (room < reclen) ? (size_t)room : (size_t)reclen;

        got = fread(buf, 1, want, in);
        if (got == 0) {
            if (ferror(in)) {
                fprintf(stderr, "%s: read error: %s\n", progname,
                        strerror(errno));
                return -1;
            }
            break;                  /* EOF */
        }

        /*
         * The upper 16 bits start out as zero, so files that fit in the first
         * 64K never need an ELA record.
         */
        if ((unsigned)(addr >> 16) != upper) {
            upper = (unsigned)(addr >> 16);
            if (emit_ela(out, upper) < 0)
                goto write_error;
        }

        if (emit_record(out, (unsigned)(addr & 0xFFFFUL), 0x00, buf,
                        (unsigned)got) < 0)
            goto write_error;

        addr += got;
        if (addr > 0xFFFFFFFFUL) {
            fprintf(stderr, "%s: input exceeds the 32 bit Intel HEX address "
                    "space\n", progname);
            return -1;
        }
    }

    if (emit_record(out, 0, 0x01, NULL, 0) < 0)  /* end of file record */
        goto write_error;

    if (fflush(out) != 0)
        goto write_error;

    return 0;

write_error:
    fprintf(stderr, "%s: write error: %s\n", progname, strerror(errno));
    return -1;
}

int main(int argc, char **argv)
{
    const char *inname = NULL;
    const char *outname = NULL;
    unsigned reclen = DEFAULT_RECLEN;
    FILE *in = stdin;
    FILE *out = stdout;
    int i;
    int rc;

    if (argc > 0 && argv[0] != NULL && argv[0][0] != '\0')
        progname = argv[0];

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "%s: -o requires a filename\n", progname);
                return 1;
            }
            outname = argv[i];
        } else if (strcmp(argv[i], "-l") == 0) {
            char *end;
            long v;

            if (++i >= argc) {
                fprintf(stderr, "%s: -l requires a length\n", progname);
                return 1;
            }
            errno = 0;
            v = strtol(argv[i], &end, 0);
            if (errno != 0 || *end != '\0' || v < 1 || v > MAX_RECLEN) {
                fprintf(stderr, "%s: bad record length '%s' (1-%d)\n",
                        progname, argv[i], MAX_RECLEN);
                return 1;
            }
            reclen = (unsigned)v;
        } else if (strcmp(argv[i], "-h") == 0 ||
                   strcmp(argv[i], "--help") == 0) {
            usage(stdout);
            return 0;
        } else if (strcmp(argv[i], "-") == 0) {
            inname = NULL;          /* explicit stdin */
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "%s: unknown option '%s'\n", progname, argv[i]);
            usage(stderr);
            return 1;
        } else {
            if (inname != NULL) {
                fprintf(stderr, "%s: only one input file may be given\n",
                        progname);
                return 1;
            }
            inname = argv[i];
        }
    }

    if (inname != NULL) {
        in = fopen(inname, "rb");
        if (in == NULL) {
            fprintf(stderr, "%s: cannot open '%s': %s\n", progname, inname,
                    strerror(errno));
            return 1;
        }
    }

    if (outname != NULL) {
        out = fopen(outname, "w");
        if (out == NULL) {
            fprintf(stderr, "%s: cannot create '%s': %s\n", progname, outname,
                    strerror(errno));
            if (in != stdin)
                fclose(in);
            return 1;
        }
    }

    rc = convert(in, out, reclen);

    if (in != stdin)
        fclose(in);
    if (out != stdout) {
        if (fclose(out) != 0 && rc == 0) {
            fprintf(stderr, "%s: write error: %s\n", progname, strerror(errno));
            rc = -1;
        }
    }

    return rc == 0 ? 0 : 1;
}
