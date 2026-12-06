# Porting Bad Apple to a new device

This is the hands-on companion to
[Porting to a new device](./README.md#porting-to-a-new-device). It walks through
locating each value in a stock LK dump and filling in `port/<device>.h`.

> [!CAUTION]
> You are patching the `lk` partition. A wrong address can brick the device.
> Keep a stock `lk` dump, confirm BROM/`mtkclient` (or SP Flash Tool) recovery
> works, and never flash the first build without a way back.

The player only needs a handful of values. Everything device-specific lives in
the port header; `badapple.c` itself should not change.

## What you need

- A stock `lk` dump and its load base (`CONFIG_BOOTLOADER_BASE` in the
  device defconfig).
- Cross binutils (`arm-linux-gnueabihf-objdump`, `nm`, `readelf`) — the same
  toolchain the build uses — or Ghidra/IDA.
- A test device you can recover, and a serial log if the board exposes one.
- Patience: locate one value at a time and test as you go.

## The mental model

| Value | What it is |
| --- | --- |
| `LK_FB_VA_ADDR` / `LK_FB_PA_ADDR` | Addresses of LK **globals** that hold the framebuffer VA and PA. The player reads the 32-bit value stored at each. |
| `LK_GET_WIDTH` / `LK_GET_HEIGHT` | LK functions returning the panel width/height. |
| `LK_DISP_UPDATE` | LK function that flushes the framebuffer to the panel. |
| `LK_MDELAY` | LK millisecond delay function. |
| `LK_DETECT_KEY` | LK key detection function (`mtk_detect_key`). |
| `LK_TIMER_NOW` | Optional tick source; only used if `BADAPPLE_USE_TIMER=1`. |
| `LK_WDT_RESTART` / `LK_WDT_RESTART_KEY` | **Physical SoC register** and magic value used to kick the watchdog. Not an LK address. |
| `BADAPPLE_ROTATE` | `0`, `90` or `270`; rotates the landscape video onto the panel. |

The LK addresses are **virtual addresses of the running image**. In a dump,
the file offset is:

```
file_offset = address - CONFIG_BOOTLOADER_BASE
```

The helpers are usually Thumb code, which is why `badapple.c` calls them with
`| 1`. If one of your helpers is ARM code, adapt the tiny wrapper in
`badapple.c` instead of changing the port format.

## 1. Load the image in a disassembler

Take the load base from the defconfig. For `achilles6_row_wifi` it is
`0x48000000`:

```sh
BASE=0x48000000
arm-linux-gnueabihf-objdump -D -b binary -m arm -M force-thumb \
    --adjust-vma=$BASE lk.img > lk.dis
```

MediaTek LK on these SoCs is built with `-mthumb`, so `-M force-thumb` is
usually right. If a region looks like garbage, try without it (ARM encoding) or
switch to Ghidra, which handles mixed ARM/Thumb better.

In Ghidra: import the raw file, pick `ARM:LE:32:v7` (or the Cortex variant for
your SoC), set the base address, and let auto-analysis run. If functions look
wrong, change the processor to Thumb or mark the entry points manually.

> [!NOTE]
> Some dumps have headers or padding before the code. `--adjust-vma` shifts the
> addresses, but it does not skip bytes. Use the defconfig base as the source of
> truth, and cross-check known addresses (for example
> `CONFIG_VIDEO_PRINTF_ADDRESS`) before trusting a disassembly.

## 2. Framebuffer globals (`LK_FB_VA_ADDR`, `LK_FB_PA_ADDR`)

These are two 32-bit globals in `.data`/`.bss`. They are **not** the framebuffer
itself; the player dereferences them.

Ways to find them:

- Start from `CONFIG_VIDEO_PRINTF_ADDRESS` (the LK `video_printf`). The display
  code that `video_printf` uses references the framebuffer pointers.
- Find the display flush first (next section) and look at the globals it reads.
- Look for a VA/PA pair: on MTK LK the display driver keeps both. On
  `achilles6_row_wifi` they are 12 bytes apart:

  ```
  LK_FB_PA_ADDR = 0x480BF0C4
  LK_FB_VA_ADDR = 0x480BF0D0
  ```

Sanity checks: when running, the values stored there are RAM addresses
(`0x4xxxxxxx` on these SoCs) and 4 KB aligned. `play_badapple()` prints
`fb_va`/`fb_pa`; if you see `0x00000000` or nonsense, the global or the timing
is wrong (the framebuffer may not be initialized yet).

The player uses VA when it looks valid, otherwise PA. `ba_addr_ok()` accepts
`0x40000000`–`0x7FFFFFFF` with 4 KB alignment; adapt it if your platform uses
another range.

## 3. Width and height getters (`LK_GET_WIDTH`, `LK_GET_HEIGHT`)

Find the functions that return the panel resolution. On MTK LK they are often
named like `mt_disp_get_lcd_width` / `mt_disp_get_lcd_height`, or are small
wrappers reading a panel config struct.

Useful tricks:

- Search the disassembly for the resolution constants (for example `1200` and
  `1920`) as immediates or `.rodata` values.
- Look at the callers of the display init/flush code.
- Both functions take no arguments and return `int`.

The player prints `%dx%d` at startup. If the values look wrong it falls back to
`1200x1920`; that fallback keeps a partially working port from crashing, but the
image will be scaled wrong, so fix the getters.

## 4. Display flush (`LK_DISP_UPDATE`)

This is the function that makes the pixels visible, usually
`mt_disp_update` / `mt_disp_update_screen`. It takes no arguments and returns
`void`.

Find it by:

- its name/string in the image,
- following what `video_printf` calls after it draws, or
- looking for the function that programs the display controller / triggers a
  frame transfer.

If the video decodes but the screen stays black or frozen, this address is the
usual suspect.

## 5. Delay (`LK_MDELAY`)

The player calls `mdelay(ms)` for pacing and for the initial delay. Find the LK
`mdelay` (it is commonly called from display and storage code). It takes an
`int` and returns `void`.

If your LK only exposes `udelay` or a timer-based delay, add a tiny wrapper in
`badapple.c` (for example `usleep(ms * 1000)`) and point `LK_MDELAY` at a
function with the right signature — do not change the port header format.

## 6. Key detection (`LK_DETECT_KEY`)

`mtk_detect_key(unsigned short key)` returns whether a key is currently held. LK
uses it for the boot/recovery menu and fastboot key combos.

Find it from key comparisons (volume up/down, power) or by name. The signature
the player expects is:

```c
bool fn(unsigned short key);
```

The exit keys are hardcoded as `0`, `1` and `17` in `ba_exit_requested()`. If
your volume keys report different codes, adjust that function.

## 7. Watchdog (`LK_WDT_RESTART`, `LK_WDT_RESTART_KEY`)

This is the only **physical SoC register** in the port. On MT6765:

```
LK_WDT_RESTART     = 0x10007008
LK_WDT_RESTART_KEY = 0x1971
```

Find the watchdog restart code (`mtk_wdt_restart` or the TOPRGU driver) and the
value it writes to the restart register. A wrong register or magic value shows
up as a reboot partway through the video, not as a black screen.

## 8. Fill in the port header

```sh
cp labs/badapple/port/template.h labs/badapple/port/<device>.h
```

Fill every `LK_*` value. Keep the `#ifndef` guards and keep any unknown value at
`0x0`: `port/none.h` treats a zero placeholder as "not filled in", sets
`BADAPPLE_NO_PORT`, and the player prints a message and returns instead of
touching hardware.

Set `BADAPPLE_ROTATE` for the panel and leave `BADAPPLE_TEST_PATTERN` at `1`
until the port is trusted.

Reference values for `achilles6_row_wifi` (MT6765, 1200×1920 panel):

```c
#define LK_FB_VA_ADDR        0x480BF0D0u
#define LK_FB_PA_ADDR        0x480BF0C4u
#define LK_GET_WIDTH         0x48015600u
#define LK_GET_HEIGHT        0x48015700u
#define LK_DISP_UPDATE       0x480010C8u
#define LK_MDELAY            0x4800489Cu
#define LK_DETECT_KEY        0x48004AA4u
#define LK_WDT_RESTART       0x10007008u
#define LK_WDT_RESTART_KEY   0x1971u
#define LK_TIMER_NOW         0x480048C0u
#define BADAPPLE_ROTATE      270
```

## 9. Select and enable the port

In `labs/Makefile`, inside the `ifeq ($(CONFIG_BADAPPLE),y)` block, add:

```make
ccflags-$(CONFIG_<BOARD>) += -include $(srctree)/labs/badapple/port/<device>.h
```

Then:

- make sure `CONFIG_BADAPPLE=y` for that board (it defaults to `y` only for
  `achilles6_row_wifi`; otherwise add it to the defconfig or enable it in
  `menuconfig`);
- hook the board with a guarded call:

  ```c
  #include "badapple.h"

  void board_late_init(void) {
      ...
  #ifdef CONFIG_BADAPPLE
      play_badapple();
  #endif
  }
  ```

- build and patch:

  ```sh
  ./build.sh <device> <stock-lk.img>
  ```

## 10. First boot checklist

Watch the log for these lines:

```
badapple: fb_va=0x... fb_pa=0x... WxH
badapple: fb=0x... rot=... scale=... stride=... at +(...)
badapple: 6570 frames/loop, hold a volume key to continue boot
```

| What you see | What to check |
| --- | --- |
| `no port selected` | A value in the port is still `0x0`, or the port is not selected for this board. |
| `no usable framebuffer` | `LK_FB_VA_ADDR` / `LK_FB_PA_ADDR` are wrong, or the framebuffer is not initialized yet. |
| Test pattern works, video is black | Decoder/playback issue rather than display; check the build has the frame data and `BADAPPLE_FRAMES`. |
| Test pattern rotated/wrong colors | `BADAPPLE_ROTATE` or the geometry is wrong. |
| Video plays but the device reboots | Watchdog register/key is wrong, or `BADAPPLE_USE_TIMER=1` on an unsafe platform. |
| Nothing on screen at all | Flush address wrong, display not initialized yet, or serial log not visible. Try `board_early_init()` only if the display is already up. |
| Sideways/upside-down image | `BADAPPLE_ROTATE` (`0`, `90`, `270`). |

Hold a volume key for a few frames to stop playback and continue the normal
boot flow.

## Tips

- Change one address at a time and keep the test pattern enabled; it makes
  rotation and framebuffer mistakes obvious before the decoder is involved.
- If a helper is inlined away, point the port at a nearby wrapper with the same
  signature, or adapt the wrapper in `badapple.c`.
- Leave `BADAPPLE_USE_TIMER` at `0` until the fixed-delay path is stable. On the
  reference device the timer read caused a black screen and a reboot.
- A boot loop is recoverable if BROM still works; that is why the stock `lk`
  backup comes first.
