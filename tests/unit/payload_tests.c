/*
 * Headless tests for the standalone payload envelope and the memory-backed
 * resource root (ADR 0077). Fixture zips are embedded at configure time so the
 * suite runs on every target, including Emscripten under Node.
 */
#include "resource/payload.h"
#include "resource/resource.h"

#include <stdlib.h>
#include <string.h>

#include "../test_support.h"
#include "efx_payload_fixtures.h"

static uint64_t valid_file_size(uint64_t payload_size) {
    return 4096u + payload_size + EFX_PAYLOAD_FOOTER_SIZE;
}

static int decode_valid(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, EFX_TEST_PAYLOAD_GAME_SIZE);
    efx_payload out;
    uint64_t file_size = valid_file_size(EFX_TEST_PAYLOAD_GAME_SIZE);
    efx_payload_status st =
        efx_payload_decode_footer(footer, file_size, &out);
    if (st != EFX_PAYLOAD_OK) return fail("valid footer status");
    if (out.offset != 4096u || out.size != EFX_TEST_PAYLOAD_GAME_SIZE ||
        out.version != EFX_PAYLOAD_VERSION || out.flags != 0) {
        return fail("valid footer fields");
    }
    return 0;
}

static int decode_no_payload(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    memset(footer, 0xa5, sizeof(footer));
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(footer, 4096, &out);
    return st == EFX_PAYLOAD_NONE ? 0 : fail("random trailer should be none");
}

static int decode_bad_magic(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, EFX_TEST_PAYLOAD_GAME_SIZE);
    footer[16] ^= 0xff;
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(
        footer, valid_file_size(EFX_TEST_PAYLOAD_GAME_SIZE), &out);
    return st == EFX_PAYLOAD_ERR_MAGIC ? 0 : fail("bad magic status");
}

static int decode_bad_version(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, EFX_TEST_PAYLOAD_GAME_SIZE);
    footer[8] = 2;
    footer[9] = footer[10] = footer[11] = 0;
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(
        footer, valid_file_size(EFX_TEST_PAYLOAD_GAME_SIZE), &out);
    return st == EFX_PAYLOAD_ERR_VERSION ? 0 : fail("version status");
}

static int decode_bad_flags(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, EFX_TEST_PAYLOAD_GAME_SIZE);
    footer[12] = 1;
    footer[13] = footer[14] = footer[15] = 0;
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(
        footer, valid_file_size(EFX_TEST_PAYLOAD_GAME_SIZE), &out);
    return st == EFX_PAYLOAD_ERR_FLAGS ? 0 : fail("flags status");
}

static int decode_zero_size(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, 0);
    efx_payload out;
    efx_payload_status st =
        efx_payload_decode_footer(footer, 4096, &out);
    return st == EFX_PAYLOAD_ERR_SIZE ? 0 : fail("zero size status");
}

static int decode_oversized(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    uint64_t size = (uint64_t)EFX_RESOURCE_MAX_ARCHIVE_BYTES + 1u;
    efx_payload_write_footer(footer, size);
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(footer, size + 4096,
                                                      &out);
    return st == EFX_PAYLOAD_ERR_LIMIT ? 0 : fail("oversized status");
}

static int decode_truncated(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, 100);
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(footer, 12, &out);
    return st == EFX_PAYLOAD_ERR_TRUNCATED ? 0 : fail("truncated status");
}

static int decode_offset_zero(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, 100);
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(
        footer, 100u + EFX_PAYLOAD_FOOTER_SIZE, &out);
    return st == EFX_PAYLOAD_ERR_RANGE ? 0 : fail("offset zero status");
}

static int decode_range(void) {
    uint8_t footer[EFX_PAYLOAD_FOOTER_SIZE];
    efx_payload_write_footer(footer, 1000);
    efx_payload out;
    efx_payload_status st = efx_payload_decode_footer(footer, 500, &out);
    return st == EFX_PAYLOAD_ERR_RANGE ? 0 : fail("range status");
}

static int validate_valid(void) {
    efx_payload_status st =
        efx_payload_validate_archive(EFX_TEST_PAYLOAD_GAME,
                                     EFX_TEST_PAYLOAD_GAME_SIZE);
    return st == EFX_PAYLOAD_OK ? 0 : fail("valid archive status");
}

static int validate_not_zip(void) {
    static const uint8_t bytes[] = "not a zip archive";
    efx_payload_status st =
        efx_payload_validate_archive(bytes, sizeof(bytes) - 1);
    return st == EFX_PAYLOAD_ERR_ARCHIVE ? 0 : fail("non-zip status");
}

static int validate_no_main(void) {
    efx_payload_status st =
        efx_payload_validate_archive(EFX_TEST_PAYLOAD_NO_ENTRY,
                                     EFX_TEST_PAYLOAD_NO_ENTRY_SIZE);
    return st == EFX_PAYLOAD_ERR_ENTRY ? 0 : fail("missing main.js status");
}

static int validate_empty(void) {
    if (efx_payload_validate_archive(NULL, 0) != EFX_PAYLOAD_ERR_ARCHIVE)
        return fail("NULL archive status");
    return 0;
}

