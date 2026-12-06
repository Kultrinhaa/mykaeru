//
// SPDX-FileCopyrightText: 2026 Kultrinhaa_ <pedrootaviopluss@proton.me>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Keeps labs/lib.a a valid archive when every lab is disabled, so the fixed
// archive list in the top-level Makefile still resolves. Nothing references
// this symbol, so the linker never pulls it into the final image.

void labs_archive_stub(void) {
}
