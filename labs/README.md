# MyKaeru Labs

`labs/` is where **MyKaeru** hosts small, self-contained experiments that run
inside LK instead of the OS. The goal is to make each one easy to
use on a supported device with a single include plus a function call, and to
keep it out of the final image on devices that don't want it.

> [!NOTE]
> MyKaeru is built on top of [kaeru](https://github.com/R0rt1z2/kaeru). The
> general build, patch and flash workflow is described in the root
> [README](../README.md).

## How it works

- Every lab is plain C under `labs/<name>/`, with an optional public header.
- `labs/Makefile` lists the labs to build:

  ```make
  lib-y += <name>/<name>.o
  ```

- `labs` is part of `libs-y` in the top-level `Makefile`, so it is built as the
  static archive `labs/lib.a` and linked with the rest of LK through
  `--start-group ... --end-group`.
- Archives only pull in objects whose symbols are actually referenced. A board
  that never calls a lab does **not** pay for it in the final image, so adding
  more labs is cheap.
- Anything device-specific (framebuffer addresses, LK helper addresses, panel
  rotation, watchdog registers, ...) must live in a per-device **port** header,
  not in the lab logic. Bad Apple's `port/` is the reference implementation of
  this pattern; its decoder is a fork of
  [badderapple by cnlohr](https://github.com/cnlohr/badderapple) kept in
  `badapple/badderapple/`.

## Projects

| Lab | What it does | Status |
| --- | --- | --- |
| [Bad Apple](./badapple/README.md) | Plays the full **Bad Apple!!** video at boot, in grayscale, on the LK framebuffer. | Working on `achilles6_row_wifi` (MT6765) |

### Planned / ideas

These are not implemented yet, just things the lab is meant to grow into:

- DOOM (or another small game) running from LK.
- Boot-time diagnostics / self-tests.
- Other demos that are easier to iterate on inside LK.

## Adding a lab

1. Create `labs/<name>/<name>.c` and `labs/<name>/<name>.h`. Keep the public API
   as small as possible, ideally a single entry point.
2. Add the object to `labs/Makefile`:

   ```make
   lib-y += <name>/<name>.o
   ```

   To make it conditional on a Kconfig symbol, use
   `lib-$(CONFIG_<SYMBOL>) += ...`. `labs/stub.c` is always listed so that
   `labs/lib.a` still exists (and the linker's fixed archive list resolves)
   when every lab is disabled.
3. If boards should be able to `#include "<name>.h"`, add the lab directory to
   the include path in the top-level `Makefile`:

   ```make
   LINUXINCLUDE := ... -I$(srctree)/labs/<name> ...
   ```

4. If the lab touches hardware, add a `port/` directory with one header per
   device. Port headers should guard every value with `#ifndef`, and be
   selected from `labs/Makefile` (see the Bad Apple `-include` line) so that the
   selected port is processed before the lab's own defaults. Bad Apple ships
   `port/template.h` to copy and `port/none.h` as the safe fallback.
5. Hook it in a supported board, e.g. in
   `board/<vendor>/board-<device>.c`:

   ```c
   #include "<name>.h"

   void board_late_init(void) {
       ...
   #ifdef CONFIG_<SYMBOL>
       <name>_run();
   #endif
   }
   ```

   `board_late_init()` is the usual place. Use `board_early_init()` only if the
   hardware the lab needs is already available that early. Guard the call with
   the same Kconfig symbol that enables the lab, otherwise a disabled build
   fails to link.

## Building and trying a lab

The normal MyKaeru flow works:

```sh
./build.sh <codename> <stock-lk.img>
```

Or manually:

```sh
make <codename>_defconfig
make -j"$(nproc)"

python3 utils/patch.py \
    configs/<vendor>/<codename>_defconfig \
    <stock-lk.img> \
    kaeru -l stageone \
    -o <codename>-kaeru.bin
```

The resulting image is flashed to the `lk` partition the same way as any other
MyKaeru payload. See the root [README](../README.md) and the upstream
[kaeru wiki](https://github.com/R0rt1z2/kaeru/wiki) for the general process.

> [!CAUTION]
> Labs run before the OS and can brick the device if the image or a port is
> wrong. Always keep a recovery path ready (BROM/`mtkclient`, SP Flash Tool, or
> a known-good stock `lk`) **before** flashing anything.

## License

Labs are part of MyKaeru and are licensed under **AGPL-3.0-or-later** unless a
lab states otherwise. Third-party components keep their own licenses — for
example, the Bad Apple decoder is MIT (badderapple), and its VP8 reader is
BSD-3-Clause (libvpx). The full texts are in
`badapple/badderapple/LICENSE.badderapple`,
`badapple/badderapple/LICENSE.libvpx`, and
`badapple/badderapple/PATENTS.libvpx`.