static int memory_read(void) {
    int err = -1;
    efx_resource *r =
        efx_resource_open_memory(EFX_TEST_PAYLOAD_GAME,
                                 EFX_TEST_PAYLOAD_GAME_SIZE, &err);
    if (!r || err != EFX_RESOURCE_OK) return fail("open memory root");
    if (!efx_resource_is_zip(r)) {
        efx_resource_close(r);
        return fail("memory root not a zip");
    }
    size_t size = 0;
    uint8_t *bytes = efx_resource_read(r, "main.js", &size, &err);
    if (!bytes || err != EFX_RESOURCE_OK || size == 0) {
        efx_resource_free(bytes);
        efx_resource_close(r);
        return fail("read main.js from memory");
    }
    efx_resource_free(bytes);
    char *text = efx_resource_read_text(r, "main.js", &err);
    if (!text || err != EFX_RESOURCE_OK) {
        efx_resource_free(text);
        efx_resource_close(r);
        return fail("read main.js text from memory");
    }
    efx_resource_free(text);
    efx_resource_close(r);
    return 0;
}

static int memory_missing(void) {
    int err = -1;
    efx_resource *r =
        efx_resource_open_memory(EFX_TEST_PAYLOAD_GAME,
                                 EFX_TEST_PAYLOAD_GAME_SIZE, &err);
    if (!r) return fail("open memory root");
    uint8_t *bytes = efx_resource_read(r, "nope.txt", NULL, &err);
    efx_resource_close(r);
    if (bytes) {
        efx_resource_free(bytes);
        return fail("missing entry returned data");
    }
    return err == EFX_RESOURCE_ERR_NOTFOUND ? 0 : fail("missing entry code");
}

static int memory_no_main(void) {
    int err = -1;
    efx_resource *r =
        efx_resource_open_memory(EFX_TEST_PAYLOAD_NO_ENTRY,
                                 EFX_TEST_PAYLOAD_NO_ENTRY_SIZE, &err);
    if (!r) return fail("open memory no-main root");
    uint8_t *bytes = efx_resource_read(r, "main.js", NULL, &err);
    efx_resource_close(r);
    if (bytes) {
        efx_resource_free(bytes);
        return fail("missing main.js returned data");
    }
    return err == EFX_RESOURCE_ERR_NOTFOUND ? 0 : fail("missing main.js code");
}

static int memory_path_safety(void) {
    int err = -1;
    efx_resource *r =
        efx_resource_open_memory(EFX_TEST_PAYLOAD_GAME,
                                 EFX_TEST_PAYLOAD_GAME_SIZE, &err);
    if (!r) return fail("open memory root");
    const char *bad[] = {"../main.js", "/main.js", "a/../../b", ""};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        err = EFX_RESOURCE_OK;
        uint8_t *bytes = efx_resource_read(r, bad[i], NULL, &err);
        if (bytes) {
            efx_resource_free(bytes);
            efx_resource_close(r);
            return fail("escaping memory path was read");
        }
        if (err != EFX_RESOURCE_ERR_PATH) {
            efx_resource_close(r);
            return fail("escaping memory path code");
        }
    }
    efx_resource_close(r);
    return 0;
}

static int memory_invalid(void) {
    int err = EFX_RESOURCE_OK;
    if (efx_resource_open_memory(NULL, 0, &err) != NULL ||
        err != EFX_RESOURCE_ERR_OPEN) {
        return fail("NULL memory range accepted");
    }
    static const uint8_t bytes[] = "not a zip";
    err = EFX_RESOURCE_OK;
    if (efx_resource_open_memory(bytes, sizeof(bytes) - 1, &err) != NULL ||
        err != EFX_RESOURCE_ERR_OPEN) {
        return fail("invalid memory range accepted");
    }
    return 0;
}

static int memory_borrowed(void) {
    uint8_t first = EFX_TEST_PAYLOAD_GAME[0];
    uint8_t last = EFX_TEST_PAYLOAD_GAME[EFX_TEST_PAYLOAD_GAME_SIZE - 1];
    int err = -1;
    efx_resource *r =
        efx_resource_open_memory(EFX_TEST_PAYLOAD_GAME,
                                 EFX_TEST_PAYLOAD_GAME_SIZE, &err);
    if (!r) return fail("open memory root");
    efx_resource_close(r);
    if (EFX_TEST_PAYLOAD_GAME[0] != first ||
        EFX_TEST_PAYLOAD_GAME[EFX_TEST_PAYLOAD_GAME_SIZE - 1] != last) {
        return fail("memory root modified caller buffer");
    }
    return 0;
}

static int status_messages(void) {
    for (int i = EFX_PAYLOAD_NONE; i <= EFX_PAYLOAD_ERR_NOMEM; i++) {
        const char *msg = efx_payload_status_message((efx_payload_status)i);
        if (!msg || !msg[0]) return fail("empty status message");
    }
    return 0;
}

static const efx_test_case cases[] = {
    EFX_CASE(decode_valid),
    EFX_CASE(decode_no_payload),
    EFX_CASE(decode_bad_magic),
    EFX_CASE(decode_bad_version),
    EFX_CASE(decode_bad_flags),
    EFX_CASE(decode_zero_size),
    EFX_CASE(decode_oversized),
    EFX_CASE(decode_truncated),
    EFX_CASE(decode_offset_zero),
    EFX_CASE(decode_range),
    EFX_CASE(validate_valid),
    EFX_CASE(validate_not_zip),
    EFX_CASE(validate_no_main),
    EFX_CASE(validate_empty),
    EFX_CASE(memory_read),
    EFX_CASE(memory_missing),
    EFX_CASE(memory_no_main),
    EFX_CASE(memory_path_safety),
    EFX_CASE(memory_invalid),
    EFX_CASE(memory_borrowed),
    EFX_CASE(status_messages),
};

int main(int argc, char **argv) {
    return efx_test_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
}
