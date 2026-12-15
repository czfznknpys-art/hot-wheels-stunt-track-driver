# Relative to the root of the C source tree.
STUNT_ROOT ?= .
ENGINE := $(filter-out lift/lifted.c %/fixture.c,$(patsubst $(STUNT_ROOT)/%,%,$(wildcard $(STUNT_ROOT)/*.c $(STUNT_ROOT)/*/*.c)))
COMMON := $(ENGINE) $(addprefix portable/engine/,bridge.c app.c art.c profile.c editor.c menu.c media.c) recovery/results/results.c

# The portable reference library also includes isolated service and runtime
# models. The application links only its own service adapters.
MODEL_DIRS := crt early late mid render results screens sound sysio tail
MODELS := $(ENGINE) recovery/abi/hooks.c $(patsubst $(STUNT_ROOT)/%,%,$(foreach dir,$(MODEL_DIRS),$(wildcard $(STUNT_ROOT)/recovery/$(dir)/*.c)))
