/*
 * efx_pack (ADR 0077): combine a prebuilt player with a game zip and the
 * standalone payload footer. Dependency-free host tool: copies bytes, never
 * compiles, signs, or rewrites the inputs.
 */
#include "resource/payload.h"
#include "resource/resource.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

typedef enum { PLATFORM_WINDOWS, PLATFORM_LINUX, PLATFORM_MACOS } platform;

typedef struct {
    const char *player;
    const char *game;
    const char *name;
    const char *out;
    platform plat;
    int have_platform;
} options;

static int usage(void) {
    fprintf(stderr,
            "usage: efx_pack --player <file> --game <zip> --name <name>\n"
            "                --platform windows|linux|macos --out <dir>\n");
    return 1;
}

static int is_valid_name(const char *name) {
    if (!name || !name[0] || strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0) {
        return 0;
    }
    for (const char *p = name; *p; p++) {
        char c = *p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) {
            return 0;
        }
    }
    return 1;
}

static char *dupstr(const char *s) {
    size_t n = strlen(s) + 1;
    char *out = malloc(n);
    if (out) {
        memcpy(out, s, n);
    }
    return out;
}

static int make_dir(const char *path) {
#if defined(_WIN32)
    if (_mkdir(path) == 0 || errno == EEXIST) {
        return 1;
    }
#else
    if (mkdir(path, 0755) == 0 || errno == EEXIST) {
        return 1;
    }
#endif
    return 0;
}

/* Create `path` and any missing parents. Drive prefixes ("C:") and leading
 * separators are skipped; forward and backward slashes both split. */
static int ensure_dir(const char *path) {
    if (!path || !path[0]) {
        return 0;
    }
    char *tmp = dupstr(path);
    if (!tmp) {
        return 0;
    }
    for (char *p = tmp; *p; p++) {
        if (*p == '/' || *p == '\\') {
            char saved = *p;
            *p = '\0';
            int skip = (p == tmp) || (p == tmp + 2 && tmp[1] == ':') ||
                       tmp[0] == '\0';
            if (!skip && !make_dir(tmp)) {
                free(tmp);
                return 0;
            }
            *p = saved;
        }
    }
    int ok = make_dir(tmp);
    free(tmp);
    return ok;
}

#if defined(_WIN32)
static int64_t file_size_of(FILE *f) {
    return (int64_t)_ftelli64(f);
}
static int seek_to(FILE *f, int64_t offset, int whence) {
    return _fseeki64(f, offset, whence);
}
#else
static int64_t file_size_of(FILE *f) {
    return (int64_t)ftello(f);
}
static int seek_to(FILE *f, int64_t offset, int whence) {
    return fseeko(f, (off_t)offset, whence);
}
#endif

static int read_file_capped(const char *path, uint64_t cap, uint8_t **out,
                            size_t *out_size) {
    *out = NULL;
    *out_size = 0;
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "efx_pack: cannot open %s\n", path);
        return 0;
    }
    if (seek_to(f, 0, SEEK_END) != 0) {
        fclose(f);
        fprintf(stderr, "efx_pack: cannot size %s\n", path);
        return 0;
    }
    int64_t n = file_size_of(f);
    if (n <= 0 || (uint64_t)n > cap) {
        fclose(f);
        fprintf(stderr, "efx_pack: %s is empty or exceeds the %llu-byte cap\n",
                path, (unsigned long long)cap);
        return 0;
    }
    if (seek_to(f, 0, SEEK_SET) != 0) {
        fclose(f);
        fprintf(stderr, "efx_pack: cannot rewind %s\n", path);
        return 0;
    }
    uint8_t *data = malloc((size_t)n);
    if (!data) {
        fclose(f);
        fprintf(stderr, "efx_pack: out of memory reading %s\n", path);
        return 0;
    }
    if (fread(data, 1, (size_t)n, f) != (size_t)n) {
        free(data);
        fclose(f);
        fprintf(stderr, "efx_pack: short read from %s\n", path);
        return 0;
    }
    fclose(f);
    *out = data;
    *out_size = (size_t)n;
    return 1;
}

static int copy_stream(const char *src, FILE *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) {
        fprintf(stderr, "efx_pack: cannot open player %s\n", src);
        return 0;
    }
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, dst) != n) {
            fclose(in);
            fprintf(stderr, "efx_pack: write failed\n");
            return 0;
        }
    }
    int ok = !ferror(in);
    if (!ok) {
        fprintf(stderr, "efx_pack: read failed from %s\n", src);
    }
    fclose(in);
    return ok;
}

static int write_packed(const char *player, const uint8_t *game,
                        size_t game_size, const char *dst, const char *name,
                        const char *plist_path) {
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fprintf(stderr, "efx_pack: cannot create %s\n", dst);
        return 0;
    }
    int ok = copy_stream(player, out);
    if (ok && fwrite(game, 1, game_size, out) != game_size) {
        fprintf(stderr, "efx_pack: write failed for %s\n", dst);
        ok = 0;
    }
    if (ok) {
        uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
        efx_payload_write_footer(footer, (uint64_t)game_size);
        if (fwrite(footer, 1, sizeof(footer), out) != sizeof(footer)) {
            fprintf(stderr, "efx_pack: write failed for %s\n", dst);
            ok = 0;
        }
    }
    if (fclose(out) != 0) {
        ok = 0;
    }
    if (!ok) {
        remove(dst);
        return 0;
    }
