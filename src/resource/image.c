/*
 * Image decoding implementation (F6a). stb_image is compiled once in
 * stb_image_impl.c; this TU only calls its memory-decode entry point.
 */
#include "resource/image.h"

#include "resource/stb_image_config.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image.h"

/* miniz header brings unused-function zlib shims into this TU (see
 * resource.c for the same suppression). */
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "miniz.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

efx_image *efx_image_decode(const uint8_t *bytes, size_t size, int *err) {
    if (err) {
        *err = EFX_IMAGE_ERR_DECODE;
    }
    if (!bytes || size == 0 || size > (size_t)INT_MAX) {
        return NULL;
    }
    int w = 0, h = 0, comp = 0;
    stbi_uc *px = stbi_load_from_memory((const stbi_uc *)bytes, (int)size, &w,
                                        &h, &comp, 4);
    if (!px || w <= 0 || h <= 0) {
        if (px) {
            stbi_image_free(px);
        }
        return NULL;
    }
    efx_image *img = malloc(sizeof(*img));
    if (!img) {
        stbi_image_free(px);
        if (err) {
            *err = EFX_IMAGE_ERR_NOMEM;
        }
        return NULL;
    }
    img->width = w;
    img->height = h;
    img->pixels = px;
    if (err) {
        *err = EFX_IMAGE_OK;
    }
    return img;
}

void efx_image_free(efx_image *img) {
    if (!img) {
        return;
    }
    stbi_image_free(img->pixels);
    free(img);
}

/* ------------------------------------------------- indexed PNG (palette) */

static uint32_t png_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint8_t png_paeth(uint8_t a, uint8_t b, uint8_t c) {
    int p = (int)a + (int)b - (int)c;
    int pa = p > (int)a ? p - (int)a : (int)a - p;
    int pb = p > (int)b ? p - (int)b : (int)b - p;
    int pc = p > (int)c ? p - (int)c : (int)c - p;
    if (pa <= pb && pa <= pc) {
        return a;
    }
    return pb <= pc ? b : c;
}

static int png_unfilter(uint8_t *dst, const uint8_t *raw, int w, int h) {
    size_t row = (size_t)w;
    size_t stride = row + 1u;
    for (int y = 0; y < h; y++) {
        const uint8_t *src = raw + (size_t)y * stride;
        uint8_t filter = src[0];
        const uint8_t *p = src + 1;
        uint8_t *cur = dst + (size_t)y * row;
        uint8_t *prev = y > 0 ? dst + (size_t)(y - 1) * row : NULL;
        switch (filter) {
        case 0:
            memcpy(cur, p, row);
            break;
        case 1:
            for (size_t x = 0; x < row; x++) {
                uint8_t a = x > 0 ? cur[x - 1] : 0;
                cur[x] = (uint8_t)(p[x] + a);
            }
            break;
        case 2:
            for (size_t x = 0; x < row; x++) {
                uint8_t b = prev ? prev[x] : 0;
                cur[x] = (uint8_t)(p[x] + b);
            }
            break;
        case 3:
            for (size_t x = 0; x < row; x++) {
                uint8_t a = x > 0 ? cur[x - 1] : 0;
                uint8_t b = prev ? prev[x] : 0;
                cur[x] = (uint8_t)(p[x] + ((int)a + (int)b) / 2);
            }
            break;
        case 4:
            for (size_t x = 0; x < row; x++) {
                uint8_t a = x > 0 ? cur[x - 1] : 0;
                uint8_t b = prev ? prev[x] : 0;
                uint8_t c = (x > 0 && prev) ? prev[x - 1] : 0;
                cur[x] = (uint8_t)(p[x] + png_paeth(a, b, c));
            }
            break;
        default:
            return 0;
        }
    }
    return 1;
}

