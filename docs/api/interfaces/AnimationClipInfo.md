[**EFX API**](../README.md)

***

[EFX API](../README.md) / AnimationClipInfo

# Interface: AnimationClipInfo

Read-only metadata for one clip in an [EfxAnimationLibrary](EfxAnimationLibrary.md).

`duration` is the clip length in seconds — the latest sample time across the
clip's tracks, and `0` when the clip has no tracks or keyframes.
`trackCount` is the number of tracks in the library clip after extraction
drops channels whose target node has no name; it is not the number of tracks
that bind to a particular mesh.

## Properties

### duration

> **duration**: `number`

Length in seconds: the latest sample time across the clip's tracks.

***

### name

> **name**: `string`

Clip name; equals the same index in `clipNames`.

***

### trackCount

> **trackCount**: `number`

Surviving track count before bone-name binding.
