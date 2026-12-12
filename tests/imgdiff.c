/*
 * Golden-image comparator (design D8): compares two PNGs under the
 * settled tolerance policy — a pixel passes when every channel differs by
 * at most 2 of 255; a frame passes when at least 99.5% of pixels pass.
 * Writes a visual diff image highlighting failing pixels.
 *
 * usage: efx_imgdiff <actual.png> <golden.png> <diff.png>
 *        efx_imgdiff --nonblank <image.png>
 * exit:  0 = pass, 1 = fail, 2 = usage/IO error
 */
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EFX_CHANNEL_TOLERANCE 2
#define EFX_MIN_PASS_FRACTION 0.995

/* A capture that contains only the cleared surface is uniform. Anything that
 * produced content has at least one pixel different from the first one. */
static int check_nonblank(const char *path) {
    int w = 0, h = 0, n = 0;
    unsigned char *img = stbi_load(path, &w, &h, &n, 4);
    if (!img) {
        fprintf(stderr, "efx_imgdiff: cannot read image: %s\n", path);
        return 2;
    }
    size_t count = (size_t)w * (size_t)h;
    size_t differing = 0;
    if (count > 0) {
        const unsigned char first[4] = {img[0], img[1], img[2], img[3]};
        for (size_t i = 1; i < count; i++) {
            if (memcmp(img + i * 4, first, 4) != 0) {
                differing++;
            }
        }
    }
    free(img);
    if (count == 0 || differing == 0) {
        printf("efx_imgdiff: %s: FAIL (uniform/blank image)\n", path);
        return 1;
    }
    printf("efx_imgdiff: %s: PASS (non-blank, %zu/%zu pixels differ from the "
           "first pixel)\n", path, differing, count);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--nonblank") == 0) {
        return check_nonblank(argv[2]);
    }
    if (argc != 4) {
        fprintf(stderr, "usage: efx_imgdiff <actual.png> <golden.png> <diff.png>\n"
                        "       efx_imgdiff --nonblank <image.png>\n");
        return 2;
    }
    int aw, ah, an, gw, gh, gn;
    unsigned char *a = stbi_load(argv[1], &aw, &ah, &an, 4);
    unsigned char *g = stbi_load(argv[2], &gw, &gh, &gn, 4);
    if (!a || !g) {
        fprintf(stderr, "efx_imgdiff: cannot read input image(s)\n");
        free(a);
        free(g);
        return 2;
    }
    if (aw != gw || ah != gh) {
        fprintf(stderr, "efx_imgdiff: size mismatch: %dx%d vs %dx%d\n",
                aw, ah, gw, gh);
        free(a);
        free(g);
        return 1;
    }
    size_t n = (size_t)aw * ah;
    unsigned char *diff = malloc(n * 4);
    if (!diff) {
        free(a);
        free(g);
        return 2;
    }
    size_t pass = 0;
    for (size_t i = 0; i < n; i++) {
        const unsigned char *pa = a + i * 4;
        const unsigned char *pg = g + i * 4;
        int ok = 1;
        unsigned char d[4] = {0, 0, 0, 0};
        for (int c = 0; c < 3; c++) {
            int delta = pa[c] - pg[c];
            if (delta < 0) delta = -delta;
            if (delta > EFX_CHANNEL_TOLERANCE) {
                ok = 0;
                d[0] = 255; /* failing pixel: red */
                d[3] = 255;
            }
        }
        diff[i * 4 + 0] = d[0];
        diff[i * 4 + 1] = ok ? pg[0] / 3 : 0;
        diff[i * 4 + 2] = ok ? pg[2] / 3 : 0;
        diff[i * 4 + 3] = 255;
        pass += ok;
    }
    double fraction = n ? (double)pass / (double)n : 0.0;
    int result = fraction >= EFX_MIN_PASS_FRACTION ? 0 : 1;
    printf("efx_imgdiff: %zu/%zu pixels pass (%.4f%%, need %.1f%%) -> %s\n",
           pass, n, fraction * 100.0, EFX_MIN_PASS_FRACTION * 100.0,
           result == 0 ? "PASS" : "FAIL");
    stbi_write_png(argv[3], aw, ah, 4, diff, aw * 4);
    free(diff);
    free(a);
    free(g);
    return result;
}
