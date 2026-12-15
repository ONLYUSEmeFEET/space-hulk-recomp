# Space Hulk: Vengeance of the Blood Angels - Win11 port
#
# Phase 1: hulkhost (i686) runs the original HULKW95.EXE on host shims.
# Build with MSYS2 mingw32 (i686) GCC; see tools/build.ps1 which sets PATH and runs this.

CC       ?= gcc
BUILD    := build
CFLAGS   := -std=c11 -O2 -g -Wall -Wextra -Wno-format-truncation -Werror=implicit-function-declaration -Isrc \
            -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0601 -DSDL_MAIN_HANDLED -IC:/msys64/mingw32/include/SDL2 \
            -MMD -MP
# The host must stay out of 0x00400000-0x004B3000, which is reserved for the guest image.
# Windows places the main-thread stack and the default process heap first-fit in low memory,
# where a 2 MB stack lands exactly on 0x00400000. Keep both reservations tiny so they fit
# below the guest image; the guest itself runs on a dedicated thread with its own 1 MB stack.
NXFLAG   ?= -Wl,--disable-nxcompat
LDFLAGS  := -static-libgcc -Wl,--image-base,0x20000000 -Wl,--disable-dynamicbase -Wl,--large-address-aware \
            -Wl,--stack=0x20000 -Wl,--heap=0x20000 $(NXFLAG)
# --disable-nxcompat: the guest image lives in private (non-MEM_IMAGE) memory, and with DEP on
# ntdll rejects its SEH handlers (STATUS_INVALID_EXCEPTION_HANDLER, 0xC00001A5). See seh_selftest().
LIBS     := -LC:/msys64/mingw32/lib -lSDL2 -lgdi32 -lcomdlg32 -lwinmm -lole32 -lws2_32 -lm
SDL2_DLL := C:/msys64/mingw32/bin/SDL2.dll

HOST_SRCS := \
	src/host/main.c \
	src/host/hostlog.c \
	src/host/host_config.c \
	src/host/host_gamepad.c \
	src/host/disc_import.c \
	src/host/low_alloc.c \
	src/host/pe_loader.c \
	src/host/shim_resolve.c \
	src/host/shim_kernel32.c \
	src/host/shim_user32.c \
	src/host/shim_advapi32.c \
	src/host/shim_ddraw.c \
	src/host/shim_dsound.c \
	src/host/shim_dplay.c \
	src/host/shim_winmm.c \
	src/host/hook.c \
	src/host/oracle.c \
	src/host/ab_verify.c \
	src/host/script.c \
	src/reimpl/reimpl_registry.c \
	src/reimpl/math_rng_grid.c \
	src/reimpl/math_grid_b2a.c \
	src/reimpl/math_grid_b2b.c \
	src/reimpl/doors.c \
	src/reimpl/flames_fx.c \
	src/reimpl/objects.c \
	src/reimpl/objectives.c \
	src/reimpl/terminator.c \
	src/reimpl/orders_ai.c \
	src/reimpl/training_script.c \
	src/reimpl/mission.c \
	src/reimpl/stealer_ai_a.c \
	src/reimpl/stealer_ai_b.c \
	src/reimpl/combat_weapons.c \
	src/reimpl/close_assault.c \
	src/reimpl/wall_init.c \
	src/reimpl/sprites_parts.c \
	src/reimpl/renderer_3d.c \
	src/reimpl/raster_asm.c \
	src/reimpl/font_text.c \
	src/reimpl/tactical_ui_a.c \
	src/reimpl/tactical_ui_b.c \
	src/reimpl/scanner_a.c \
	src/reimpl/scanner_b.c \
	src/reimpl/hal_audio_sfx.c \
	src/reimpl/voice_speech.c \
	src/reimpl/fastfile.c \
	src/reimpl/tgv_video.c \
	src/reimpl/frontend_a.c \
	src/reimpl/frontend_b.c \
	src/reimpl/hal_system_crt.c \
	src/reimpl/hal_ddraw_input.c \
	src/reimpl/hal_audio_media.c \
	src/reimpl/hal_netplay_entry.c \
	src/reimpl/netplay_dplay.c

MISSION_SRCS := \
	src/mission/mis_format.c \
	src/mission/mis_autowall.c \
	src/mission/mis_validate.c \
	src/mission/mis_gen.c

ENH_SRCS := \
	src/enh/enh_config.c \
	src/enh/enh_extras.c \
	src/enh/enh_font.c \
	src/enh/enh_input.c \
	src/enh/enh_interp.c \
	src/enh/enh_overlay.c \
	src/enh/enh_pip.c \
	src/enh/enh_scene.c \
	src/enh/enh_texcache.c \
	src/enh/gl_loader.c \
	src/enh/gl_present.c \
	src/enh/gl_world.c \
	$(MISSION_SRCS)

