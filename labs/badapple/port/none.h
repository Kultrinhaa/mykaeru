//
// SPDX-FileCopyrightText: 2026 Kultrinhaa_ <pedrootaviopluss@proton.me>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Fallback port used when no board-specific port is selected.
//
// It fills any missing LK_* value with 0 and defines BADAPPLE_NO_PORT, which
// makes play_badapple() return before touching hardware. A real port defines
// every value before this file is reached, so none of this is used.

#pragma once

#ifndef LK_FB_VA_ADDR
#define LK_FB_VA_ADDR 0u
#endif
#ifndef LK_FB_PA_ADDR
#define LK_FB_PA_ADDR 0u
#endif
#ifndef LK_GET_WIDTH
#define LK_GET_WIDTH 0u
#endif
#ifndef LK_GET_HEIGHT
#define LK_GET_HEIGHT 0u
#endif
#ifndef LK_DISP_UPDATE
#define LK_DISP_UPDATE 0u
#endif
#ifndef LK_MDELAY
#define LK_MDELAY 0u
#endif
#ifndef LK_DETECT_KEY
#define LK_DETECT_KEY 0u
#endif
#ifndef LK_WDT_RESTART
#define LK_WDT_RESTART 0u
#endif
#ifndef LK_WDT_RESTART_KEY
#define LK_WDT_RESTART_KEY 0u
#endif
#ifndef LK_TIMER_NOW
#define LK_TIMER_NOW 0u
#endif

// Now that every value is defined, a port that still has a 0x0 placeholder is
// treated as not filled in.
#if (LK_FB_VA_ADDR == 0) || (LK_FB_PA_ADDR == 0) || \
    (LK_GET_WIDTH == 0) || (LK_GET_HEIGHT == 0) || \
    (LK_DISP_UPDATE == 0) || (LK_MDELAY == 0) || \
    (LK_DETECT_KEY == 0) || (LK_WDT_RESTART == 0) || \
    (LK_WDT_RESTART_KEY == 0)
#define BADAPPLE_NO_PORT
#endif
