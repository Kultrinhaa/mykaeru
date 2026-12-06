# Bad Apple!! in LK

A tiny **Bad Apple!!** player that runs inside LK, before the OS.
It decodes a 64×48 grayscale version of the video and paints it on the LK
framebuffer, scaled and rotated to the panel, in a loop.

> The VP8 decoder and frame data are a fork of
> [badderapple by cnlohr](https://github.com/cnlohr/badderapple), ported to run
> inside LK. The LK glue (`badapple.c`, `badapple.h`, `port/`) is
> MyKaeru-specific; see [`badderapple/README.md`](./badderapple/README.md) for
> provenance and licenses.

- **6,570 frames** (~3:39 at 30 fps)
- **64×48**, 2 bits per pixel, mapped to black / gray / white
- **54,492-byte** compressed payload (`badderapple/badapple_data.h`)
- Watchdog kicked every frame
- Hold a volume key to stop and continue the boot flow (key codes `0`, `1` and
  `17` by default)
- Optional 0.5 s RGB test pattern before playback

## Files

| File | Purpose |
| --- | --- |
| `badapple.c` | Player: framebuffer discovery, scaling/rotation, blit, deblocking, flush, watchdog, key polling and pacing. |
| `badapple.h` | Public API: `void play_badapple(void);` |
| `badderapple/ba_play.h` | Decoder entry points and playback context. |
| `badderapple/vpxcoding_tinyread.h` | Tiny VP8 bitstream reader (libvpx, BSD-3-Clause; amalgam by cnlohr). |
| `badderapple/bacommon.h` | Common decoder definitions and a reference blend helper. |
| `badderapple/badapple_data.h` | Compressed video payload and probability tables. |
| `port/<device>.h` | Device-specific LK addresses and panel rotation. |
| `PORTING.md` | Hands-on walkthrough for locating the LK addresses and filling in a port header. |

The four `badderapple/` files are vendored from cnlohr's badderapple with
minimal LK changes; see that directory's README for per-file provenance and the
MIT/BSD licenses.

## How it works

1. `play_badapple()` reads the framebuffer virtual/physical address, width and
   height from the running LK, picks a usable framebuffer, and computes the
   scale so the 64×48 video fits the panel.
2. It initializes the decoder, optionally draws the test pattern and clears the
   screen.
3. For every frame it:
   - decodes the next set of 8×8 blocks,
   - applies the same per-block edge **deblocking** the reference player uses.
     The outer columns of each block are delta-coded; without this step you get
     dark “almost black” speckles on block edges,
   - expands each pixel to `scale × scale`, rotates it for the panel and writes
     it to the framebuffer,
   - flushes the display and kicks the watchdog.
4. It polls the keys every few frames. Holding one for a few consecutive polls
   ends playback and returns to the normal boot flow.

## Configuration

### Enabling the lab

`CONFIG_BADAPPLE` controls whether the player is compiled. It defaults to `y`
for `achilles6_row_wifi`; for any other board add `CONFIG_BADAPPLE=y` to its
defconfig (or enable it in `menuconfig`) and guard the board hook with
`#ifdef CONFIG_BADAPPLE` (see [step 5](#5-hook-the-board)).

### Compile-time options

Everything below is compile-time and can be overridden by a port header (ports
are included before the defaults) or with `-D`:

| Macro | Default | Meaning |
| --- | --- | --- |
| `BADAPPLE_ROTATE` | `270` | `0` = landscape as-is, `90`/`270` = rotate the landscape video onto a portrait panel. |
| `BADAPPLE_FRAMES` | `6570` | Frames per loop. |
| `BADAPPLE_FRAME_DELAY_MS` | `30` | Fixed delay per frame when the timer path is disabled. |
| `BADAPPLE_FPS` | `30` | Target FPS for the timer path. |
| `BADAPPLE_MAX_SKIP` | `1` | Max consecutive frames to drop when running behind. |
| `BADAPPLE_LOOP` | `1` | Restart when the video ends. |
| `BADAPPLE_KEY_POLL_FRAMES` | `5` | Poll keys every N frames. |
| `BADAPPLE_HOLD_POLLS` | `3` | Consecutive presses needed to exit. |
| `BADAPPLE_TEST_PATTERN` | `1` | Draw a 0.5 s RGB pattern before playback. |
| `BADAPPLE_USE_TIMER` | `0` | Use the LK timer for pacing. **Keep `0` unless you have tested it**: on the reference device the GPT read behind it caused a black screen and a reboot. |

## The port header

The player never hardcodes a device. `port/<device>.h` provides the LK entry
points, all guarded with `#ifndef` so a force-included port wins over the
`none.h` fallback:

| Macro | Meaning |
| --- | --- |
| `LK_FB_VA_ADDR` | Address of the LK global holding the framebuffer virtual address. |
| `LK_FB_PA_ADDR` | Address of the LK global holding the framebuffer physical address. |
| `LK_GET_WIDTH` / `LK_GET_HEIGHT` | LK functions returning the panel width/height. |
| `LK_DISP_UPDATE` | LK display flush function. |
| `LK_MDELAY` | LK millisecond delay function. |
| `LK_DETECT_KEY` | LK key detection function (`mtk_detect_key`). |
| `LK_WDT_RESTART` / `LK_WDT_RESTART_KEY` | Watchdog restart register and magic value. |
| `LK_TIMER_NOW` | Optional tick source for the timer path. |

Most of these are **virtual addresses inside the running LK**; the LK helpers
are usually Thumb functions, hence the `| 1` when calling (drop it if a helper
is ARM code). The framebuffer entries point at LK globals (read the value stored
there), and `LK_WDT_RESTART` is a **physical SoC register**, not an LK address.
In a dumped image the file offset for an LK address is:

```
file_offset = address - CONFIG_BOOTLOADER_BASE
```

For example, on `achilles6_row_wifi` the base is `0x48000000`.

The player assumes these call signatures:

| Macro | Signature |
| --- | --- |
| `LK_GET_WIDTH`, `LK_GET_HEIGHT` | `int fn(void)` |
| `LK_DISP_UPDATE` | `void fn(void)` |
| `LK_MDELAY` | `void fn(int ms)` |
| `LK_DETECT_KEY` | `bool fn(unsigned short key)` |
| `LK_TIMER_NOW` | `uint32_t fn(void)` |

The framebuffer addresses are read as 32-bit values from `LK_FB_VA_ADDR` and
`LK_FB_PA_ADDR`. If your LK exposes the framebuffer or a helper with a
different shape, adapt the tiny wrappers at the top of `badapple.c` rather than
changing the port header format.

`port/template.h` is the skeleton to copy for a new device, and `port/achilles6_row_wifi.h`
is a complete worked example. `badapple.c` always includes `port/none.h` as a
fallback: it fills any missing value with `0` and defines `BADAPPLE_NO_PORT`, so
`play_badapple()` prints a message and returns instead of touching hardware when
no port (or an unfinished one) is selected.

## Porting to a new device

> [!CAUTION]
> You are modifying the bootloader (`lk` partition). A wrong address can brick the device. Dump
> the stock `lk`, keep a copy somewhere safe, and make sure BROM/`mtkclient`
> (or SP Flash Tool) recovery works **before** you flash anything.

> [!TIP]
> [PORTING.md](./PORTING.md) walks through the reverse engineering step by step,
> with the disassembly commands and the tricks for locating each address.

### 1. Get the stock LK

Dump the `lk` partition with your usual method or extract it from the firmware,
and note its load base (`CONFIG_BOOTLOADER_BASE` in your defconfig).

### 2. Find the entry points

The values in `port/achilles6_row_wifi.h` are only an example. Disassemble the stock LK
at its base and locate:

- the framebuffer global(s) (VA and PA),
- the width/height getters,
- the display flush (`mt_disp_update`),
- `mdelay`,
- `mtk_detect_key`,
- the watchdog register/key (SoC-specific — MT6765 uses `0x10007008` /
  `0x1971`).

Cross-referencing strings used by those functions with their callers is the
usual way to find them. The `CONFIG_*_ADDRESS` values already present in
`configs/<vendor>/<codename>_defconfig` are a good example of the kind of
addresses kaeru tracks.

### 3. Create the port header

```sh
cp labs/badapple/port/template.h labs/badapple/port/<device>.h
```

Fill in **all** the `LK_*` values and set `BADAPPLE_ROTATE` for the panel. Keep
the `#ifndef` guards. `port/achilles6_row_wifi.h` is a worked example if you want to see
a complete file.

Any value left at `0x0` (or missing) is treated as "not filled in": `none.h`
marks the build as port-less and the player returns safely instead of using a
wrong address.

### 4. Select the port

In `labs/Makefile`, add one line for your board:

```make
ccflags-$(CONFIG_<BOARD>) += -include $(srctree)/labs/badapple/port/<device>.h
```

`-include` is processed before `badapple.c`, so the selected port is defined
first. The existing `achilles6_row_wifi` line only applies when its own config is set;
every other board falls back to `port/none.h`, which marks the build as
port-less and makes `play_badapple()` return safely. Also make sure
`CONFIG_BADAPPLE=y` for the board — it is only the default for
`achilles6_row_wifi`.

### 5. Hook the board

In `board/<vendor>/board-<device>.c`:

```c
#include "badapple.h"

void board_late_init(void) {
    ...
#ifdef CONFIG_BADAPPLE
    play_badapple();
#endif
}
```

`board_late_init()` is the usual spot. Use `board_early_init()` only if the
framebuffer and display are already up that early. Keep the `#ifdef`: when the
lab is disabled the player is not compiled, so an unguarded call would fail to
link.

### 6. Build and patch

`<device>` here is the codename that matches your
`configs/<vendor>/<device>_defconfig` (for example `achilles6_row_wifi`):

```sh
./build.sh <device> <stock-lk.img>
```

Or the manual `make` + `utils/patch.py` steps from the root
[README](../README.md). Flash the resulting `<device>-kaeru.bin` to the `lk`
partition.

### 7. Tune

Adjust from the port header (or with `-D`):

- `BADAPPLE_ROTATE` if the image is sideways or upside down,
- `BADAPPLE_FRAME_DELAY_MS` if playback is too fast/slow,
- `BADAPPLE_TEST_PATTERN 0` once you trust the port,
- leave `BADAPPLE_USE_TIMER` at `0` unless you have validated it on your SoC,
- the exit keys are hardcoded to codes `0`, `1` and `17` in
  `ba_exit_requested()`; adjust them there if your device's volume keys use
  different codes.

## Troubleshooting

| Symptom | Likely cause |
| --- | --- |
| Black screen / no video | The log prints `no port selected` (no port selected, or a value is still `0x0`), `no usable framebuffer` (`LK_FB_VA_ADDR`/`LK_FB_PA_ADDR` wrong), the display is not initialized yet, or `LK_DISP_UPDATE` is wrong/not called. |
| Image rotated or cropped | `BADAPPLE_ROTATE` or the panel geometry is wrong. |
| Device reboots mid-video | Watchdog not kicked (`LK_WDT_RESTART`/key wrong) or `BADAPPLE_USE_TIMER=1` on a platform where the timer path is unsafe. |
| Dark speckles on block edges | The deblocking step was skipped or altered; use `ba_decode_src()` as-is. |
| Boot loops | Hold a volume key to exit playback, or reflash the stock `lk` with BROM/`mtkclient`. |

## Credits

- Player, LK integration and deblocking port: © 2026 Kultrinhaa_,
  AGPL-3.0-or-later.
- `badderapple/` decoder and frame data: fork of
  [badderapple by cnlohr](https://github.com/cnlohr/badderapple), ported to LK.
  MIT (© 2017-2025 CNLohr, 2024-2025 evanfletcher42, 2024 Cai Biesinger); see
  [`badderapple/LICENSE.badderapple`](./badderapple/LICENSE.badderapple) and
  [`badderapple/README.md`](./badderapple/README.md).
- `badderapple/vpxcoding_tinyread.h`: © The WebM project authors; amalgam
  © 2024–2025 cnlohr; BSD-3-Clause. Full text in
  [`badderapple/LICENSE.libvpx`](./badderapple/LICENSE.libvpx) and
  [`badderapple/PATENTS.libvpx`](./badderapple/PATENTS.libvpx).
- *Bad Apple!!* is a song/video by Alstroemeria Records / Masayoshi Minoshima.
  This is a non-commercial fan homage.
