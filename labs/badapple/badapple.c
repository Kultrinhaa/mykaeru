//
// SPDX-FileCopyrightText: 2026 Kultrinhaa_ <pedrootaviopluss@proton.me>
// SPDX-License-Identifier: AGPL-3.0-or-later
//

#include <lib/common.h>
#include <lib/debug.h>

#define BLOCKSIZE 8
#define TARGET_GLYPH_COUNT 256

// The VP8 decoder and frame data are a fork of cnlohr's badderapple, ported
// to run inside LK. See badderapple/README.md for the upstream attribution.
#include "badderapple/ba_play.h"

// Device-specific LK entry points live in port headers. labs/Makefile may
// -include the port for the board being built; none.h fills any value the
// selected port did not provide and marks the build as port-less so the player
// can bail out safely.
#include "port/none.h"

// 0 = old portrait layout, 90/270 = rotate the landscape video onto the panel.
#ifndef BADAPPLE_ROTATE
#define BADAPPLE_ROTATE 270
#endif

#ifndef BADAPPLE_FRAMES
#define BADAPPLE_FRAMES 6570
#endif

#ifndef BADAPPLE_FRAME_DELAY_MS
#define BADAPPLE_FRAME_DELAY_MS 30
#endif

#ifndef BADAPPLE_FPS
#define BADAPPLE_FPS 30
#endif

#ifndef BADAPPLE_MAX_SKIP
#define BADAPPLE_MAX_SKIP 1
#endif

#ifndef BADAPPLE_LOOP
#define BADAPPLE_LOOP 1
#endif

#ifndef BADAPPLE_KEY_POLL_FRAMES
#define BADAPPLE_KEY_POLL_FRAMES 5
#endif

#ifndef BADAPPLE_HOLD_POLLS
#define BADAPPLE_HOLD_POLLS 3
#endif

#ifndef BADAPPLE_TEST_PATTERN
#define BADAPPLE_TEST_PATTERN 1
#endif

#ifndef BADAPPLE_USE_TIMER
#define BADAPPLE_USE_TIMER 0
#endif

#define BADAPPLE_MAX_SCALE 64

static ba_play_context ba_ctx;
static uint32_t ba_line[RESX * BADAPPLE_MAX_SCALE];
static uint8_t ba_src[RESY][RESX];
static uint8_t ba_fba[RESY][RESX];

static uint32_t ba_fb;
static int ba_w;
static int ba_h;
static int ba_stride;
static int ba_scale;
static int ba_lw;
static int ba_lh;
static int ba_x0;
static int ba_y0;

static bool ba_addr_ok(uint32_t addr) {
    return addr >= 0x40000000u && addr < 0x80000000u && (addr & 0xFFFu) == 0;
}

static void ba_display_update(void) {
    ((void (*)(void))(LK_DISP_UPDATE | 1))();
}

static void ba_delay(int ms) {
    ((void (*)(int))(LK_MDELAY | 1))(ms);
}

static void ba_wdt_kick(void) {
    *(volatile uint32_t *)LK_WDT_RESTART = LK_WDT_RESTART_KEY;
}

static bool ba_key_pressed(unsigned short key) {
    return ((bool (*)(unsigned short))(LK_DETECT_KEY | 1))(key);
}

static bool ba_exit_requested(void) {
    return ba_key_pressed(0) || ba_key_pressed(1) || ba_key_pressed(17);
}

static void ba_video_restart(void) {
    memset(&ba_ctx, 0, sizeof(ba_ctx));
    ba_play_setup(&ba_ctx);
}

#if BADAPPLE_USE_TIMER
static uint32_t ba_ticks(void) {
    return ((uint32_t (*)(void))(LK_TIMER_NOW | 1))();
}

static uint32_t ba_ticks_per_ms(void) {
    uint32_t a = ba_ticks();
    ba_delay(200);
    uint32_t b = ba_ticks();
    uint32_t d = b - a;
    uint32_t tpm;

    if (d == 0)
        return 0;

    tpm = d / 200;
    if (tpm == 0 || tpm > 1000000u)
        return 0;

    return tpm;
}
#endif

static void ba_clear(uint32_t color) {
    uint32_t *fb = (uint32_t *)ba_fb;

    for (int y = 0; y < ba_h; y++) {
        uint32_t *row = fb + (size_t)y * ba_stride;
        for (int x = 0; x < ba_w; x++)
            row[x] = color;
    }
}

#if BADAPPLE_TEST_PATTERN
static void ba_test_pattern(void) {
    static const uint32_t colors[3] = {0xFFFF0000u, 0xFF00FF00u, 0xFF0000FFu};
    uint32_t *fb = (uint32_t *)ba_fb;

    for (int y = 0; y < ba_h; y++) {
        for (int x = 0; x < ba_w; x++) {
#if BADAPPLE_ROTATE == 90
            int lx = ba_lw - 1 - y;
#elif BADAPPLE_ROTATE == 270
            int lx = y;
#else
            int lx = x;
#endif
            fb[(size_t)y * ba_stride + x] = colors[(lx * 3) / ba_lw];
        }
    }
}
#endif

