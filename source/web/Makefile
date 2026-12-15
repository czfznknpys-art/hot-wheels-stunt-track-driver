OUT ?= $(abspath ../../build)
.PHONY: browser web
browser:
	$(MAKE) -C .. -f portable/Makefile OUT="$(OUT)" browser

# Optional Linux streaming server
STUNT_ROOT := ..
include ../portable/sources.mk
web:
	@mkdir -p $(OUT)
	$(CC) -O2 -std=c11 -ffp-contract=off -I../portable/engine -fPIC -shared $(addprefix ../,$(COMMON)) browser/web.c -Wl,-z,defs -lm -o $(OUT)/web.so
