cmake_minimum_required(VERSION 3.20)
project(space_hulk_recomp C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

add_library(sh_formats STATIC
    src/formats/sh_huff.c
    src/formats/sh_mis.c
    src/formats/sh_gfx_formats.c
    src/formats/sh_audio_formats.c
)
target_include_directories(sh_formats PUBLIC src)

add_library(sh_platform STATIC
    src/platform/fs_hulkdata.c
    src/platform/config_ini.c
    src/platform/input_sdl.c
    src/platform/video_sdl_gl.c
    src/platform/audio_sdl.c
)
target_include_directories(sh_platform PUBLIC src)
target_link_libraries(sh_platform PUBLIC sh_formats SDL2::SDL2 OpenGL::GL)

add_library(sh_engine_core STATIC
    src/engine/mission_loader.c
    src/engine/weapons_combat.c
    src/engine/ai_stealers.c
    src/engine/sim_loop.c
    src/engine/campaign.c
)
target_include_directories(sh_engine_core PUBLIC src)
target_link_libraries(sh_engine_core PUBLIC sh_formats)

add_library(sh_engine_ui STATIC
    src/engine/renderer_sw.c
    src/engine/frontend.c
)
target_include_directories(sh_engine_ui PUBLIC src)
target_link_libraries(sh_engine_ui PUBLIC sh_engine_core sh_platform)

add_executable(space_hulk src/main.c src/platform/space_hulk.rc)
target_include_directories(space_hulk PRIVATE src/platform)
target_link_libraries(space_hulk PRIVATE SDL2::SDL2main sh_engine_ui)
if(MSVC)
    target_link_options(space_hulk PRIVATE /MANIFEST:NO /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA)
elseif(MINGW)
    target_link_options(space_hulk PRIVATE -static-libgcc -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va)
endif()
if(WIN32)
    add_custom_command(TARGET space_hulk POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:space_hulk>
    )
endif()

add_executable(test_formats tests/test_formats.c)
target_link_libraries(test_formats PRIVATE sh_formats)

add_executable(test_sim_determinism tests/test_sim_determinism.c src/platform/fs_hulkdata.c)
target_link_libraries(test_sim_determinism PRIVATE sh_engine_core)
