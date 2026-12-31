# resource-loading

## Purpose

Defines how the player locates and reads game resources from a resource root
(a directory or a zip archive), decodes text and images into engine resources,
and — on the web — mounts a host-provided resource archive before the entry
script runs, so the script-facing API stays synchronous on every target.

## Requirements

### Requirement: Resource root may be a directory or a zip archive

The player SHALL accept, as its resource root, either a directory or a zip
archive file. The same relative paths SHALL resolve identically against both
kinds of root, and `main.js` SHALL be read from the root through the same
mechanism as any other resource. A root that does not exist, or a zip archive
that cannot be opened, SHALL produce a diagnostic and a non-zero exit.

#### Scenario: Directory root
- **WHEN** the player is launched with a directory containing `main.js` and
  other resources
- **THEN** scripts load those resources by their paths relative to the root

#### Scenario: Zip root
- **WHEN** the player is launched with a zip archive whose entries include
  `main.js` and other resources
- **THEN** scripts load those resources by their paths relative to the archive
  root, with the same behavior as a directory root

#### Scenario: Unreadable root
- **WHEN** the player is launched with a missing path or a corrupt zip
- **THEN** it prints a diagnostic and exits non-zero

### Requirement: Relative resource paths

Every resource path SHALL be interpreted relative to the resource root, using
forward-slash separators. A path that attempts to escape the root via parent
segments SHALL be rejected with an error. Resources are read synchronously;
there is no asynchronous resource API visible to scripts.

#### Scenario: Path resolves relative to root
- **WHEN** a script loads `data/welcome.txt` and the root contains
  `data/welcome.txt`
- **THEN** the file's contents are returned

#### Scenario: Escape attempt rejected
- **WHEN** a script supplies a path that resolves outside the resource root
- **THEN** the load fails with an error and no data outside the root is read

#### Scenario: Missing resource errors
- **WHEN** a script loads a path that does not exist in the root
- **THEN** the load fails with an error and the run reports it through the
  standard error/exit-code contract

### Requirement: Text loading

The engine SHALL load a resource as UTF-8 text through `efx.io.loadText(path)`
and return it as a string, rejecting a file that is not valid for the
platform's script string encoding with an error.

#### Scenario: Load text
- **WHEN** a script calls `efx.io.loadText(path)` for a text resource
- **THEN** the returned string is the file's decoded contents

### Requirement: Image loading

The engine SHALL decode PNG and JPEG images into CPU image data in the
engine's `rgba8` pixel format, exposing width, height, and RGBA bytes through
the existing `ImageData` resource. Decoding a corrupt or unsupported image
SHALL fail with an error and SHALL NOT return a partially decoded resource.
JPEG images, which carry no alpha channel, SHALL decode with fully opaque
alpha.

#### Scenario: PNG with alpha
- **WHEN** a script loads a PNG image containing transparency
- **THEN** the resulting `ImageData` preserves the image's width, height, and
  per-pixel alpha

#### Scenario: JPEG
- **WHEN** a script loads a JPEG image
- **THEN** the resulting `ImageData` has the image's width and height and
  fully opaque alpha

#### Scenario: Unsupported or corrupt image
- **WHEN** a script loads a file that is not a decodable image
- **THEN** the load fails with an error and no `ImageData` is returned

### Requirement: Web host-provided resource root

On Emscripten, when the embedding page supplies an asset-root URL before the
player boots, the player SHALL fetch that archive, mount it as the resource
root, and only then read and evaluate `main.js`, so that all `load*` calls in
the entry script — at top level and in hooks — are synchronous. When no
asset-root URL is supplied, the existing resource-root behavior (including
build-time preloaded roots) SHALL be unchanged. A fetch or mount failure SHALL
surface through the standard non-zero exit-code contract. The host channel
SHALL be consumed before the entry script is evaluated and MUST NOT be
observable by the script, which remains bound by the no-browser/host-
dependency restriction.

#### Scenario: Asset root mounted before the entry script runs
- **WHEN** the embedding page supplies an asset-root URL before boot and the
  fetched archive contains the resources the entry script loads
