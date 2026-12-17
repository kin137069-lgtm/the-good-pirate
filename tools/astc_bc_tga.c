/* AC4 phase38: BC1/BC2/BC3 (DXGI 71/74/77) -> uncompressed TGA32.
 * Semantics byte-identical to tools/astc_phase37.py decode_bc_np
 * (itself validated vs astc_sidecar.decode_bc_mip0): RGB565 expanded
 * (r<<3)|(r>>2) etc, palette (2a+b)/3, (a+2b)/3, (a+b)/2 integer
 * division, BC1 punch-through alpha 0 on index3 when c0<=c1 (fmt71
 * only), BC2 nibble alpha *17, BC3 alpha ramp integer division.
 * Usage: astc_bc_tga <dxgi_fmt> <w> <h> <out.tga|->   (BC bytes stdin)
 *        astc_bc_tga --rgba <dxgi_fmt> <w> <h> <out.raw|->
 * TGA: type 2, 32bpp, descriptor 0x28 (8 alpha bits, top origin),
 * pixels BGRA top-to-bottom. Exit nonzero on any size mismatch. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void rgb565(uint16_t v, int out[3]) {
    int r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    out[0] = (r << 3) | (r >> 2);
    out[1] = (g << 2) | (g >> 4);
    out[2] = (b << 3) | (b >> 2);
}

int main(int argc, char **argv) {
    int rgba = 0, ai = 1;
    if (argc > 1 && strcmp(argv[1], "--rgba") == 0) { rgba = 1; ai = 2; }
    if (argc != ai + 4) {
        fprintf(stderr, "usage: astc_bc_tga [--rgba] fmt w h out\n");
        return 2;
    }
    int fmt = atoi(argv[ai]), w = atoi(argv[ai + 1]), h = atoi(argv[ai + 2]);
    const char *outpath = argv[ai + 3];
    if ((fmt != 71 && fmt != 74 && fmt != 77) || w < 1 || h < 1 ||
        w > 16384 || h > 16384)
        return 2;
    int bb = (fmt == 71) ? 8 : 16;
    int bw = (w + 3) / 4, bh = (h + 3) / 4;
    size_t inlen = (size_t)bw * bh * bb;
    unsigned char *in = malloc(inlen);
    unsigned char *px = malloc((size_t)w * h * 4);
    if (!in || !px) return 3;
    if (fread(in, 1, inlen, stdin) != inlen) {
        fprintf(stderr, "short stdin: want %zu\n", inlen);
        return 4;
    }
    if (fgetc(stdin) != EOF) {
        fprintf(stderr, "extra stdin bytes\n");
        return 4;
    }
    for (int by = 0; by < bh; by++) {
        for (int bx = 0; bx < bw; bx++) {
            const unsigned char *blk = in + ((size_t)by * bw + bx) * bb;
            const unsigned char *col = blk + (bb - 8);
            uint16_t c0 = col[0] | (col[1] << 8);
            uint16_t c1 = col[2] | (col[3] << 8);
            uint32_t idx = col[4] | (col[5] << 8) | (col[6] << 16) |
                           ((uint32_t)col[7] << 24);
            int col0[3], col1[3], pal[4][3];
            rgb565(c0, col0);
            rgb565(c1, col1);
            int four = (c0 > c1) || (fmt != 71);
            for (int i = 0; i < 3; i++) {
                pal[0][i] = col0[i];
                pal[1][i] = col1[i];
                pal[2][i] = four ? (2 * col0[i] + col1[i]) / 3
                                 : (col0[i] + col1[i]) / 2;
                pal[3][i] = four ? (col0[i] + 2 * col1[i]) / 3 : 0;
            }
            int ramp[8];
            if (fmt == 77) {
                int a0 = blk[0], a1 = blk[1];
                ramp[0] = a0; ramp[1] = a1;
                for (int i = 1; i < 7; i++) {
                    if (a0 > a1)
                        ramp[i + 1] = ((7 - i) * a0 + i * a1) / 7;
                    else if (i < 5)
                        ramp[i + 1] = ((5 - i) * a0 + i * a1) / 5;
                    else
                        ramp[i + 1] = (i == 5) ? 0 : 255;
                }
            }
            uint64_t abits = 0;
            if (fmt == 77)
                for (int i = 0; i < 6; i++)
                    abits |= (uint64_t)blk[2 + i] << (8 * i);
            for (int j = 0; j < 16; j++) {
                int x = bx * 4 + (j & 3), y = by * 4 + (j >> 2);
                if (x >= w || y >= h) continue;
                int sel = (idx >> (2 * j)) & 3;
                int alpha;
                if (fmt == 71)
                    alpha = (sel == 3 && !four) ? 0 : 255;
                else if (fmt == 74) {
                    int nib = blk[j / 2];
                    alpha = ((j & 1) ? (nib >> 4) : (nib & 15)) * 17;
                } else
                    alpha = ramp[(abits >> (3 * j)) & 7];
                unsigned char *p = px + ((size_t)y * w + x) * 4;
                if (rgba) {
                    p[0] = pal[sel][0]; p[1] = pal[sel][1];
                    p[2] = pal[sel][2]; p[3] = alpha;
                } else { /* TGA BGRA */
                    p[0] = pal[sel][2]; p[1] = pal[sel][1];
                    p[2] = pal[sel][0]; p[3] = alpha;
                }
            }
        }
    }
    FILE *out = strcmp(outpath, "-") == 0 ? stdout : fopen(outpath, "wb");
    if (!out) return 5;
    if (!rgba) {
        unsigned char hdr[18] = {0};
        hdr[2] = 2; /* uncompressed truecolor */
        hdr[12] = w & 255; hdr[13] = (w >> 8) & 255;
        hdr[14] = h & 255; hdr[15] = (h >> 8) & 255;
        hdr[16] = 32;
        hdr[17] = 0x28; /* 8 alpha bits + top-left origin */
        if (fwrite(hdr, 1, 18, out) != 18) return 5;
    }
    if (fwrite(px, 1, (size_t)w * h * 4, out) != (size_t)w * h * 4)
        return 5;
    if (out != stdout && fclose(out) != 0) return 5;
    free(in); free(px);
    return 0;
}
