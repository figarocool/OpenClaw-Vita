cmake_minimum_required(VERSION 3.2)

# Build options
option(Android "Android" OFF)

option(Emscripten "Build as WASM" OFF)
option(VITA "Build for PS Vita" OFF)
option(Extern_Config "Do not embed config file" ON)
set(EMSCRIPTEN_PATH "CHANGE ME PLEASE!!!/emsdk")

project(OpenClaw)

#if(NOT CMAKE_BUILD_TYPE)
#  set(CMAKE_BUILD_TYPE Release)
#endif()

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -g")

# CMake compiled directories with dependencies
add_subdirectory(Box2D)
add_subdirectory(libwap)
add_subdirectory(./ThirdParty/Tinyxml)
if (MSVC)
    add_subdirectory(MidiProc)
endif (MSVC)

#if(Android)
#    add_subdirectory(./ThirdParty/SDL2-2.0.5)
#    include_directories(./ThirdParty/SDL2-2.0.5/include/)
#    link_directories(./ThirdParty/SDL2-2.0.5/libs/armeabi/)
#    add_subdirectory(./ThirdParty/SDL2_gfx-1.0.1)
#endif(Android)

# Directories with headers
if (VITA OR MINGW)
    # Le librerie SDL installate prima di quelle vecchie in ThirdParty
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -idirafter ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty")
    include_directories(./Box2D/)
    include_directories(./libwap/)
    include_directories(./ThirdParty/Tinyxml/)
else()
    include_directories(./Box2D/)
    include_directories(./libwap/)
    include_directories(./ThirdParty/)
    include_directories(./ThirdParty/Tinyxml/)
endif()
if (Emscripten)
    include_directories("${EMSCRIPTEN_PATH}/upstream/emscripten/system/include/emscripten/")
endif (Emscripten)

# Directories with libs
link_directories(./libwap)
link_directories(./Box2D)
if (MSVC)
    link_directories(./ThirdParty/SDL2/lib/x86)
    link_directories(./Build_Release)
endif (MSVC)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ../Build_Release)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ../android/libs/armeabi-v7a)

# Cmake target definitions
if(Android)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DANDROID")
    add_library(openclaw SHARED "")
else (Android)
    add_executable(openclaw "")
endif(Android)

add_subdirectory(OpenClaw)

