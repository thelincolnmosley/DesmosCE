# ----------------------------
# Makefile Options
# ----------------------------

NAME = DESMOS
ICON = icon.png
DESCRIPTION = "Desmos Graphing (Ohio)"
COMPRESSED = YES
ARCHIVED = NO

CFLAGS = -Wall -Wextra -Oz
CXXFLAGS = -Wall -Wextra -Oz
LTO = YES
HAS_PRINTF = NO
HAS_LIBCXX = NO

# ----------------------------

include $(shell cedev-config --makefile)
