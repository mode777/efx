#ifndef EFX_PAYLOAD_SELF_H
#define EFX_PAYLOAD_SELF_H

#include "resource/payload.h"

/*
 * Reads the standalone payload appended to the running desktop executable
 * (ADR 0077). Returns EFX_PAYLOAD_NONE when the executable has no payload or
 * cannot be inspected, EFX_PAYLOAD_OK with a malloc'd payload buffer (free
 * with free) and its size, or an EFX_PAYLOAD_ERR_* when a validated footer's
 * payload cannot be read. Desktop only; the implementation is empty on
 * Emscripten.
 */

efx_payload_status efx_payload_self_read(uint8_t **out_data,
                                         size_t *out_size);

#endif