EDITOR_SRCS := \
	src/editor/ed_main.c \
	src/editor/ed_canvas.c \
	src/editor/ed_ui.c \
	src/editor/ed_history.c \
	src/enh/gl_loader.c \
	src/enh/enh_font.c \
	$(MISSION_SRCS)

HOST_OBJS    := $(patsubst src/%.c,$(BUILD)/%.o,$(HOST_SRCS))
STND_OBJS    := $(patsubst src/%.c,$(BUILD)/standalone/%.o,$(HOST_SRCS))
X64_OBJS     := $(patsubst src/%.c,$(BUILD)/x64/%.o,$(HOST_SRCS))
ENH_X64_OBJS := $(patsubst src/%.c,$(BUILD)/enh_x64/%.o,$(HOST_SRCS) $(ENH_SRCS))
ED_X64_OBJS  := $(patsubst src/%.c,$(BUILD)/editor_x64/%.o,$(EDITOR_SRCS))
STND_LDFLAGS := -static-libgcc -Wl,--image-base,0x20000000 -Wl,--disable-dynamicbase -Wl,--large-address-aware \
                -Wl,--stack=0x20000 -Wl,--heap=0x20000

X64_CC      ?= C:/msys64/ucrt64/bin/gcc.exe
X64_WINDRES ?= C:/msys64/ucrt64/bin/windres.exe
X64_CFLAGS  := -std=c11 -O2 -g -Wall -Wextra -Wno-format-truncation -Werror=implicit-function-declaration -Isrc \
               -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0601 -DSDL_MAIN_HANDLED -DSH_STANDALONE \
               -IC:/msys64/ucrt64/include/SDL2 -MMD -MP
X64_LDFLAGS := -static-libgcc -Wl,--image-base,0x140000000 -Wl,--dynamicbase -Wl,--nxcompat \
               -Wl,--high-entropy-va -Wl,--tsaware \
               -Wl,--major-os-version,6 -Wl,--minor-os-version,1 \
               -Wl,--major-subsystem-version,6 -Wl,--minor-subsystem-version,1
X64_LIBS    := -LC:/msys64/ucrt64/lib -lSDL2 -lgdi32 -lcomdlg32 -lwinmm -lole32 -lws2_32 -lm
X64_SDL2    := C:/msys64/ucrt64/bin/SDL2.dll
X64_RES     := $(BUILD)/x64/host/hulk_x64.res
ENH_RES     := $(BUILD)/enh_x64/host/hulk_enhanced_x64.res
ED_RES      := $(BUILD)/editor_x64/editor/hulk_editor_x64.res
ENH_CFLAGS  := $(X64_CFLAGS) -DSH_ENHANCED
ENH_LIBS    := $(X64_LIBS) -lopengl32
ED_CFLAGS   := $(X64_CFLAGS) -DSH_EDITOR
ED_LIBS     := -LC:/msys64/ucrt64/lib -lSDL2 -lopengl32 -lcomdlg32 -lgdi32 -lm

.PHONY: all standalone x64 enhanced editor clean

all: $(BUILD)/hulkhost.exe

standalone: $(BUILD)/hulk_standalone.exe

x64: $(BUILD)/x64/hulk_x64.exe

enhanced: $(BUILD)/x64/hulk_enhanced_x64.exe

editor: $(BUILD)/x64/hulk_editor_x64.exe

$(BUILD)/hulkhost.exe: $(HOST_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS) $(LIBS)
	@copy /Y "$(subst /,\,$(SDL2_DLL))" "$(BUILD)\SDL2.dll" >nul

$(BUILD)/hulk_standalone.exe: $(STND_OBJS)
	$(CC) -o $@ $^ $(STND_LDFLAGS) $(LIBS)
	@copy /Y "$(subst /,\,$(SDL2_DLL))" "$(BUILD)\SDL2.dll" >nul

$(BUILD)/x64/hulk_x64.exe: $(X64_OBJS) $(X64_RES)
	$(X64_CC) -o $@ $^ $(X64_LDFLAGS) $(X64_LIBS)
	@copy /Y "$(subst /,\,$(X64_SDL2))" "$(BUILD)\x64\SDL2.dll" >nul

$(BUILD)/x64/hulk_enhanced_x64.exe: $(ENH_X64_OBJS) $(ENH_RES)
	$(X64_CC) -o $@ $^ $(X64_LDFLAGS) $(ENH_LIBS)
	@copy /Y "$(subst /,\,$(X64_SDL2))" "$(BUILD)\x64\SDL2.dll" >nul

