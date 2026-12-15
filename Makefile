OUT := $(CURDIR)/build
.PHONY: core models replay sdl browser wasm-replay media vita
core:
	$(MAKE) -C source -f portable/Makefile OUT="$(OUT)" "$(OUT)/libstunt.a"
models replay sdl browser wasm-replay media:
	$(MAKE) -C source -f portable/Makefile OUT="$(OUT)" $@
vita:
	$(MAKE) -C source/vita OUT="$(OUT)/vita" package

.PHONY: mac windows
mac windows:
	$(MAKE) -C source/$@
