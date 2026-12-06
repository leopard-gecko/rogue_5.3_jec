# Rogue 5.3 JEC: default GNU make entry point on macOS and Linux.
# GNU make searches GNUmakefile before the original Berkeley Makefile.
# Keep the historical Makefile untouched for source comparison.
.DEFAULT_GOAL := all
# Select a native Windows build only for the MSYS2 UCRT64 environment.
# A cross-compile from Linux may explicitly use `make -f Makefile.win`.
# Keep the 1983 Makefile and the macOS/Linux Makefile.jec unchanged.
ifeq ($(MSYSTEM),UCRT64)
include Makefile.win
else
include Makefile.jec
endif
