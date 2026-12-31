# Spec Delta

## ADDED Requirements

### Requirement: Particle palette selection

`createParticleSystem` opts and `ParticleSystem.set` SHALL accept `palette`,
an integer `0..255` selecting the palette row for indexed textures (default
`0`). Invalid values SHALL throw `TypeError`/`RangeError` and create or
change nothing. Every particle quad SHALL resolve its color through the
recorded palette row; RGBA8 textures ignore it.

#### Scenario: Particle system default palette is row 0

- **WHEN** a script creates a particle system with an indexed texture without a `palette` option and draws its particles
- **THEN** every particle samples palette row 0

#### Scenario: Configured palette applies to every particle

- **WHEN** a system is created with `palette: 4` and draws an indexed texture
- **THEN** every particle shows colors from palette row 4

#### Scenario: Palette can be reconfigured with set

- **WHEN** a live system is updated with `set({ palette: 5 })` and `drawParticles` is recorded afterwards
- **THEN** the recorded batch uses palette row 5 while the rest of the configuration is unchanged

#### Scenario: Invalid palette is rejected atomically

- **WHEN** `createParticleSystem` or `set` receives a non-integer or out-of-range `palette`
- **THEN** the call throws `TypeError` or `RangeError` and creates or changes no system state

#### Scenario: Palette is snapshotted per drawParticles record

- **WHEN** a system has `palette: 1`, a draw is recorded, `set({ palette: 2 })` is called, and the frame plays
- **THEN** the recorded batch still uses palette row 1
