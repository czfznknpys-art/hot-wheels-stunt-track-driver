OUT ?= $(abspath ../../build/mac)
.PHONY: all
all:
	$(MAKE) -C .. -f portable/Makefile OUT="$(OUT)" CC=clang CFLAGS="$(CFLAGS) -DSTUNT_MAC" sdl
