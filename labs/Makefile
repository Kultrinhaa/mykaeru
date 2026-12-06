# SPDX-License-Identifier: GPL-2.0
#
# "Labs" are self-contained demos built into a library archive.
# Objects are only pulled into the final image when a board references them,
# so adding a lab here is free for boards that don't use it.

# Keep at least one member in labs/lib.a so the top-level archive list still
# resolves when every lab is disabled.
lib-y += stub.o

lib-$(CONFIG_BADAPPLE) += badapple/badapple.o

ifeq ($(CONFIG_BADAPPLE),y)
# Per-device port for the Bad Apple player.
#
# To add a device:
#   1. copy labs/badapple/port/template.h to port/<name>.h and fill in every
#      value (labs/badapple/port/achilles6_row_wifi.h is a worked example)
#   2. add one line below:
#        ccflags-$(CONFIG_<BOARD>) += -include $(srctree)/labs/badapple/port/<name>.h
#
# Port headers guard values with #ifndef, and badapple.c includes port/none.h as
# a fallback. If no port is selected (or a value is still 0), none.h marks the
# build as port-less and play_badapple() returns safely.
ccflags-$(CONFIG_LENOVO_ACHILLES6_ROW_WIFI) += -include $(srctree)/labs/badapple/port/achilles6_row_wifi.h
endif
