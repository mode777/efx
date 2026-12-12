#ifndef EFX_PAYLOAD_H
#define EFX_PAYLOAD_H

/*
 * Standalone payload envelope (ADR 0077): the game zip appended to a prebuilt
 * player binary, followed by a fixed 24-byte little-endian footer.
 *
 * Pure C (ADR 0003 module walls): no player, quickjs, sokol, or filesystem.
 * Decoding works over caller-provided buffers and miniz, so the rejection
 * matrix is unit-testable with synthetic data on every target.
 */

#include <stddef.h>
#include <stdint.h>

#define EFX_PAYLOAD_FOOTER_SIZE 24u
#define EFX_PAYLOAD_VERSION 1u
#define EFX_PAYLOAD_MAGIC_SIZE 8u
#define EFX_PAYLOAD_MAGIC "EFXPKG1"

typedef enum {
    EFX_PAYLOAD_NONE = 0,        /* trailing bytes are not a payload trailer */
    EFX_PAYLOAD_OK,
    EFX_PAYLOAD_ERR_TRUNCATED,   /* file smaller than a footer */
    EFX_PAYLOAD_ERR_MAGIC,       /* plausible trailer, damaged magic */
    EFX_PAYLOAD_ERR_VERSION,
    EFX_PAYLOAD_ERR_FLAGS,
    EFX_PAYLOAD_ERR_SIZE,        /* declared payload size is zero */
    EFX_PAYLOAD_ERR_LIMIT,       /* declared payload exceeds the archive cap */
    EFX_PAYLOAD_ERR_RANGE,       /* declared payload does not fit the file */
    EFX_PAYLOAD_ERR_ARCHIVE,     /* region is not a readable zip archive */
    EFX_PAYLOAD_ERR_ENTRY,       /* archive has no readable main.js */
    EFX_PAYLOAD_ERR_IO,          /* payload bytes could not be read */
    EFX_PAYLOAD_ERR_NOMEM
} efx_payload_status;

typedef struct {
    uint64_t offset; /* absolute start of the zip in the artifact */
    uint64_t size;   /* exact zip byte length */
    uint32_t version;
    uint32_t flags;
} efx_payload;

/* Decodes the 24-byte footer at `footer` for a file of `file_size` bytes.
 * Returns EFX_PAYLOAD_NONE when the trailing bytes are not a plausible
 * version-1 trailer, an EFX_PAYLOAD_ERR_* for a candidate that fails
 * validation, or EFX_PAYLOAD_OK with *out filled in. */
efx_payload_status efx_payload_decode_footer(const uint8_t *footer,
                                             uint64_t file_size,
                                             efx_payload *out);

/* Writes the canonical 24-byte little-endian trailer for `payload_size`. */
void efx_payload_write_footer(uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE],
                              uint64_t payload_size);

/* Validates that `data`/`size` opens as a zip with a readable, unencrypted,
 * non-directory `main.js` entry. */
efx_payload_status efx_payload_validate_archive(const uint8_t *data,
                                                size_t size);

/* Human-readable diagnostic for a status (never NULL). */
const char *efx_payload_status_message(efx_payload_status status);

#endif