# ASSETS.ZIP is built from Build_Release/ASSETS, not committed
#
# The archive is a pure derived artifact -- a zip of Build_Release/ASSETS,
# which is itself tracked -- so committing it stored the same content twice.
# It was also tracked while listed in .gitignore, which does nothing for a file
# already in the index, and being a compressed blob it could not be delta'd:
# 116 revisions of it cost 26.1 MB of history for content the repository
# already had. Worse, regenerating it changed every byte while changing no
# content, because each of the 216 entries carries its own timestamp.
#
# Nothing used to build it. CMake only ever referenced it, and then only for
# the Emscripten target's --preload-file; the sole thing that created it was
# build_and_run.sh, which does not work (it calls bare `cmake ..` without
# -DCMAKE_POLICY_VERSION_MINIMUM=3.5). So it had to be committed for a clone to
# run at all. This target is what makes untracking it safe.
#
# -X drops uid/gid and extra timestamp fields and -FS syncs against the
# directory rather than rewriting from scratch, so an unchanged ASSETS gives a
# byte-identical archive instead of a fresh 477 KB of churn.
set(ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Build_Release/ASSETS")
set(ASSETS_ZIP "${CMAKE_CURRENT_SOURCE_DIR}/Build_Release/ASSETS.ZIP")

find_program(ZIP_EXECUTABLE zip)
if (NOT ZIP_EXECUTABLE)
    if (EXISTS "${ASSETS_ZIP}")
        message(WARNING
            "`zip` not found, so ASSETS.ZIP cannot be rebuilt. An existing one is "
            "present and will be used as it is -- but it will NOT pick up any "
            "change made under Build_Release/ASSETS.")
    else()
        message(FATAL_ERROR
            "`zip` not found and Build_Release/ASSETS.ZIP does not exist. The game "
            "loads it at runtime (config.xml <CustomArchive>), so it must be built. "
            "Install zip (Gentoo: app-arch/zip) and re-run cmake.")
    endif()
else()
    # CONFIGURE_DEPENDS re-globs at build time, so a newly added asset is picked
    # up without re-running cmake. It needs 3.12; this project declares 3.2, so
    # fall back to a configure-time glob on older CMake.
    if (CMAKE_VERSION VERSION_GREATER_EQUAL 3.12)
        file(GLOB_RECURSE ASSETS_FILES CONFIGURE_DEPENDS "${ASSETS_DIR}/*")
    else()
        file(GLOB_RECURSE ASSETS_FILES "${ASSETS_DIR}/*")
    endif()

    add_custom_command(
        OUTPUT "${ASSETS_ZIP}"
        COMMAND "${ZIP_EXECUTABLE}" -q -r -X -FS "${ASSETS_ZIP}" .
        WORKING_DIRECTORY "${ASSETS_DIR}"
        DEPENDS ${ASSETS_FILES}
        COMMENT "Packing Build_Release/ASSETS -> ASSETS.ZIP"
        VERBATIM)

    add_custom_target(assets_zip DEPENDS "${ASSETS_ZIP}")
    # The Emscripten link line preloads the archive, so it has to exist before
    # openclaw is linked, not merely before it is run.
    add_dependencies(openclaw assets_zip)
endif()

# Linker settings
list(APPEND TARGET_LIBS
    libwap
    tinyxml
    Box2D
)
if (Emscripten)
    if (Extern_Config)
        set(CONFIG_PRELOAD_FILE "")
    else (Extern_Config)
        set(CONFIG_PRELOAD_FILE "--preload-file ../Build_Release/config.template.xml@config.xml")
    endif (Extern_Config)
    set_target_properties(openclaw PROPERTIES LINK_FLAGS "-s FETCH -s WASM=1 -s BINARYEN_METHOD='native-wasm' -s EXPORTED_FUNCTIONS='[_main]' -s USE_SDL=2 -s USE_SDL_IMAGE=2 -s SDL2_IMAGE_FORMATS='[\"pcx\",\"png\",\"tga\"]' -s USE_SDL_TTF=2 -s USE_SDL_GFX=2 -s ASYNCIFY=1 -s TOTAL_MEMORY=268435456 ${CONFIG_PRELOAD_FILE} --preload-file ../Build_Release/CLAW.REZ@CLAW.REZ --preload-file ../Build_Release/ASSETS.ZIP@ASSETS.ZIP --preload-file ../Build_Release/console02.tga@console02.tga --preload-file ../Build_Release/clacon.ttf@clacon.ttf")
else (Emscripten)
    list(APPEND TARGET_LIBS
            SDL2
            SDL2_mixer
            SDL2_ttf
            SDL2_image
            SDL2_gfx
            )
    if (MINGW)
        # SDL2main davanti a SDL2, e niente finestra nera dietro al gioco
        list(INSERT TARGET_LIBS 0 mingw32 SDL2main)
        list(APPEND TARGET_LIBS SDL2 -mwindows -static-libgcc -static-libstdc++ -Wl,-Bstatic winpthread -Wl,-Bdynamic)
    endif (MINGW)
    if (MSVC)
        list(APPEND TARGET_LIBS
                Rpcrt4
                )
    elseif (NOT MINGW)
        # TODO: Is it really important???
        list(APPEND TARGET_LIBS
                stdc++
                m
                )
    endif (MSVC)
    if (Android)
        list(APPEND TARGET_LIBS
                GLESv2
                GLESv1_CM
                dl
                log
                android
                )
    endif (Android)
    if (VITA)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DVITA -Wno-psabi")

        # La musica chiede memoria migliaia di volte quando legge un brano, e il gioco si metteva in coda.
        # Qui si fa una copia della FluidSynth che usa la memoria a parte di VitaMusic.cpp
        find_library(FLUIDSYNTH_ORIGINAL fluidsynth)
        set(FLUIDSYNTH_CLAW ${CMAKE_CURRENT_BINARY_DIR}/libfluidsynth_claw.a)
        execute_process(COMMAND ${CMAKE_OBJCOPY}
                --redefine-sym malloc=VitaMusicMalloc --redefine-sym calloc=VitaMusicCalloc
                --redefine-sym realloc=VitaMusicRealloc --redefine-sym free=VitaMusicFree
                ${FLUIDSYNTH_ORIGINAL} ${FLUIDSYNTH_CLAW} RESULT_VARIABLE FLUIDSYNTH_RESULT)
        if (NOT FLUIDSYNTH_RESULT EQUAL 0)
            message(FATAL_ERROR "FluidSynth: copia non riuscita da ${FLUIDSYNTH_ORIGINAL}")
        endif ()
        set(TARGET_LIBS
                libwap
                tinyxml
                Box2D
                ${FLUIDSYNTH_CLAW}
                SDL2_mixer
                SDL2_ttf
                SDL2_image
                SDL2_gfx
                SDL2
                vitaGL
                vitashark
                mathneon
                vorbisfile
                vorbis
                ogg
                opusfile
                opus
                modplug
                xmp
                mpg123
                FLAC
                freetype
                harfbuzz
                webpmux
                webpdemux
                webp
                jpeg
                png
                bz2
                z
                m
                pthread
                SceAudioIn_stub
                SceMotion_stub
                SceHid_stub
                SceGxm_stub
                SceDisplay_stub
                SceCtrl_stub
                SceTouch_stub
                SceAudio_stub
                SceSysmodule_stub
                SceAppMgr_stub
                SceAppUtil_stub
                SceNet_stub
                SceNetCtl_stub
                ScePower_stub
                SceCommonDialog_stub
                SceShaccCg_stub
                SceShaccCgExt
                taihen_stub
                SceKernelDmacMgr_stub
                )
    endif (VITA)
endif (Emscripten)

target_link_libraries(openclaw ${TARGET_LIBS})

if (VITA)
    set_target_properties(openclaw PROPERTIES OUTPUT_NAME "openclaw_bin")
    include("${VITASDK}/share/vita.cmake" REQUIRED)
    vita_create_self(openclaw.self "../Build_Release/openclaw_bin")
    add_dependencies(openclaw_bin-velf openclaw)
    # Chiede alla console la modalita' con piu' memoria per i giochi (365 MB invece di 256)
    set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")
    vita_create_vpk(openclaw.vpk "OPENCLAW1" openclaw.self
        VERSION "01.00"
        NAME "OpenClaw"
        FILE LICENSE.txt LICENSE.txt
        FILE sce_sys/icon0.png sce_sys/icon0.png
        FILE sce_sys/livearea/contents/bg0.png sce_sys/livearea/contents/bg0.png
        FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
        FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
    )
endif (VITA)
