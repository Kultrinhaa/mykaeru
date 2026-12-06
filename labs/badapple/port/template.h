//
// SPDX-FileCopyrightText: 2026 Kultrinhaa_ <pedrootaviopluss@proton.me>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Bad Apple port template.
//
// Copy this file to port/<device>.h and replace every 0x00000000u with the
// real value for your device's LK. Any value left at 0 is treated as
// "not filled in": the player prints a message and returns instead of
// touching hardware, so a half-finished port is safe.
//
// Keep the #ifndef guards so a value can also be overridden with -D.
//

#pragma once

#ifndef LK_FB_VA_ADDR
#define LK_FB_VA_ADDR 0x00000000u
#endif
#ifndef LK_FB_PA_ADDR
#define LK_FB_PA_ADDR 0x00000000u
#endif
#ifndef LK_GET_WIDTH
#define LK_GET_WIDTH 0x00000000u
#endif
#ifndef LK_GET_HEIGHT
#define LK_GET_HEIGHT 0x00000000u
#endif
#ifndef LK_DISP_UPDATE
#define LK_DISP_UPDATE 0x00000000u
#endif
#ifndef LK_MDELAY
#define LK_MDELAY 0x00000000u
#endif
#ifndef LK_DETECT_KEY
#define LK_DETECT_KEY 0x00000000u
#endif
#ifndef LK_WDT_RESTART
#define LK_WDT_RESTART 0x00000000u
#endif
#ifndef LK_WDT_RESTART_KEY
#define LK_WDT_RESTART_KEY 0x00000000u
#endif
#ifndef LK_TIMER_NOW
#define LK_TIMER_NOW 0x00000000u
#endif

// 0 = portrait as-is, 90/270 = rotate the landscape video onto the panel.
#ifndef BADAPPLE_ROTATE
#define BADAPPLE_ROTATE 270
#endif
