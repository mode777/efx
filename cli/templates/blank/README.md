# {{name}}

An EFX game project.

```sh
npm install
npm start          # native player
npm run web        # browser preview
npm run pack       # dist/{{name}}.zip
npm run export     # standalone artifacts for the published targets
```

The game is the `game/` resource root (`main.js` plus assets). The native
player and the development CLI are separate tools: the player runs without
the CLI, and the CLI never becomes a dependency of your game scripts.

TypeScript projects use the `ts` template. Do not mix the ambient `efx-cli`
types with `@types/node` in the same project; the declarations for `require`,
`module`, and `exports` are module-scoped engine facilities.
