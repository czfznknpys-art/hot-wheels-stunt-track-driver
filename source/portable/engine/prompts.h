#pragma once
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
#include "../sdl/desktop_prompts.h"
#else
#define PROMPT_TITLE "D-PAD  CHOOSE     X  SELECT"
#define PROMPT_TRACK "O  BACK     X  SELECT"
#define PROMPT_BACK "O  BACK"
#define PROMPT_NEXT "X  NEXT"
#define PROMPT_CAR "O BACK   X RACE"
#define PROMPT_SLOT "O  BACK     X  EDIT"
#define PROMPT_BUILD "D-PAD PICK  X ADD  SQ UNDO  START SAVE/RACE  O BACK"
#define PROMPT_CLOSE "TAP OR CIRCLE TO RETURN"
#define PROMPT_SHELF "SQUARE   TROPHIES"
#define PROMPT_WIRE "TRIANGLE   WIRE"
#endif
