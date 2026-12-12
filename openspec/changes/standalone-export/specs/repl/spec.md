# Spec Delta

## MODIFIED Requirements

### Requirement: Optional resource root and interactive loading

When `--repl` names a resource root, the player SHALL set it as the resource
root and, if the root contains `main.js`, evaluate that entry script before
accepting input; otherwise it SHALL start with the bare namespace and the given
root. With no root, the player SHALL mount the executable's embedded standalone
payload when one is present, evaluate its `main.js` before accepting input, and
resolve loads against that payload; it SHALL start with the bare namespace only
when no root and no payload exist. The resource-loading functions
(`efx.io.loadText`, `efx.io.loadData`, `efx.graphics.loadImage`, glTF import)
SHALL be usable from entered lines and resolve against the active root.

#### Scenario: Root with entry script
- **WHEN** `--repl <root>` is given and the root has `main.js`
- **THEN** the entry script runs first and its scene state is interactive

#### Scenario: Load from the REPL
- **WHEN** a line calls a load function for a resource in the root
- **THEN** it returns the loaded resource as in a script

#### Scenario: Bare namespace
- **WHEN** `--repl` is given with no root and no embedded payload
- **THEN** the namespace is available with no resource root

#### Scenario: Embedded payload when no root is given
- **WHEN** `--repl` is given with no root and the player has an embedded payload
- **THEN** the payload's entry script runs and loads resolve inside it
