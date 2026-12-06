//
// SPDX-FileCopyrightText: 2026 Kultrinhaa_ <pedrootaviopluss@proton.me>
// SPDX-License-Identifier: AGPL-3.0-or-later
//

#include <board_ops.h>

#include "badapple.h"

void board_early_init(void) {
    printf("Entering early init for Lenovo Tab M10 FHD Plus (2nd Gen)\n");
}

void board_late_init(void) {
    printf("Entering late init for Lenovo Tab M10 FHD Plus (2nd Gen)\n");
#ifdef CONFIG_BADAPPLE
    play_badapple();
#endif
}
