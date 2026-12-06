# badderapple (vendored fork)

This directory contains the VP8 decoder and frame data used by the Bad Apple
lab. It is a fork of [badderapple by cnlohr](https://github.com/cnlohr/badderapple),
kept here so the player can be built as part of LK.

The decoder file contents are vendored as-is except for a license-pointer
comment in `vpxcoding_tinyread.h`. The LK-specific glue (framebuffer handling,
scaling/rotation, watchdog, key polling and the build integration) lives in the
parent directory: `badapple.c`, `badapple.h` and `port/`.

## Files

| File | Origin | Purpose |
| --- | --- | --- |
| `ba_play.h` | badderapple | Decoder entry points and playback context. Defines `BA_CONFIG_ONLY` before including `bacommon.h`, which keeps the host-side GIF encoder out of the LK build. |
| `bacommon.h` | badderapple | Common decoder definitions and the reference blend helper. |
| `badapple_data.h` | badderapple (generated) | Compressed 64×48 video payload and probability tables. Do not edit by hand. |
| `vpxcoding_tinyread.h` | libvpx / badderapple | Tiny VP8 bitstream reader. Copyright The WebM project authors; amalgam by cnlohr. |

## Changes for LK

- The directory was renamed from `badapple/badapple/` to
  `badapple/badderapple/` so it is obvious that it is the vendored upstream
  decoder, not MyKaeru glue.
- `badapple.c` includes it as `#include "badderapple/ba_play.h"`.
- Added a comment in `vpxcoding_tinyread.h` pointing at the local
  `LICENSE.libvpx` and `PATENTS.libvpx`.
- No decoder logic was rewritten. `ba_play.h` already sets `BA_CONFIG_ONLY`, so
  `bacommon.h` does not pull in the host-only `gifenc.h` path.

## Licenses

- The badderapple decoder files are MIT (© 2017-2025 CNLohr, 2024-2025
  evanfletcher42, 2024 Cai Biesinger); the full text is in
  [`LICENSE.badderapple`](./LICENSE.badderapple).
- `vpxcoding_tinyread.h` is BSD-3-Clause (libvpx / WebM project). The full
  license text and the VP8 patent grant are reproduced in
  [`LICENSE.libvpx`](./LICENSE.libvpx) and [`PATENTS.libvpx`](./PATENTS.libvpx).
- The MyKaeru glue in the parent directory is AGPL-3.0-or-later.

*Bad Apple!!* is a song/video by Alstroemeria Records / Masayoshi Minoshima.
This is a non-commercial fan homage.
