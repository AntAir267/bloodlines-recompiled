# Vampire: The Masquerade - Bloodlines on the AntiStatic toolkit. GEN is the translator's output, made from
# your own copy of the game (BUILDING.md): never commit or share it. TK is the toolkit's checkout.
TK   ?= third_party/antistatic
SDL3 ?= /usr
# a DXVK 3.x native build: its d3d9.h, and the library for option renderer = dxvk
DXVK ?= third_party/dxvk-native
PY   ?= python3
CC   := gcc
ZLIB_LIBS   ?= -lz
FFMPEG_LIBS ?= -lavformat -lavcodec -lswresample -lavutil
EXTRA_CFLAGS ?=
GEN  ?= build/gen
OBJ  ?= build/obj

CF := -std=gnu11 -O1 -fno-strict-aliasing -frounding-math -w -DCPU_FAST_MEM \
      -Iport -I$(TK)/runtime/win32 -I$(TK)/runtime/cpu -I$(TK)/runtime/rewrite -I$(GEN) -I$(SDL3)/include \
      -I$(TK)/runtime/d3d9 -Ibuild/d3d9 -I$(DXVK)/include/dxvk -I$(TK)/runtime/vk9 -Ibuild/vk9 $(EXTRA_CFLAGS)

# toolkit files with our changes (patches/), until a release has them
PATCHED = d3d9_msaa win vk_core

SRC_GEN = $(wildcard $(GEN)/*.c)
SRC_RT  = $(filter-out %/d3d9_msaa.c %/win.c %/vk_core.c,$(wildcard $(TK)/runtime/win32/*.c $(TK)/runtime/rewrite/*.c) $(TK)/runtime/cpu/fpu.c $(TK)/runtime/music/mss32.c \
          $(wildcard $(TK)/runtime/d3d9/*.c $(TK)/runtime/vk9/*.c))
OBJS = $(patsubst $(GEN)/%.c,$(OBJ)/gen/%.o,$(SRC_GEN)) $(patsubst $(TK)/runtime/%.c,$(OBJ)/rt/%.o,$(SRC_RT)) $(OBJ)/d3d9_gen.o \
       $(patsubst port/%.c,$(OBJ)/port/%.o,$(wildcard port/*.c)) $(OBJ)/post_shaders.o \
       $(PATCHED:%=$(OBJ)/patched/%.o)

objs: $(OBJS)
# everything but the translated game
handwritten: $(filter-out $(OBJ)/gen/%,$(OBJS))

build/vtmb: $(OBJS)
	$(CC) -rdynamic -Wl,--wrap=msaa_device,--wrap=msaa_reset -o $@ $(OBJS) -L$(SDL3)/lib -lSDL3 -Wl,-rpath,'$$ORIGIN/lib' -pthread -lm -ldl $(ZLIB_LIBS) $(FFMPEG_LIBS)

$(OBJ)/gen/%.o: $(GEN)/%.c
	@mkdir -p $(@D)
	$(CC) $(CF) -c $< -o $@

$(OBJ)/rt/%.o: $(TK)/runtime/%.c
	@mkdir -p $(@D)
	$(CC) $(CF) -c $< -o $@

build/d3d9/d3d9_gen.c: $(TK)/tools/d3d9/d3d9gen.py $(DXVK)/include/dxvk/d3d9.h
	@mkdir -p $(@D)
	$(PY) $^ $@

$(OBJ)/d3d9_gen.o: build/d3d9/d3d9_gen.c
	@mkdir -p $(@D)
	$(CC) $(CF) -c $< -o $@

build/patched/d3d9_msaa.c: $(TK)/runtime/d3d9/d3d9_msaa.c
build/patched/win.c: $(TK)/runtime/win32/win.c
build/patched/vk_core.c: $(TK)/runtime/vk9/vk_core.c
build/patched/%.c: patches/%.patch
	@mkdir -p $(@D)
	patch -s -o $@ $(filter %.c,$^) $<
$(OBJ)/patched/%.o: build/patched/%.c build/d3d9/d3d9_gen.c
	@mkdir -p $(@D)
	$(CC) $(CF) -c $< -o $@

# the bridge's own files include the generated header
$(filter $(OBJ)/rt/d3d9/%,$(OBJS)): build/d3d9/d3d9_gen.c

$(OBJ)/port/%.o: port/%.c $(wildcard port/*.h)
	@mkdir -p $(@D)
	$(CC) $(CF) -c $< -o $@

# AntiStatic's own Vulkan renderer (port/d3d9_renderer.c, option renderer = vulkan): its fixed-function
# and gamma shaders as C arrays (glslangValidator, checked by spirv-val); the saved SPIR-V of the game's
# shaders is dropped when the compiler changes (VK_SPV_BUILD)
GLSLANG ?= glslangValidator
SPIRV_VAL ?= spirv-val
VKH = build/vk9/ff_vert.h build/vk9/ff_frag.h build/vk9/gamma_vert.h build/vk9/gamma_frag.h
build/vk9/%_vert.h: $(TK)/runtime/vk9/shaders/%.vert
	@mkdir -p $(@D)
	$(GLSLANG) -V --target-env vulkan1.3 -o build/vk9/$*_vert.spv $< > /dev/null
	$(SPIRV_VAL) --target-env vulkan1.3 build/vk9/$*_vert.spv
	$(GLSLANG) -V --target-env vulkan1.3 --vn vk_$*_vert -o $@ $< > /dev/null
build/vk9/%_frag.h: $(TK)/runtime/vk9/shaders/%.frag
	@mkdir -p $(@D)
	$(GLSLANG) -V --target-env vulkan1.3 -o build/vk9/$*_frag.spv $< > /dev/null
	$(SPIRV_VAL) --target-env vulkan1.3 build/vk9/$*_frag.spv
	$(GLSLANG) -V --target-env vulkan1.3 --vn vk_$*_frag -o $@ $< > /dev/null
$(filter $(OBJ)/rt/vk9/%,$(OBJS)): $(VKH) build/d3d9/d3d9_gen.c
$(OBJ)/rt/vk9/vk_spv.o: CF += -DVK_SPV_BUILD=0x$(shell cat $(TK)/runtime/vk9/vk_spv.c $(TK)/runtime/vk9/vk_abi.h | sha1sum | cut -c1-8)u
$(OBJ)/port/d3d9_renderer.o $(OBJ)/port/ao.o: build/d3d9/d3d9_gen.c
# our own passes' shaders (port/ao.c), assembled into arrays
build/post_shaders.c: $(wildcard shaders/post/*)
	@mkdir -p $(@D)
	$(PY) $(TK)/tools/d3d9/d3dasm.py ntable shaders/post $@ post
	@touch $@
$(OBJ)/post_shaders.o: build/post_shaders.c
	@mkdir -p $(@D)
	$(CC) $(CF) -c $< -o $@

# every object includes port.h (through runtime.h)
$(OBJS): port/port.h

.PHONY: objs handwritten
