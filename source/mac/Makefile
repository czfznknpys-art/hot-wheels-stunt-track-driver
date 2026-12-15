export SDL_CFLAGS ?= $(shell sdl2-config --cflags)
export SDL_LIBS ?= $(shell sdl2-config --libs)
OUT ?= $(abspath ../../build/mac)
.PHONY: all
all:
	$(MAKE) -C .. -f portable/Makefile OUT="$(OUT)" CC=clang CFLAGS="$(CFLAGS) -DSTUNT_MAC" sdl

.PHONY: test-mouse
test-mouse: all
	clang -DSTUNT_MAC -I../portable/engine $$(sdl2-config --cflags) tests/test_mouse.c "$(OUT)/libstunt.a" $$(sdl2-config --libs) -lm -o "$(OUT)/test-mouse"
	"$(OUT)/test-mouse" "$(HOME)/Library/Application Support/StuntTrackDriver"
