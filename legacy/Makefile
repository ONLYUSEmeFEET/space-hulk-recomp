# Space Hulk: Vengeance of the Blood Angels – 1:1 HULKW95.EXE C99 Static Recompilation (x86_64)
# Primary UCRT64 MinGW-w64 GCC Makefile (works out of the box with C:\msys64\ucrt64\bin)

CC       := gcc
CXX      := g++
WINDRES  := windres
CFLAGS   := -std=c99 -O2 -DNDEBUG -MMD -MP -Wall -Wextra -Werror=implicit-function-declaration -Isrc
CXXFLAGS := -std=c++20 -O2 -DNDEBUG -MMD -MP -Wall -Wextra -Isrc
SECFLAGS := -static-libgcc -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va
LDFLAGS  := -lm

SDL2_BIN    := C:/msys64/ucrt64/bin/SDL2.dll
SDL2_CFLAGS := -IC:/msys64/ucrt64/include/SDL2 -Dmain=SDL_main
SDL2_LIBS   := -LC:/msys64/ucrt64/lib -lmingw32 -lSDL2main -lSDL2 -lopengl32 -lwinmm -lm

BUILD_DIR := build
DIST_DIR  := dist/space-hulk-win11-x64

FORMAT_SRCS := \
	src/formats/sh_huff.c \
	src/formats/sh_mis.c \
	src/formats/sh_gfx_formats.c \
	src/formats/sh_audio_formats.c

PLATFORM_SRCS := \
	src/platform/fs_hulkdata.c \
	src/platform/config_ini.c \
	src/platform/input_sdl.c \
	src/platform/video_sdl_gl.c \
	src/platform/audio_sdl.c

RECOMP_SRCS := \
	src/recomp/sh_globals.c \
	src/recomp/sh_hal_bridge.c \
	src/recomp/sh_fastfile_tgv_orig.c \
	src/recomp/sh_voice_audio_orig.c \
	src/recomp/sh_raster_orig.c \
	src/recomp/sh_sprites_orig.c \
	src/recomp/sh_nav_doors_orig.c \
	src/recomp/sh_mission_orig.c \
	src/recomp/sh_terminator_orig.c \
	src/recomp/sh_combat_orig.c \
	src/recomp/sh_stealer_ai_orig.c \
	src/recomp/sh_vectorview_orig.c \
	src/recomp/sh_scanner_ui_orig.c \
	src/recomp/sh_frontend_orig.c

FORMAT_OBJS   := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(FORMAT_SRCS))
PLATFORM_OBJS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(PLATFORM_SRCS))
RECOMP_OBJS   := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(RECOMP_SRCS))

.PHONY: all tests test_structs test_parity dist clean

all: $(BUILD_DIR)/space_hulk.exe tests test_structs test_parity

tests: $(BUILD_DIR)/test_formats.exe

test_structs: $(BUILD_DIR)/test_orig_structs.exe

test_parity: $(BUILD_DIR)/test_recomp_parity.exe

$(BUILD_DIR)/space_hulk.res: src/platform/space_hulk.rc src/platform/space_hulk.manifest
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	$(WINDRES) -I src/platform -i src/platform/space_hulk.rc -O coff -o $@

$(BUILD_DIR)/space_hulk.exe: $(FORMAT_OBJS) $(PLATFORM_OBJS) $(RECOMP_OBJS) $(BUILD_DIR)/main.o $(BUILD_DIR)/space_hulk.res
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	$(CC) $(CFLAGS) $(SECFLAGS) -o $@ $^ $(SDL2_LIBS)
	@copy /Y "$(subst /,\,$(SDL2_BIN))" "$(BUILD_DIR)\SDL2.dll" >nul

$(BUILD_DIR)/test_formats.exe: $(FORMAT_OBJS) $(BUILD_DIR)/tests/test_formats.o
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	$(CC) $(CFLAGS) $(SECFLAGS) -o $@ $^ $(LDFLAGS)

$(BUILD_DIR)/test_orig_structs.exe: $(BUILD_DIR)/formats/sh_mis.o $(BUILD_DIR)/tests/test_orig_structs.o
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	$(CC) $(CFLAGS) $(SECFLAGS) -o $@ $^ $(LDFLAGS)

$(BUILD_DIR)/test_recomp_parity.exe: $(FORMAT_OBJS) $(PLATFORM_OBJS) $(RECOMP_OBJS) $(BUILD_DIR)/tests/test_recomp_parity.o
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	$(CC) $(CFLAGS) $(SECFLAGS) -o $@ $^ $(SDL2_LIBS)
	@copy /Y "$(subst /,\,$(SDL2_BIN))" "$(BUILD_DIR)\SDL2.dll" >nul

dist: $(BUILD_DIR)/space_hulk.exe
	@if exist "dist" rmdir /s /q "dist"
	@mkdir "$(subst /,\,$(DIST_DIR))"
	@copy /Y "$(subst /,\,$(BUILD_DIR)/space_hulk.exe)" "$(subst /,\,$(DIST_DIR))\space_hulk.exe" >nul
	@copy /Y "$(subst /,\,$(SDL2_BIN))" "$(subst /,\,$(DIST_DIR))\SDL2.dll" >nul
	@copy /Y "README.md" "$(subst /,\,$(DIST_DIR))\README.md" >nul
	@copy /Y "THIRD_PARTY_NOTICES.md" "$(subst /,\,$(DIST_DIR))\THIRD_PARTY_NOTICES.md" >nul
	@echo [dist] Staged clean portable Windows 11 x64 folder in $(DIST_DIR)

$(BUILD_DIR)/main.o: src/main.c
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	$(CC) $(CFLAGS) $(SDL2_CFLAGS) -c -o $@ $<

$(BUILD_DIR)/formats/%.o: src/formats/%.c
	@if not exist "$(BUILD_DIR)\formats" mkdir "$(BUILD_DIR)\formats"
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/platform/%.o: src/platform/%.c
	@if not exist "$(BUILD_DIR)\platform" mkdir "$(BUILD_DIR)\platform"
	$(CC) $(CFLAGS) $(SDL2_CFLAGS) -c -o $@ $<

$(BUILD_DIR)/recomp/%.o: src/recomp/%.c
	@if not exist "$(BUILD_DIR)\recomp" mkdir "$(BUILD_DIR)\recomp"
	$(CC) $(CFLAGS) $(SDL2_CFLAGS) -c -o $@ $<

$(BUILD_DIR)/tests/test_recomp_parity.o: tests/test_recomp_parity.c
	@if not exist "$(BUILD_DIR)\tests" mkdir "$(BUILD_DIR)\tests"
	$(CC) $(CFLAGS) $(SDL2_CFLAGS) -c -o $@ $<

$(BUILD_DIR)/tests/%.o: tests/%.c
	@if not exist "$(BUILD_DIR)\tests" mkdir "$(BUILD_DIR)\tests"
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	@if exist "$(BUILD_DIR)" rmdir /s /q "$(BUILD_DIR)"
	@if exist "dist" rmdir /s /q "dist"

ALL_DEPS := $(patsubst %.o,%.d,$(FORMAT_OBJS) $(PLATFORM_OBJS) $(RECOMP_OBJS) $(BUILD_DIR)/main.o $(BUILD_DIR)/tests/test_formats.o $(BUILD_DIR)/tests/test_orig_structs.o $(BUILD_DIR)/tests/test_recomp_parity.o)
-include $(ALL_DEPS)