static uint32_t ba_edge_partial(uint32_t tgprev, uint32_t tg, uint32_t tgnext,
                                int sub) {
    uint32_t a = tgprev >> 8, b = tgprev & 0xff;
    uint32_t c = tgnext >> 8, d = tgnext & 0xff;
    uint32_t e = tg >> 8, f = tg & 0xff;

    if (sub)
        return (d & e) | (b & e) | (b & c & f) | (a & d & f);
    return e | c | a | (d & f) | (b & f) | (b & d);
}

static int ba_pixel_blend(int tgprev, int tg, int tgnext) {
    static const uint8_t potable[16] = {
        0x50, 0xf4, 0xf5, 0xf5, 0xf4, 0xf5, 0xfd, 0xfd,
        0xf5, 0xfd, 0xfd, 0xfd, 0xf5, 0xfd, 0xfd, 0xfd};

    if (tg == 2)
        tg = 3;
    if (tgprev == 2)
        tgprev = 3;
    if (tgnext == 2)
        tgnext = 3;

    return (potable[tgprev + tgnext * 4] >> (tg * 2)) & 3;
}

static void ba_add_col(int x, int by, uint32_t word) {
    for (int iy = 0; iy < BLOCKSIZE; iy++)
        ba_fba[by * BLOCKSIZE + iy][x] += (word >> iy) & 1;
}

static void ba_decode_src(void) {
    memset(ba_fba, 0, sizeof(ba_fba));

    for (int by = 0; by < BLKY; by++) {
        for (int bx = 0; bx < BLKX; bx++) {
            int idx = by * BLKX + bx;
            graphictype *g = ba_ctx.glyphdata[ba_ctx.curmap[idx]];
            graphictype *gp =
                ba_ctx.glyphdata[ba_ctx.curmap[bx > 0 ? idx - 1 : idx]];
            graphictype *gn =
                ba_ctx.glyphdata[ba_ctx.curmap[bx < BLKX - 1 ? idx + 1 : idx]];

            for (int sub = 0; sub < 2; sub++) {
                uint32_t left_prev = bx > 0 ? gp[BLOCKSIZE - 1] : g[1];
                uint32_t right_next =
                    bx < BLKX - 1 ? gn[0] : g[BLOCKSIZE - 2];

                ba_add_col(bx * BLOCKSIZE, by,
                           ba_edge_partial(left_prev, g[0], g[1], sub));
                for (int sx = 1; sx < BLOCKSIZE - 1; sx++)
                    ba_add_col(bx * BLOCKSIZE + sx, by, g[sx] >> (sub * 8));
                ba_add_col(bx * BLOCKSIZE + BLOCKSIZE - 1, by,
                           ba_edge_partial(g[BLOCKSIZE - 2], g[BLOCKSIZE - 1],
                                           right_next, sub));
            }
        }
    }

    for (int sy = 0; sy < RESY; sy++) {
        for (int sx = 0; sx < RESX; sx++) {
            int v;

            if ((sy & (BLOCKSIZE - 1)) == 0)
                v = ba_pixel_blend(ba_fba[sy + 1][sx], ba_fba[sy][sx],
                                   sy > 0 ? ba_fba[sy - 1][sx] : ba_fba[sy + 1][sx]);
            else if ((sy & (BLOCKSIZE - 1)) == (BLOCKSIZE - 1))
                v = ba_pixel_blend(
                    sy < RESY - 1 ? ba_fba[sy + 1][sx] : ba_fba[sy - 1][sx],
                    ba_fba[sy][sx], ba_fba[sy - 1][sx]);
            else
                v = ba_fba[sy][sx];

            ba_src[sy][sx] = (uint8_t)v;
        }
    }
}

static void ba_blit(void) {
    static const uint32_t palette[4] = {0xFF000000u, 0xFF808080u, 0xFFFFFFFFu,
                                        0xFFFFFFFFu};
    uint32_t *fb = (uint32_t *)ba_fb;
    int vh = RESY * ba_scale;

    ba_decode_src();

#if BADAPPLE_ROTATE == 90 || BADAPPLE_ROTATE == 270
    for (int sx = 0; sx < RESX; sx++) {
        uint32_t *p = ba_line;

        for (int sy = 0; sy < RESY; sy++) {
            uint32_t color = palette[ba_src[sy][sx]];

            for (int k = 0; k < ba_scale; k++)
                *p++ = color;
        }

        for (int k = 0; k < ba_scale; k++) {
            int lx = ba_x0 + sx * ba_scale + k;

#if BADAPPLE_ROTATE == 90
            int y = ba_lw - 1 - lx;

            memcpy(fb + (size_t)y * ba_stride + ba_y0, ba_line,
                   (size_t)vh * sizeof(uint32_t));
#else
            int y = lx;
            uint32_t *dst = fb + (size_t)y * ba_stride + (ba_lh - 1 - ba_y0);

            for (int j = 0; j < vh; j++)
                dst[-j] = ba_line[j];
#endif
        }
    }
#else
    int vw = RESX * ba_scale;

    for (int sy = 0; sy < RESY; sy++) {
        uint32_t *line = ba_line;

        for (int sx = 0; sx < RESX; sx++) {
            uint32_t color = palette[ba_src[sy][sx]];

            for (int k = 0; k < ba_scale; k++)
                *line++ = color;
        }

        uint32_t *dst = fb + (size_t)(ba_y0 + sy * ba_scale) * ba_stride + ba_x0;
        size_t bytes = (size_t)vw * sizeof(uint32_t);

        for (int k = 0; k < ba_scale; k++) {
            memcpy(dst, ba_line, bytes);
            dst += ba_stride;
        }
    }
#endif
}

