/*
 * Standalone payload envelope decoder (ADR 0077).
 *
 * The footer is always little-endian, independent of host byte order:
 *   [0..8)  payload_size (u64)
 *   [8..12) format_version (u32)
 *   [12..16) flags (u32)
 *   [16..24) "EFXPKG1\0"
 */
#include "resource/payload.h"
#include "resource/resource.h"

/* miniz's header defines static inline zlib-compat shims that this TU does
 * not call; suppress the unused-function diagnostics (as with stb). */
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "miniz.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#include <string.h>

static const uint8_t payload_magic[EFX_PAYLOAD_MAGIC_SIZE] = {
    'E', 'F', 'X', 'P', 'K', 'G', '1', 0};

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t read_le64(const uint8_t *p) {
    return (uint64_t)read_le32(p) | ((uint64_t)read_le32(p + 4) << 32);
}

static void write_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xff);
    p[1] = (uint8_t)((v >> 8) & 0xff);
    p[2] = (uint8_t)((v >> 16) & 0xff);
    p[3] = (uint8_t)((v >> 24) & 0xff);
}

static void write_le64(uint8_t *p, uint64_t v) {
    write_le32(p, (uint32_t)(v & 0xffffffffu));
    write_le32(p + 4, (uint32_t)(v >> 32));
}

/* A trailer is a payload candidate even when its magic is damaged, provided
 * the remaining fields describe a plausible version-1 envelope. This keeps a
 * plain player's trailing bytes in the "no payload" case. */
static int trailer_plausible(uint32_t version, uint32_t flags, uint64_t size,
                             uint64_t file_size) {
    if (version != EFX_PAYLOAD_VERSION || flags != 0) {
        return 0;
    }
    if (size == 0 || size > (uint64_t)EFX_RESOURCE_MAX_ARCHIVE_BYTES) {
        return 0;
    }
    if (size > file_size) {
        return 0;
    }
    if (file_size - size < EFX_PAYLOAD_FOOTER_SIZE) {
        return 0;
    }
    return file_size - size - EFX_PAYLOAD_FOOTER_SIZE > 0;
}

efx_payload_status efx_payload_decode_footer(const uint8_t *footer,
                                             uint64_t file_size,
                                             efx_payload *out) {
    if (!footer || file_size < EFX_PAYLOAD_FOOTER_SIZE) {
        return EFX_PAYLOAD_ERR_TRUNCATED;
    }
    uint64_t size = read_le64(footer);
    uint32_t version = read_le32(footer + 8);
    uint32_t flags = read_le32(footer + 12);
    int magic_ok =
        memcmp(footer + 16, payload_magic, EFX_PAYLOAD_MAGIC_SIZE) == 0;

    if (!magic_ok) {
        return trailer_plausible(version, flags, size, file_size)
                   ? EFX_PAYLOAD_ERR_MAGIC
                   : EFX_PAYLOAD_NONE;
    }
    if (version != EFX_PAYLOAD_VERSION) {
        return EFX_PAYLOAD_ERR_VERSION;
    }
    if (flags != 0) {
        return EFX_PAYLOAD_ERR_FLAGS;
    }
    if (size == 0) {
        return EFX_PAYLOAD_ERR_SIZE;
    }
    if (size > (uint64_t)EFX_RESOURCE_MAX_ARCHIVE_BYTES) {
        return EFX_PAYLOAD_ERR_LIMIT;
    }
    if (size > file_size ||
        file_size - size < EFX_PAYLOAD_FOOTER_SIZE) {
        return EFX_PAYLOAD_ERR_RANGE;
    }
    uint64_t offset = file_size - size - EFX_PAYLOAD_FOOTER_SIZE;
    if (offset == 0) {
        return EFX_PAYLOAD_ERR_RANGE;
    }
    if (out) {
        out->offset = offset;
        out->size = size;
        out->version = version;
        out->flags = flags;
    }
    return EFX_PAYLOAD_OK;
}

void efx_payload_write_footer(uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE],
                              uint64_t payload_size) {
    if (!footer) {
        return;
    }
    write_le64(footer, payload_size);
    write_le32(footer + 8, EFX_PAYLOAD_VERSION);
    write_le32(footer + 12, 0);
    memcpy(footer + 16, payload_magic, EFX_PAYLOAD_MAGIC_SIZE);
}

static size_t payload_discard(void *opaque, mz_uint64 file_ofs,
                              const void *buf, size_t n) {
    (void)opaque;
    (void)file_ofs;
    (void)buf;
    return n;
}

efx_payload_status efx_payload_validate_archive(const uint8_t *data,
                                                size_t size) {
    if (!data || size == 0) {
        return EFX_PAYLOAD_ERR_ARCHIVE;
    }
    if (size > (size_t)EFX_RESOURCE_MAX_ARCHIVE_BYTES) {
        return EFX_PAYLOAD_ERR_LIMIT;
    }
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_mem(&zip, data, size, 0)) {
        return EFX_PAYLOAD_ERR_ARCHIVE;
    }
    int idx = mz_zip_reader_locate_file(&zip, "main.js", NULL, 0);
    if (idx < 0) {
        mz_zip_reader_end(&zip);
        return EFX_PAYLOAD_ERR_ENTRY;
    }
    mz_zip_archive_file_stat st;
    if (!mz_zip_reader_file_stat(&zip, (mz_uint)idx, &st) ||
        st.m_is_directory || st.m_is_encrypted) {
        mz_zip_reader_end(&zip);
        return EFX_PAYLOAD_ERR_ENTRY;
    }
    if (!mz_zip_reader_extract_to_callback(&zip, (mz_uint)idx,
                                           payload_discard, NULL, 0)) {
        mz_zip_reader_end(&zip);
        return EFX_PAYLOAD_ERR_ENTRY;
    }
    mz_zip_reader_end(&zip);
    return EFX_PAYLOAD_OK;
}

const char *efx_payload_status_message(efx_payload_status status) {
    switch (status) {
    case EFX_PAYLOAD_NONE:
        return "no payload";
    case EFX_PAYLOAD_OK:
        return "ok";
    case EFX_PAYLOAD_ERR_TRUNCATED:
        return "truncated";
    case EFX_PAYLOAD_ERR_MAGIC:
        return "bad magic";
    case EFX_PAYLOAD_ERR_VERSION:
        return "unsupported format version";
    case EFX_PAYLOAD_ERR_FLAGS:
        return "unsupported flags";
    case EFX_PAYLOAD_ERR_SIZE:
        return "zero payload size";
    case EFX_PAYLOAD_ERR_LIMIT:
        return "payload exceeds the archive size limit";
    case EFX_PAYLOAD_ERR_RANGE:
        return "payload size does not fit the file";
    case EFX_PAYLOAD_ERR_ARCHIVE:
        return "not a readable zip archive";
    case EFX_PAYLOAD_ERR_ENTRY:
        return "no readable main.js";
    case EFX_PAYLOAD_ERR_IO:
        return "read failure";
    case EFX_PAYLOAD_ERR_NOMEM:
        return "out of memory";
    default:
        return "unknown payload error";
    }
}
