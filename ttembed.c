/*
 * ttembed - set TTF/OTF files to Installable Embedding mode.
 *
 * Copyright (c) 2013      Tom Murphy VII (original, public domain)
 * Copyright (c) 2026      Li Ruijie
 *
 * Note that using this to embed fonts which you are not licensed to embed
 * does not make it legal.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published
 * by the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

int readbe32(FILE *f, uint32_t *out)
{
    int b0, b1, b2, b3;
    if ((b0 = fgetc(f)) == EOF) return -1;
    if ((b1 = fgetc(f)) == EOF) return -1;
    if ((b2 = fgetc(f)) == EOF) return -1;
    if ((b3 = fgetc(f)) == EOF) return -1;
    *out = (uint32_t)b0 << 24 | (uint32_t)b1 << 16
         | (uint32_t)b2 << 8  | (uint32_t)b3;
    return 0;
}

int readbe16(FILE *f, uint16_t *out)
{
    int b0, b1;
    if ((b0 = fgetc(f)) == EOF) return -1;
    if ((b1 = fgetc(f)) == EOF) return -1;
    *out = (uint16_t)b0 << 8 | (uint16_t)b1;
    return 0;
}

/* Sum length bytes from offset as big-endian 32-bit words, padding the
 * last word with zeros as the OpenType checksum requires. */
int sumbe32(FILE *f, uint32_t offset, uint32_t length, uint32_t *out)
{
    uint32_t sum = 0, word = 0, i;
    int c;
    if (fseek(f, (long)offset, SEEK_SET)) return -1;
    for (i = 0; i < length; i++) {
        if ((c = fgetc(f)) == EOF) return -1;
        word = word << 8 | (uint32_t)c;
        if ((i & 3) == 3) {
            sum += word;
            word = 0;
        }
    }
    if (length & 3)
        sum += word << (8 * (4 - (length & 3)));
    *out = sum;
    return 0;
}

/* Write v as a big-endian 32-bit word at offset. */
int writebe32(FILE *f, long offset, uint32_t v)
{
    if (fseek(f, offset, SEEK_SET)) return -1;
    if (fputc(0xff & (v>>24), f) == EOF) return -1;
    if (fputc(0xff & (v>>16), f) == EOF) return -1;
    if (fputc(0xff & (v>>8),  f) == EOF) return -1;
    if (fputc(0xff & v,       f) == EOF) return -1;
    return 0;
}

/* Returns 0 on success and -1 after reporting an error. */
int fstype0(char *filename, int dry_run)
{
    FILE *inways;
    if ((inways = fopen(filename, dry_run ? "rb" : "rb+"))) {
        int x, c, havehead = 0;
        char type[5];
        type[4]=0;

        uint32_t ftype, size, checksum, offset, length, sum;
        uint32_t os2off = 0, os2len = 0, headoff = 0, headlen = 0;
        uint16_t numTables, oldfstype;
        long end, loc, os2loc = -1;
        if (readbe32(inways, &ftype)) goto funk;
        if (ftype != 0x00010000 && ftype != 0x4f54544f) {
            fprintf(stderr, "%s: Not TTF/OTF\n", filename);
            fclose(inways);
            return -1;
        }
        if (readbe16(inways, &numTables)) goto funk;
        if (fseek(inways, 0, SEEK_END)) goto funk;
        if ((end = ftell(inways)) < 0) goto funk;
        size = (uint32_t)end;
        if (fseek(inways, 12, SEEK_SET)) goto funk;
        /* Read the whole directory, since head sorts after OS/2. */
        for (; numTables > 0; numTables--) {
            for (x=0;x<4;x++) {
                if ((c = getc(inways)) == EOF) goto funk;
                type[x] = c;
            }
            loc = ftell(inways); /* location of the record's checksum */
            if (readbe32(inways, &checksum)) goto funk;
            if (readbe32(inways, &offset)) goto funk;
            if (readbe32(inways, &length)) goto funk;
            if (!strcmp(type,"OS/2")) {
                os2loc = loc;
                os2off = offset;
                os2len = length;
            } else if (!strcmp(type,"head")) {
                havehead = 1;
                headoff = offset;
                headlen = length;
            }
        }
        if (os2loc < 0) {
            fprintf(stderr, "%s: No OS/2 table\n", filename);
            fclose(inways);
            return -1;
        }
        /* Check the tables lie inside the file before writing. */
        if (os2len < 10 || os2off > size || os2len > size - os2off)
            goto funk;
        if (havehead && (headlen < 12 || headoff > size || headlen > size - headoff))
            goto funk;
        if (fseek(inways, os2off+8, SEEK_SET)) goto funk;
        if (readbe16(inways, &oldfstype)) goto funk;
        if (oldfstype != 0) {
            if (!dry_run) {
                if (fseek(inways, os2off+8, SEEK_SET)) goto funk;
                if (fputc(0,inways) == EOF) goto funk;
                if (fputc(0,inways) == EOF) goto funk;
                if (sumbe32(inways, os2off, os2len, &sum)) goto funk;
                if (writebe32(inways, os2loc, sum)) goto funk;
                /* checkSumAdjustment makes the whole font sum to
                 * 0xB1B0AFBA, counting itself as zero. */
                if (havehead) {
                    if (writebe32(inways, (long)headoff+8, 0)) goto funk;
                    if (sumbe32(inways, 0, size, &sum)) goto funk;
                    if (writebe32(inways, (long)headoff+8, 0xB1B0AFBA - sum))
                        goto funk;
                }
            } else {
                printf("fstype=%04x %s\n", oldfstype, filename);
            }
        }
        fclose(inways);
        return 0;
    } else {
        perror(filename);
    }
    return -1;
funk:
    fprintf(stderr, "%s: Malformed TTF\n", filename);
    fclose(inways);
    return -1;
}

int main (int argc, char *argv[])
{
    int dry_run = 0, failed = 0, i;

    for (i = 1; i < argc && argv[i][0] == '-'; i++) {
        if (argv[i][1] == 'n' && argv[i][2] == '\0')
            dry_run = 1;
        else {
            fprintf(stderr, "Usage: %s [-n] font.ttf ...\n", argv[0]);
            return 1;
        }
    }

    if (i >= argc) {
        fprintf(stderr,
            "Usage: %s [-n] font.ttf ...\n"
            "\n"
            "Remove embedding restrictions from TrueType/OpenType fonts\n"
            "by setting the fsType field in the OS/2 table to zero.\n"
            "\n"
            "Options:\n"
            "  -n    dry run: report non-zero fsType without modifying\n",
            argv[0]);
        return 1;
    }

    for (; i < argc; i++)
        if (fstype0(argv[i], dry_run))
            failed = 1;

    return failed;
}
