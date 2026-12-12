# {{name}}

An EFX TypeScript starter. The TypeScript source lives in `src/`; `tsc` emits
CommonJS into `game/`, which is the resource root the player runs.

```sh
npm install
npm run build      # src/ -> game/
npm start          # native player (runs the build hook first)
npm run web        # browser preview
npm run pack       # dist/{{name}}.zip
npm run export     # standalone artifacts for the published targets
```

The ambient `efx` declarations come from the `efx-cli` dev dependency
(`tsconfig.json` uses `"types": ["efx-cli"]`). Keep this project's TypeScript
configuration free of `@types/node`: the engine's `require`, `module`, and
`exports` are module-scoped script facilities, not Node's.