void play_badapple(void) {
#ifdef BADAPPLE_NO_PORT
    printf("badapple: no port selected, skipping\n");
    return;
#endif
    uint32_t va = *(volatile uint32_t *)LK_FB_VA_ADDR;
    uint32_t pa = *(volatile uint32_t *)LK_FB_PA_ADDR;
    int width = ((int (*)(void))(LK_GET_WIDTH | 1))();
    int height = ((int (*)(void))(LK_GET_HEIGHT | 1))();

    printf("badapple: fb_va=0x%08x fb_pa=0x%08x %dx%d\n", va, pa, width, height);

    if (ba_addr_ok(va))
        ba_fb = va;
    else if (ba_addr_ok(pa))
        ba_fb = pa;
    else {
        printf("badapple: no usable framebuffer, skipping\n");
        return;
    }

    if (width < RESX || width > 4096)
        width = 1200;
    if (height < RESY || height > 4096)
        height = 1920;

    ba_w = width;
    ba_h = height;
    ba_stride = (width + 31) & ~31;

#if BADAPPLE_ROTATE == 90 || BADAPPLE_ROTATE == 270
    ba_lw = height;
    ba_lh = width;
#else
    ba_lw = width;
    ba_lh = height;
#endif

    int scale_x = ba_lw / RESX;
    int scale_y = ba_lh / RESY;

    ba_scale = scale_x < scale_y ? scale_x : scale_y;
    if (ba_scale < 1)
        ba_scale = 1;
    if (ba_scale > BADAPPLE_MAX_SCALE)
        ba_scale = BADAPPLE_MAX_SCALE;

    ba_x0 = (ba_lw - RESX * ba_scale) / 2;
    ba_y0 = (ba_lh - RESY * ba_scale) / 2;

    printf("badapple: fb=0x%08x rot=%d scale=%d stride=%d at +(%d,%d)\n", ba_fb,
           BADAPPLE_ROTATE, ba_scale, ba_stride, ba_x0, ba_y0);
    printf("badapple: %d frames/loop, hold a volume key to continue boot\n",
           BADAPPLE_FRAMES);

    ba_delay(1000);

#if BADAPPLE_TEST_PATTERN
    ba_test_pattern();
    ba_display_update();
    ba_delay(500);
#endif

    ba_clear(0xFF000000u);
    ba_display_update();

    memset(&ba_ctx, 0, sizeof(ba_ctx));
    ba_play_setup(&ba_ctx);

#if BADAPPLE_USE_TIMER
    uint32_t tpm = ba_ticks_per_ms();
    uint32_t period = tpm ? (tpm * 1000u) / BADAPPLE_FPS : 0;
    bool use_timer = period != 0;
    uint32_t next_due = ba_ticks() + period;
    int skipped = 0;

    if (!use_timer)
        printf("badapple: timer unavailable, using fixed delay\n");
#endif

    int frame = 0;
    int held = 0;

    ba_wdt_kick();

    for (;;) {
        ba_wdt_kick();
        ba_play_frame(&ba_ctx);

#if BADAPPLE_USE_TIMER
        if (use_timer) {
            uint32_t now = ba_ticks();

            if ((int32_t)(now - next_due) >= (int32_t)period &&
                skipped < BADAPPLE_MAX_SKIP) {
                // Behind by a full frame: drop the draw but still advance the
                // timeline. Cap consecutive drops so we never go fully black.
                skipped++;
            } else {
                ba_blit();
                ba_display_update();
                skipped = 0;
            }

            next_due += period;

            while ((int32_t)(ba_ticks() - next_due) < 0)
                ba_wdt_kick();
        } else
#endif
        {
            ba_blit();
            ba_display_update();
            ba_delay(BADAPPLE_FRAME_DELAY_MS);
        }

        if ((frame % BADAPPLE_KEY_POLL_FRAMES) == 0) {
            if (ba_exit_requested()) {
                if (++held >= BADAPPLE_HOLD_POLLS)
                    break;
            } else {
                held = 0;
            }
        }

        if (++frame >= BADAPPLE_FRAMES) {
            frame = 0;
#if BADAPPLE_LOOP
            ba_video_restart();
#else
            break;
#endif
        }
    }

    ba_clear(0xFF000000u);
    ba_display_update();

    printf("badapple: done\n");
}
