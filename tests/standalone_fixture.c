/*
 * Test-only standalone artifact writer (ADR 0077). Produces deliberately
 * corrupt artifacts so the player diagnostics can be exercised end-to-end;
 * the production packager (tools/pack_standalone.c) stays strict.
 *
 * usage: efx_standalone_fixture --player <file> --game <file> --mode <mode>
 *                               --out <file>
 */
#include "resource/payload.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

static int copy_stream(const char *src, FILE *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) {
        fprintf(stderr, "standalone_fixture: cannot open %s\n", src);
        return 0;
    }
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, dst) != n) {
            fclose(in);
            fprintf(stderr, "standalone_fixture: write failed\n");
            return 0;
        }
    }
    int ok = !ferror(in);
    fclose(in);
    return ok;
}

static uint8_t *read_file(const char *path, size_t *out_size) {
    *out_size = 0;
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "standalone_fixture: cannot open %s\n", path);
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    uint8_t *data = malloc((size_t)n > 0 ? (size_t)n : 1);
    if (!data) {
        fclose(f);
        return NULL;
    }
    if (n > 0 && fread(data, 1, (size_t)n, f) != (size_t)n) {
        free(data);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_size = (size_t)n;
    return data;
}

int main(int argc, char **argv) {
    const char *player = NULL;
    const char *game = NULL;
    const char *mode = NULL;
    const char *out = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--player") == 0 && i + 1 < argc) {
            player = argv[++i];
        } else if (strcmp(argv[i], "--game") == 0 && i + 1 < argc) {
            game = argv[++i];
        } else if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            mode = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out = argv[++i];
        } else {
            fprintf(stderr,
                    "usage: efx_standalone_fixture --player <file> --game "
                    "<file> --mode <mode> --out <file>\n");
            return 1;
        }
    }
    if (!player || !game || !mode || !out) {
        return 1;
    }
    size_t game_size = 0;
    uint8_t *game_data = read_file(game, &game_size);
    if (!game_data) {
        return 1;
    }
    static const uint8_t not_zip[] = "this is not a zip archive";
    const uint8_t *payload = game_data;
    size_t payload_size = game_size;
    if (strcmp(mode, "not-zip") == 0) {
        payload = not_zip;
        payload_size = sizeof(not_zip) - 1;
    }

    FILE *f = fopen(out, "wb");
    if (!f) {
        fprintf(stderr, "standalone_fixture: cannot create %s\n", out);
        free(game_data);
        return 1;
    }
    int ok = copy_stream(player, f);
    if (ok && fwrite(payload, 1, payload_size, f) != payload_size) {
        ok = 0;
    }
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, (uint64_t)payload_size);
    int footer_bytes = (int)EFX_PAYLOAD_FOOTER_SIZE;
    if (strcmp(mode, "bad-magic") == 0) {
        footer[16] ^= 0xff;
    } else if (strcmp(mode, "bad-version") == 0) {
        footer[8] = 2;
        footer[9] = footer[10] = footer[11] = 0;
    } else if (strcmp(mode, "bad-flags") == 0) {
        footer[12] = 1;
        footer[13] = footer[14] = footer[15] = 0;
    } else if (strcmp(mode, "bad-size") == 0) {
        efx_payload_write_footer(
            footer, (uint64_t)payload_size + 100u * 1024u * 1024u);
    } else if (strcmp(mode, "truncated") == 0) {
        footer_bytes = 20;
    } else if (strcmp(mode, "valid") != 0 &&
               strcmp(mode, "no-main-js") != 0 &&
               strcmp(mode, "not-zip") != 0) {
        fprintf(stderr, "standalone_fixture: unknown mode: %s\n", mode);
        ok = 0;
    }
    if (ok && footer_bytes > 0 &&
        fwrite(footer, 1, (size_t)footer_bytes, f) !=
            (size_t)footer_bytes) {
        ok = 0;
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    free(game_data);
    if (!ok) {
        remove(out);
        fprintf(stderr, "standalone_fixture: failed to write %s\n", out);
        return 1;
    }
#if !defined(_WIN32)
    chmod(out, 0755);
#endif
    return 0;
}
