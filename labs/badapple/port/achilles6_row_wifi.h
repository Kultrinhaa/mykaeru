//
// SPDX-FileCopyrightText: 2026 Kultrinhaa_ <pedrootaviopluss@proton.me>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Port for: Lenovo Tab M10 FHD Plus (2nd Gen) - MT6765 / achilles6_row_wifi
//
// A port header only declares where the running LK keeps its framebuffer and
// which LK helpers the player may call. This file is a worked example: to
// support a new device, copy port/template.h (or this file) to port/<name>.h,
// fill in the values, then select it in labs/Makefile with:
//     ccflags-$(CONFIG_<BOARD>) += -include $(srctree)/labs/badapple/port/<name>.h
//

#pragma once

#ifndef LK_FB_VA_ADDR
#define LK_FB_VA_ADDR 0x480BF0D0u
#endif
#ifndef LK_FB_PA_ADDR
#define LK_FB_PA_ADDR 0x480BF0C4u
#endif
#ifndef LK_GET_WIDTH
#define LK_GET_WIDTH 0x48015600u
#endif
#ifndef LK_GET_HEIGHT
#define LK_GET_HEIGHT 0x48015700u
#endif
#ifndef LK_DISP_UPDATE
#define LK_DISP_UPDATE 0x480010C8u
#endif
#ifndef LK_MDELAY
#define LK_MDELAY 0x4800489Cu
#endif
#ifndef LK_DETECT_KEY
#define LK_DETECT_KEY 0x48004AA4u
#endif
#ifndef LK_WDT_RESTART
#define LK_WDT_RESTART 0x10007008u
#endif
#ifndef LK_WDT_RESTART_KEY
#define LK_WDT_RESTART_KEY 0x1971u
#endif
#ifndef LK_TIMER_NOW
#define LK_TIMER_NOW 0x480048C0u
#endif

// The video is landscape; this panel is mounted rotated 270 degrees.
#ifndef BADAPPLE_ROTATE
#define BADAPPLE_ROTATE 270
#endif
