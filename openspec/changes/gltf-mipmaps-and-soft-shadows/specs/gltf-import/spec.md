# Spec Delta

## MODIFIED Requirements

### Requirement: Texture import with samplers

Images referenced by imported materials SHALL be decoded and uploaded as engine
`Texture`s, then bound as the corresponding material channel's map. Each
texture's wrap and filter SHALL follow its glTF sampler where the engine
supports the setting; absent samplers SHALL use the engine defaults. Each
imported texture SHALL be created with the engine's full CPU-generated mip
chain (ADR 0034) so minified materials sample trilinearly; the chain is
engine-owned and SHALL NOT be configurable by scripts, and it adds at most one
third to the base image's GPU memory. A texture used by multiple materials or
channels SHALL be imported consistently, and images that cannot be decoded
SHALL fail the import with an error.

#### Scenario: Sampler honored
- **WHEN** a glTF texture uses a repeat or clamp wrap mode and a nearest or
  linear filter
- **THEN** the imported `Texture` uses that wrap and filter

#### Scenario: Base color texture bound
- **WHEN** a material references a base-color texture
- **THEN** the imported surface's diffuse map samples that texture

#### Scenario: Undecodable referenced image errors
- **WHEN** a material references an image that cannot be decoded
- **THEN** the import fails with an error

#### Scenario: Imported texture is mipmapped
- **WHEN** an imported base-color texture is minified, as on a large plane
  viewed at a shallow angle
- **THEN** the sampled result uses the generated mip chain and converges to
  the texture's average colour instead of aliasing
