# Spec Delta

## ADDED Requirements

### Requirement: Memory-backed zip resource root

The resource provider SHALL support opening a zip archive that already resides
in caller-provided memory, as a sibling of the directory and zip-file roots.
The entry point is
`efx_resource *efx_resource_open_memory(const uint8_t *data, size_t size, int *err)`.
A provider opened this way SHALL behave exactly like a zip-file root for
`read`, `read_text`, `exists`, `is_zip`, and the relative-path safety rules: it
SHALL address entries by root-relative forward-slash paths, reject absolute or
parent-escaping paths, and return the same error codes. It SHALL perform no
filesystem access and SHALL NOT require or create a temporary file.

The provider SHALL borrow `data`; it SHALL NOT copy, modify, or free the
buffer, and closing the provider SHALL NOT free it. The caller SHALL keep the
buffer valid and unmodified until the provider is closed. A NULL pointer, a
zero size, or a region that does not open as a valid zip archive SHALL produce
NULL with `EFX_RESOURCE_ERR_OPEN`; no partially usable provider SHALL be
returned. A valid archive without `main.js` still opens, and reading `main.js`
from it SHALL fail with `EFX_RESOURCE_ERR_NOTFOUND`, matching the file-backed
zip behavior.

The memory root SHALL be part of the shared resource core on every target,
including Emscripten; it SHALL NOT depend on the desktop self-executable boot.

#### Scenario: Read entries from an in-memory zip

- **WHEN** a provider is opened over a zip buffer containing `main.js` and
  other resources
- **THEN** reads and existence checks resolve those entries exactly as they do
  for the same bytes opened as a zip file

#### Scenario: Caller owns the buffer

- **WHEN** a provider opened over a caller buffer is closed
- **THEN** the caller's buffer is neither freed nor modified

#### Scenario: Invalid archive is rejected

- **WHEN** the memory range is empty, NULL, or not a valid zip archive
- **THEN** opening fails with `EFX_RESOURCE_ERR_OPEN` and returns no provider

#### Scenario: Missing entry script is a normal miss

- **WHEN** a valid in-memory zip has no `main.js`
- **THEN** the provider opens and reading `main.js` fails with
  `EFX_RESOURCE_ERR_NOTFOUND`

#### Scenario: Path safety is unchanged

- **WHEN** an entry path is absolute or contains a parent-directory segment
- **THEN** the memory-backed provider rejects it with the same path error as a
  file-backed root

#### Scenario: Available on Emscripten

- **WHEN** the Emscripten build opens a zip from a caller-provided memory range
- **THEN** the memory root reads entries without filesystem or temporary-file
  access