efx_indexed_image *efx_image_decode_indexed(const uint8_t *bytes, size_t size,
                                            int *err) {
    if (err) {
        *err = EFX_IMAGE_ERR_DECODE;
    }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    if (!bytes || size < sizeof(sig) || memcmp(bytes, sig, sizeof(sig)) != 0) {
        return NULL;
    }
    int w = 0, h = 0, depth = 0, ctype = 0, comp = 0, filt = 0, interlace = 0;
    int have_ihdr = 0, have_plte = 0, have_iend = 0;
    uint8_t plte[256 * 3];
    int plte_count = 0;
    uint8_t trns[256];
    int trns_count = 0;
    memset(plte, 0, sizeof(plte));
    memset(trns, 0, sizeof(trns));

    uint8_t *idat = NULL;
    size_t idat_len = 0, idat_cap = 0;
    size_t pos = sizeof(sig);
    while (pos + 12u <= size) {
        uint32_t len = png_be32(bytes + pos);
        if ((size_t)len > size - pos - 12u) {
            goto fail;
        }
        const uint8_t *type = bytes + pos + 4;
        const uint8_t *data = bytes + pos + 8;
        uint32_t crc = png_be32(data + len);
        uint32_t want = (uint32_t)mz_crc32(MZ_CRC32_INIT, bytes + pos + 4,
                                           (size_t)len + 4u);
        if (crc != want) {
            goto fail;
        }
        if (memcmp(type, "IHDR", 4) == 0) {
            if (len != 13 || have_ihdr) {
                goto fail;
            }
            w = (int)png_be32(data);
            h = (int)png_be32(data + 4);
            depth = data[8];
            ctype = data[9];
            comp = data[10];
            filt = data[11];
            interlace = data[12];
            if (w <= 0 || h <= 0 || depth != 8 || ctype != 3 || comp != 0 ||
                filt != 0 || interlace != 0) {
                goto fail;
            }
            if ((size_t)h > (SIZE_MAX - 1u) / ((size_t)w + 1u)) {
                goto fail;
            }
            have_ihdr = 1;
        } else if (memcmp(type, "PLTE", 4) == 0) {
            if (!have_ihdr || have_plte || len == 0 || len > 768u ||
                (len % 3u) != 0) {
                goto fail;
            }
            plte_count = (int)(len / 3u);
            memcpy(plte, data, len);
            have_plte = 1;
        } else if (memcmp(type, "tRNS", 4) == 0) {
            if (!have_plte || len > (uint32_t)plte_count || len > 256u) {
                goto fail;
            }
            trns_count = (int)len;
            if (len > 0) {
                memcpy(trns, data, len);
            }
        } else if (memcmp(type, "IDAT", 4) == 0) {
            if (!have_ihdr) {
                goto fail;
            }
            if ((size_t)len > SIZE_MAX - idat_len) {
                goto fail;
            }
            size_t need = idat_len + (size_t)len;
            if (need > idat_cap) {
                size_t cap = idat_cap ? idat_cap * 2u : 1024u;
                while (cap < need) {
                    if (cap > SIZE_MAX / 2u) {
                        cap = need;
                        break;
                    }
                    cap *= 2u;
                }
                uint8_t *grown = realloc(idat, cap);
                if (!grown) {
                    goto oom;
                }
                idat = grown;
                idat_cap = cap;
            }
            if (len > 0) {
                memcpy(idat + idat_len, data, len);
                idat_len += len;
            }
        } else if (memcmp(type, "IEND", 4) == 0) {
            have_iend = 1;
            break;
        } else {
            /* Unknown chunk: ignore critical chunks instead of guessing. */
            if ((type[0] & 0x20) == 0) {
                goto fail;
            }
        }
        pos += 12u + (size_t)len;
    }
    if (!have_ihdr || !have_plte || !have_iend || idat_len == 0) {
        goto fail;
    }
    size_t raw_len = (size_t)h * ((size_t)w + 1u);
    uint8_t *raw = malloc(raw_len ? raw_len : 1u);
    if (!raw) {
        goto oom;
    }
    mz_ulong out_len = (mz_ulong)raw_len;
    if (mz_uncompress(raw, &out_len, idat, (mz_ulong)idat_len) != MZ_OK ||
        (size_t)out_len != raw_len) {
        free(raw);
        goto fail;
    }
    free(idat);
    idat = NULL;
    efx_indexed_image *img = calloc(1, sizeof(*img));
    if (!img) {
        free(raw);
        goto oom;
    }
    img->width = w;
    img->height = h;
    img->indices = malloc((size_t)w * (size_t)h);
    if (!img->indices) {
        free(raw);
        efx_indexed_image_free(img);
        goto oom;
    }
    if (!png_unfilter(img->indices, raw, w, h)) {
        free(raw);
        efx_indexed_image_free(img);
        goto fail;
    }
    free(raw);
    for (int i = 0; i < 256; i++) {
        if (i < plte_count) {
            img->palette[i * 4 + 0] = plte[i * 3 + 0];
            img->palette[i * 4 + 1] = plte[i * 3 + 1];
            img->palette[i * 4 + 2] = plte[i * 3 + 2];
            img->palette[i * 4 + 3] = i < trns_count ? trns[i] : 255;
        } else {
            img->palette[i * 4 + 0] = 0;
            img->palette[i * 4 + 1] = 0;
            img->palette[i * 4 + 2] = 0;
            img->palette[i * 4 + 3] = 0;
        }
    }
    if (err) {
        *err = EFX_IMAGE_OK;
    }
    return img;

oom:
    free(idat);
    if (err) {
        *err = EFX_IMAGE_ERR_NOMEM;
    }
    return NULL;
fail:
    free(idat);
    return NULL;
}

void efx_indexed_image_free(efx_indexed_image *img) {
    if (!img) {
        return;
    }
    free(img->indices);
    free(img);
}