#if !defined(_WIN32)
    if (chmod(dst, 0755) != 0) {
        fprintf(stderr, "efx_pack: cannot mark %s executable\n", dst);
        remove(dst);
        return 0;
    }
#endif
    if (plist_path) {
        FILE *plist = fopen(plist_path, "wb");
        if (!plist) {
            fprintf(stderr, "efx_pack: cannot create %s\n", plist_path);
            return 0;
        }
        if (fprintf(
                plist,
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                "<plist version=\"1.0\">\n"
                "<dict>\n"
                "    <key>CFBundleExecutable</key>\n"
                "    <string>%s</string>\n"
                "    <key>CFBundleIdentifier</key>\n"
                "    <string>org.efx.%s</string>\n"
                "    <key>CFBundleName</key>\n"
                "    <string>%s</string>\n"
                "    <key>CFBundlePackageType</key>\n"
                "    <string>APPL</string>\n"
                "    <key>CFBundleShortVersionString</key>\n"
                "    <string>1.0</string>\n"
                "    <key>CFBundleVersion</key>\n"
                "    <string>1</string>\n"
                "    <key>NSHighResolutionCapable</key>\n"
                "    <true/>\n"
                "</dict>\n"
                "</plist>\n",
                name, name, name) < 0) {
            fclose(plist);
            fprintf(stderr, "efx_pack: write failed for %s\n", plist_path);
            return 0;
        }
        if (fclose(plist) != 0) {
            fprintf(stderr, "efx_pack: write failed for %s\n", plist_path);
            return 0;
        }
    }
    return 1;
}

int main(int argc, char **argv) {
    options o;
    memset(&o, 0, sizeof(o));
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--player") == 0 && i + 1 < argc) {
            o.player = argv[++i];
        } else if (strcmp(arg, "--game") == 0 && i + 1 < argc) {
            o.game = argv[++i];
        } else if (strcmp(arg, "--name") == 0 && i + 1 < argc) {
            o.name = argv[++i];
        } else if (strcmp(arg, "--out") == 0 && i + 1 < argc) {
            o.out = argv[++i];
        } else if (strcmp(arg, "--platform") == 0 && i + 1 < argc) {
            const char *p = argv[++i];
            if (strcmp(p, "windows") == 0) {
                o.plat = PLATFORM_WINDOWS;
            } else if (strcmp(p, "linux") == 0) {
                o.plat = PLATFORM_LINUX;
            } else if (strcmp(p, "macos") == 0) {
                o.plat = PLATFORM_MACOS;
            } else {
                return usage();
            }
            o.have_platform = 1;
        } else {
            return usage();
        }
    }
    if (!o.player || !o.game || !o.name || !o.out || !o.have_platform) {
        return usage();
    }
    if (!is_valid_name(o.name)) {
        fprintf(stderr, "efx_pack: invalid artifact name: %s\n", o.name);
        return 1;
    }
    uint8_t *game = NULL;
    size_t game_size = 0;
    if (!read_file_capped(o.game, EFX_RESOURCE_MAX_ARCHIVE_BYTES, &game,
                          &game_size)) {
        return 1;
    }
    efx_payload_status status = efx_payload_validate_archive(game, game_size);
    if (status != EFX_PAYLOAD_OK) {
        fprintf(stderr, "efx_pack: game archive is invalid: %s\n",
                efx_payload_status_message(status));
        free(game);
        return 1;
    }
    if (!ensure_dir(o.out)) {
        fprintf(stderr, "efx_pack: cannot create output directory %s\n", o.out);
        free(game);
        return 1;
    }

    int ok = 0;
    if (o.plat == PLATFORM_MACOS) {
        size_t need = strlen(o.out) + strlen(o.name) + 40;
        char *app = malloc(need);
        char *contents = malloc(need);
        char *macos = malloc(need);
        char *exe = malloc(need);
        char *plist = malloc(need);
        if (app && contents && macos && exe && plist) {
            snprintf(app, need, "%s/%s.app", o.out, o.name);
            snprintf(contents, need, "%s/Contents", app);
            snprintf(macos, need, "%s/MacOS", contents);
            snprintf(exe, need, "%s/%s", macos, o.name);
            snprintf(plist, need, "%s/Info.plist", contents);
            if (strcmp(exe, o.player) == 0 || strcmp(exe, o.game) == 0) {
                fprintf(stderr, "efx_pack: output would overwrite an input\n");
            } else {
                ok = ensure_dir(macos) && write_packed(o.player, game,
                                                       game_size, exe, o.name,
                                                       plist);
            }
        }
        free(app);
        free(contents);
        free(macos);
        free(exe);
        free(plist);
    } else {
        const char *suffix = o.plat == PLATFORM_WINDOWS ? ".exe" : "";
        size_t need = strlen(o.out) + strlen(o.name) + strlen(suffix) + 2;
        char *artifact = malloc(need);
        if (artifact) {
            snprintf(artifact, need, "%s/%s%s", o.out, o.name, suffix);
            if (strcmp(artifact, o.player) == 0 ||
                strcmp(artifact, o.game) == 0) {
                fprintf(stderr, "efx_pack: output would overwrite an input\n");
            } else {
                ok = write_packed(o.player, game, game_size, artifact, NULL,
                                  NULL);
            }
            free(artifact);
        }
    }
    free(game);
    if (!ok) {
        fprintf(stderr, "efx_pack: failed to produce the artifact\n");
        return 1;
    }
    return 0;
}
