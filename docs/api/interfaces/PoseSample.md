[**EFX API**](../README.md)

***

[EFX API](../README.md) / PoseSample

# Interface: PoseSample

One pose sample: a clip sampled at `time` (seconds) with an optional blend
`weight` (normalized engine-side across an array; a single sample ignores
it). `clip` is a Godot-style clip identifier: a bare name (or index) uses
the default library; `'library/Clip'` addresses a named slot set with
`Mesh.setAnimationLibrary`.

## Example

```js
// cross-fade walk -> run over two seconds
hero.pose([
  { clip: 'Walk', time: t, weight: 1 - k },
  { clip: 'Run',  time: t, weight: k },
]);
// a named library slot
hero.pose({ clip: 'loco/Run', time: t });
```

## Properties

### clip

> **clip**: `string` \| `number`

Clip identifier: `'Run'` or a default-library index for the default
library; `'loco/Run'` for a named library slot. The default library is
checked for an exact whole-string match before the first `/` split.

***

### time

> **time**: `number`

Sample time in seconds; wraps modulo the clip length.

***

### weight?

> `optional` **weight?**: `number`

Blend weight (>= 0); normalized across an array, ignored for a single sample.
