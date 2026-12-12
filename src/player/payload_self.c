/*
 * Desktop self-executable payload reader (ADR 0077).
 *
 * Only the trailing footer and the declared payload region are read; the
 * player never loads its whole executable. No mmap, no temporary file.
 */
#include "player/payload_self.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if !defined(__EMSCRIPTEN__)

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

static int64_t self_tell(FILE *f) {
#if defined(_WIN32)
    return (int64_t)_ftelli64(f);
#else
    return (int64_t)ftello(f);
#endif
}

static int self_seek(FILE *f, int64_t offset, int whence) {
#if defined(_WIN32)
    return _fseeki64(f, offset, whence);
#else
    return fseeko(f, (off_t)offset, whence);
#endif
}

static FILE *open_self(void) {
#if defined(__linux__)
    /* Opening the proc entry avoids argv[0] path and cwd assumptions. */
    return fopen("/proc/self/exe", "rb");
#elif defined(__APPLE__)
    uint32_t cap = 1024;
    for (int attempt = 0; attempt < 8; attempt++) {
        char *path = malloc((size_t)cap);
        if (!path) {
            return NULL;
        }
        uint32_t size = cap;
        if (_NSGetExecutablePath(path, &size) == 0) {
            FILE *f = fopen(path, "rb");
            free(path);
            return f;
        }
        free(path);
        if (size <= cap) {
            return NULL;
        }
        cap = size;
    }
    return NULL;
#elif defined(_WIN32)
    DWORD cap = 1024;
    for (int attempt = 0; attempt < 8; attempt++) {
        wchar_t *path = malloc((size_t)cap * sizeof(wchar_t));
        if (!path) {
            return NULL;
        }
        DWORD n = GetModuleFileNameW(NULL, path, cap);
        if (n == 0) {
            free(path);
            return NULL;
        }
        if (n < cap) {
            FILE *f = _wfopen(path, L"rb");
            free(path);
            return f;
        }
        free(path);
        cap *= 2;
    }
    return NULL;
#else
    return NULL;
#endif
}

efx_payload_status efx_payload_self_read(uint8_t **out_data,
                                         size_t *out_size) {
    if (out_data) {
        *out_data = NULL;
    }
    if (out_size) {
        *out_size = 0;
    }
    if (!out_data || !out_size) {
        return EFX_PAYLOAD_NONE;
    }
    FILE *f = open_self();
    if (!f) {
        return EFX_PAYLOAD_NONE;
    }
    if (self_seek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return EFX_PAYLOAD_NONE;
    }
    int64_t file_size = self_tell(f);
    if (file_size < (int64_t)EFX_PAYLOAD_FOOTER_SIZE) {
        fclose(f);
        return EFX_PAYLOAD_NONE;
    }
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    if (self_seek(f, file_size - (int64_t)EFX_PAYLOAD_FOOTER_SIZE,
                  SEEK_SET) != 0 ||
        fread(footer, 1, sizeof(footer), f) != sizeof(footer)) {
        fclose(f);
        return EFX_PAYLOAD_NONE;
    }
    efx_payload info;
    efx_payload_status status =
        efx_payload_decode_footer(footer, (uint64_t)file_size, &info);
    if (status != EFX_PAYLOAD_OK) {
        fclose(f);
        return status;
    }
    if (info.size > (uint64_t)SIZE_MAX) {
        fclose(f);
        return EFX_PAYLOAD_ERR_LIMIT;
    }
    size_t size = (size_t)info.size;
    uint8_t *data = malloc(size);
    if (!data) {
        fclose(f);
        return EFX_PAYLOAD_ERR_NOMEM;
    }
    if (info.offset > (uint64_t)INT64_MAX ||
        self_seek(f, (int64_t)info.offset, SEEK_SET) != 0 ||
        fread(data, 1, size, f) != size) {
        free(data);
        fclose(f);
        return EFX_PAYLOAD_ERR_IO;
    }
    fclose(f);
    *out_data = data;
    *out_size = size;
    return EFX_PAYLOAD_OK;
}

#else /* __EMSCRIPTEN__ */

efx_payload_status efx_payload_self_read(uint8_t **out_data,
                                         size_t *out_size) {
    if (out_data) {
        *out_data = NULL;
    }
    if (out_size) {
        *out_size = 0;
    }
    return EFX_PAYLOAD_NONE;
}

#endif
