ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
OUT ?= /tmp/stunt-portable
include $(ROOT)/portable/sources.mk
FLAGS := -O2 -std=c11 -ffp-contract=off -Wall -Wextra -ffunction-sections -fdata-sections -Iportable/engine
OBJECTS := $(patsubst %.c,$(OUT)/obj/%.o,$(COMMON))
$(OUT)/libstunt.a: $(OBJECTS)
	rm -f $@
	$(AR) rcs $@ $^
$(OUT)/obj/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(FLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
-include $(OBJECTS:.o=.d)

SDL_CFLAGS ?= $(shell pkg-config --cflags sdl2)
SDL_LIBS ?= $(shell pkg-config --libs sdl2)
.PHONY: sdl browser wasm
sdl: $(OUT)/libstunt.a
	$(CC) $(FLAGS) $(CFLAGS) $(SDL_CFLAGS) portable/sdl/main.c $< $(SDL_LIBS) -lm -o $(OUT)/stunt
wasm:
	@mkdir -p $(OUT)/browser
	emcc $(FLAGS) $(COMMON) web/browser/web.c web/browser/video.c -lm \
	    -sMODULARIZE -sEXPORT_NAME=createStunt -sENVIRONMENT=worker \
	    -sEXPORTED_FUNCTIONS=_browser_open,_web_tick,_web_audio,_web_rgba \
	    -sEXPORTED_RUNTIME_METHODS=FS,WORKERFS,HEAPU8 \
	    -sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=4194304 \
	    -lworkerfs.js -o $(OUT)/browser/game.js
browser: wasm
	cp $(addprefix web/browser/,index.html worker.js layout.js layout.css app.webmanifest play.py Play.command) $(OUT)/browser/
	cp vita/livearea/icon0.png $(OUT)/browser/icon.png

.PHONY: replay wasm-replay
replay: $(OUT)/libstunt.a
	$(CC) $(FLAGS) $(CFLAGS) vita/tests/replay.c $< -lm -o $(OUT)/replay
wasm-replay:
	@mkdir -p $(OUT)
	emcc $(FLAGS) $(COMMON) vita/tests/replay.c -lm -sNODERAWFS -sENVIRONMENT=node \
	    -sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=4194304 -o $(OUT)/replay.js

.PHONY: smoke
smoke: $(OUT)/libstunt.a
	$(CC) $(FLAGS) -DSTUNT_SDL_TEST $(SDL_CFLAGS) portable/sdl/main.c $< $(SDL_LIBS) -lm -o $(OUT)/sdl-test
	sh portable/sdl/smoke.sh $(OUT)/sdl-test "$(DATA)"

.PHONY: models
models: $(OUT)/libmodels.a
$(OUT)/libmodels.a: $(patsubst %.c,$(OUT)/obj/%.o,$(MODELS))
	rm -f $@
	$(AR) rcs $@ $^

.PHONY: media
media: $(OUT)/libstunt.a
	$(CC) $(FLAGS) $(CFLAGS) portable/tests/media.c $< -lm -o $(OUT)/media
	emcc $(FLAGS) $(COMMON) portable/tests/media.c -lm -sNODERAWFS -sENVIRONMENT=node \
	    -sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=4194304 -o $(OUT)/media.js