$(BUILD)/x64/hulk_editor_x64.exe: $(ED_X64_OBJS) $(ED_RES)
	$(X64_CC) -o $@ $^ $(X64_LDFLAGS) $(ED_LIBS)
	@copy /Y "$(subst /,\,$(X64_SDL2))" "$(BUILD)\x64\SDL2.dll" >nul

$(X64_RES): src/host/hulk_x64.rc src/host/hulk_x64.manifest
	@if not exist "$(BUILD)\x64\host" mkdir "$(BUILD)\x64\host"
	$(X64_WINDRES) -I src/host -i $< -O coff -o $@

$(ENH_RES): src/host/hulk_enhanced_x64.rc src/host/hulk_x64.manifest src/host/hulk_x64.ico
	@if not exist "$(BUILD)\enh_x64\host" mkdir "$(BUILD)\enh_x64\host"
	$(X64_WINDRES) -I src/host -i $< -O coff -o $@

$(ED_RES): src/editor/hulk_editor_x64.rc src/host/hulk_x64.manifest src/host/hulk_x64.ico
	@if not exist "$(BUILD)\editor_x64\editor" mkdir "$(BUILD)\editor_x64\editor"
	$(X64_WINDRES) -I src/host -i $< -O coff -o $@

$(BUILD)/host/%.o: src/host/%.c
	@if not exist "$(BUILD)\host" mkdir "$(BUILD)\host"
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/reimpl/%.o: src/reimpl/%.c
	@if not exist "$(BUILD)\reimpl" mkdir "$(BUILD)\reimpl"
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/standalone/host/%.o: src/host/%.c
	@if not exist "$(BUILD)\standalone\host" mkdir "$(BUILD)\standalone\host"
	$(CC) $(CFLAGS) -DSH_STANDALONE -c -o $@ $<

$(BUILD)/standalone/reimpl/%.o: src/reimpl/%.c
	@if not exist "$(BUILD)\standalone\reimpl" mkdir "$(BUILD)\standalone\reimpl"
	$(CC) $(CFLAGS) -DSH_STANDALONE -c -o $@ $<

$(BUILD)/x64/host/%.o: src/host/%.c
	@if not exist "$(BUILD)\x64\host" mkdir "$(BUILD)\x64\host"
	$(X64_CC) $(X64_CFLAGS) -c -o $@ $<

$(BUILD)/x64/reimpl/%.o: src/reimpl/%.c
	@if not exist "$(BUILD)\x64\reimpl" mkdir "$(BUILD)\x64\reimpl"
	$(X64_CC) $(X64_CFLAGS) -c -o $@ $<

$(BUILD)/enh_x64/host/%.o: src/host/%.c
	@if not exist "$(BUILD)\enh_x64\host" mkdir "$(BUILD)\enh_x64\host"
	$(X64_CC) $(ENH_CFLAGS) -c -o $@ $<

$(BUILD)/enh_x64/reimpl/%.o: src/reimpl/%.c
	@if not exist "$(BUILD)\enh_x64\reimpl" mkdir "$(BUILD)\enh_x64\reimpl"
	$(X64_CC) $(ENH_CFLAGS) -c -o $@ $<

$(BUILD)/enh_x64/enh/%.o: src/enh/%.c
	@if not exist "$(BUILD)\enh_x64\enh" mkdir "$(BUILD)\enh_x64\enh"
	$(X64_CC) $(ENH_CFLAGS) -c -o $@ $<

$(BUILD)/enh_x64/mission/%.o: src/mission/%.c
	@if not exist "$(BUILD)\enh_x64\mission" mkdir "$(BUILD)\enh_x64\mission"
	$(X64_CC) $(ENH_CFLAGS) -c -o $@ $<

$(BUILD)/editor_x64/editor/%.o: src/editor/%.c
	@if not exist "$(BUILD)\editor_x64\editor" mkdir "$(BUILD)\editor_x64\editor"
	$(X64_CC) $(ED_CFLAGS) -c -o $@ $<

$(BUILD)/editor_x64/enh/%.o: src/enh/%.c
	@if not exist "$(BUILD)\editor_x64\enh" mkdir "$(BUILD)\editor_x64\enh"
	$(X64_CC) $(ED_CFLAGS) -c -o $@ $<

$(BUILD)/editor_x64/mission/%.o: src/mission/%.c
	@if not exist "$(BUILD)\editor_x64\mission" mkdir "$(BUILD)\editor_x64\mission"
	$(X64_CC) $(ED_CFLAGS) -c -o $@ $<

clean:
	@if exist "$(BUILD)" rmdir /s /q "$(BUILD)"

-include $(HOST_OBJS:.o=.d)
-include $(STND_OBJS:.o=.d)
-include $(X64_OBJS:.o=.d)
-include $(ENH_X64_OBJS:.o=.d)
-include $(ED_X64_OBJS:.o=.d)
