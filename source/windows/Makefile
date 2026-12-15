OUT ?= $(abspath ../../build/windows)
.PHONY: all
all:
	$(MAKE) -C .. -f portable/Makefile OUT="$(OUT)" CC="$(CC)" CFLAGS="$(CFLAGS) -DSTUNT_WINDOWS" sdl