- **THEN** the entry script's top-level `load*` calls succeed synchronously

#### Scenario: Boot blocks until the archive is mounted
- **WHEN** an asset-root URL is supplied
- **THEN** the player completes the fetch and mount before evaluating the
  entry script and before starting the frame loop, and exposes no
  script-visible loading hook or asynchronous resource API

#### Scenario: No asset root falls back
- **WHEN** no asset-root URL is supplied
- **THEN** the player reads resources from the resource root as before

#### Scenario: Fetch failure surfaces
- **WHEN** the asset archive cannot be fetched or mounted
- **THEN** the run ends with a diagnostic on the error channel and the
  failure exit code

#### Scenario: Host channel invisible to the script
- **WHEN** an entry script runs with a host-provided asset root
- **THEN** the script observes no host channel and no browser fetch facility

### Requirement: Binary loading

The engine SHALL load a resource as raw bytes and return them as a `Uint8Array`
copy through `efx.io.loadData(path)`, applying no decoding or interpretation
(text, image, mesh, and audio loaders remain separate). The returned array SHALL
have exactly the file's length and bytes, and mutating it SHALL NOT affect the
engine. A missing, unreadable, or escaping path SHALL fail with an error and no
data outside the resource root SHALL be read. Loading SHALL be synchronous, with
no asynchronous resource API visible to scripts.

#### Scenario: Load raw bytes
- **WHEN** a script calls `efx.io.loadData(path)` for a file in the root
- **THEN** it receives a `Uint8Array` whose length and bytes equal the file's,
  independent of the file's content

#### Scenario: Returned bytes are a copy
- **WHEN** a script mutates the returned `Uint8Array` and loads the same path
  again
- **THEN** the second load returns the file's original bytes

#### Scenario: Missing binary resource errors
- **WHEN** a script calls `efx.io.loadData(path)` for a path that does not exist
- **THEN** the load fails with an error and no data is returned

#### Scenario: Escape attempt rejected
- **WHEN** a script supplies a path to `efx.io.loadData` that resolves outside
  the resource root
- **THEN** the load fails with an error and no data outside the root is read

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

### Requirement: Indexed image loading

`efx.graphics.loadIndexedImage(path)` SHALL synchronously decode an indexed
PNG (color type 3, bit depth 8, non-interlaced, PLTE + optional tRNS) into
`{ image, palette }`: `image` is a live `'indexed8'` ImageData holding the
original palette indices, and `palette` is 256 `Color` entries built from
PLTE/tRNS with unused entries transparent. `loadImage` stays RGBA8. Corrupt,
non-indexed, or unsupported PNGs SHALL throw and return nothing.

#### Scenario: Indexed PNG preserves original indices

- **WHEN** a script calls `loadIndexedImage` on an indexed PNG whose palette has duplicate colors
- **THEN** `image` is an `'indexed8'` ImageData with the image's width and height containing the original index bytes, not remapped colors

#### Scenario: PNG palette and transparency become Colors

- **WHEN** the indexed PNG has a PLTE chunk and a tRNS chunk
- **THEN** `palette` contains 256 `Color` entries with the palette RGB values and tRNS alpha values (opaque where tRNS is absent, transparent for unused entries)

#### Scenario: Loader output feeds the palette and texture path

- **WHEN** a script calls `setPalette(0, result.palette)` and `createTexture(result.image)` and draws the texture
- **THEN** the rendered image matches the PNG's intended palette colors

#### Scenario: Unsupported or corrupt PNG fails cleanly

- **WHEN** `loadIndexedImage` is called on a JPEG, an RGBA PNG, an interlaced or bit-depth-1/2/4 PNG, or truncated data
- **THEN** the call throws an `Error` and returns no partial image or palette

#### Scenario: Missing resource and malformed path errors

- **WHEN** `loadIndexedImage` is called with a path not present in the root or with a non-string path
- **THEN** the missing resource throws an `Error` and the malformed path throws `TypeError`, with identical behavior on desktop and web
