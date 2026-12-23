cmake_minimum_required(VERSION 3.24)

project(benefactor-port LANGUAGES C CXX)

# One version for every product surface. The release tag is checked against this
# file (tools/publish_release.py), Android's versionName is derived from it, and
# the pause menu prints it, so a release cannot ship two different numbers.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/version.txt")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/version.txt" BENEFACTOR_VERSION_RAW)
string(STRIP "${BENEFACTOR_VERSION_RAW}" BENEFACTOR_VERSION)
set(BENEFACTOR_TEST_VERSION "" CACHE STRING
    "A version to claim instead, for trying an update (tools/update_check.py)")
if(BENEFACTOR_TEST_VERSION)
    set(BENEFACTOR_VERSION "${BENEFACTOR_TEST_VERSION}")
endif()
if(NOT BENEFACTOR_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "version.txt must hold a MAJOR.MINOR.PATCH version, got '${BENEFACTOR_VERSION}'")
endif()

if(MINGW)
    # GitHub's MinGW environment can inherit MSVC-style linker flags from its
    # toolchain setup. GNU ld treats those as input paths, so remove them at
    # the project boundary while retaining the user's other linker options.
    foreach(linker_flags CMAKE_EXE_LINKER_FLAGS CMAKE_SHARED_LINKER_FLAGS
                          CMAKE_MODULE_LINKER_FLAGS)
        foreach(msvc_flag /OPT:REF /OPT:ICF /INCREMENTAL:NO -OPT:REF -OPT:ICF
                           -INCREMENTAL:NO)
            string(REPLACE "${msvc_flag}" "" ${linker_flags}
                   "${${linker_flags}}")
        endforeach()
    endforeach()
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(BENEFACTOR_WEB)
    # The shared runtime and the SDL/Lucent subprojects are compiled before
    # the product target is declared. Apply the Emscripten pthread feature at
    # this directory boundary so every object linked into the shared-memory
    # module is compiled with atomics and bulk-memory support.
    add_compile_options(-pthread -fwasm-exceptions)
    add_link_options(-fwasm-exceptions)
endif()

set(BENEFACTOR_AMIGAPORT_DEFAULT "${CMAKE_CURRENT_SOURCE_DIR}/../shared/amigaport")
if(DEFINED ENV{BENEFACTOR_AMIGAPORT_DIR} AND NOT "$ENV{BENEFACTOR_AMIGAPORT_DIR}" STREQUAL "")
    set(BENEFACTOR_AMIGAPORT_DEFAULT "$ENV{BENEFACTOR_AMIGAPORT_DIR}")
endif()
set(BENEFACTOR_AMIGAPORT_DIR "${BENEFACTOR_AMIGAPORT_DEFAULT}"
    CACHE PATH "Path to the shared amigaport runtime")
get_filename_component(BENEFACTOR_AMIGAPORT_DIR "${BENEFACTOR_AMIGAPORT_DIR}"
    ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT IS_DIRECTORY "${BENEFACTOR_AMIGAPORT_DIR}")
    message(FATAL_ERROR
        "Benefactor requires shared/amigaport at ${BENEFACTOR_AMIGAPORT_DIR}; "
        "provide -DBENEFACTOR_AMIGAPORT_DIR=<checkout>")
endif()
set(AMIGAPORT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${BENEFACTOR_AMIGAPORT_DIR}" "${CMAKE_BINARY_DIR}/amigaport")

# The game's own addresses come by name from the symbol maps of
# benefactor-decomp: GAMEPLAY_level_start and so on, one header per image.
set(BENEFACTOR_IMAGES "${CMAKE_CURRENT_SOURCE_DIR}/vendor/benefactor-decomp/config/images.toml")
set(BENEFACTOR_SYMBOL_CONSTANTS
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/symbol-constants/cmake/symbol_constants.cmake")
if(NOT EXISTS "${BENEFACTOR_IMAGES}" OR NOT EXISTS "${BENEFACTOR_SYMBOL_CONSTANTS}")
    message(FATAL_ERROR
        "Benefactor requires vendor/benefactor-decomp and vendor/symbol-constants; run "
        "git submodule update --init vendor/benefactor-decomp vendor/symbol-constants")
endif()
include("${BENEFACTOR_SYMBOL_CONSTANTS}")
symbol_constants(benefactor_symbols IMAGES "${BENEFACTOR_IMAGES}" C_PREFIX "{IMAGE}_")

# lucent — the logging, configuration and loopback HTTP control channel this
# product had hand-rolled three times over. Same checkout convention as
# amigaport: a sibling directory, overridable for CI.
set(BENEFACTOR_LUCENT_DEFAULT "${CMAKE_CURRENT_SOURCE_DIR}/../lucent")
if(DEFINED ENV{BENEFACTOR_LUCENT_DIR} AND NOT "$ENV{BENEFACTOR_LUCENT_DIR}" STREQUAL "")
    set(BENEFACTOR_LUCENT_DEFAULT "$ENV{BENEFACTOR_LUCENT_DIR}")
endif()
set(BENEFACTOR_LUCENT_DIR "${BENEFACTOR_LUCENT_DEFAULT}"
    CACHE PATH "Path to the lucent library")
get_filename_component(BENEFACTOR_LUCENT_DIR "${BENEFACTOR_LUCENT_DIR}"
    ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT IS_DIRECTORY "${BENEFACTOR_LUCENT_DIR}")
    message(FATAL_ERROR
        "Benefactor requires lucent at ${BENEFACTOR_LUCENT_DIR}; "
        "provide -DBENEFACTOR_LUCENT_DIR=<checkout>")
endif()
set(LUCENT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUCENT_BUILD_ZIP ON CACHE BOOL "" FORCE)
if(EMSCRIPTEN)
    # Emscripten provides zlib as a port, and the port is built on first use —
    # which is after CMake's FindZLIB probe has already run. Compiling this one
    # line makes the port exist so the probe finds the same zlib the browser
    # build links, instead of a second copy built by hand.
    set(BENEFACTOR_ZLIB_PORT_PROBE "${CMAKE_CURRENT_BINARY_DIR}/emscripten-zlib-port.c")
    file(WRITE "${BENEFACTOR_ZLIB_PORT_PROBE}" "int benefactor_zlib_port_probe(void);\n")
    execute_process(
        COMMAND "${CMAKE_C_COMPILER}" -sUSE_ZLIB=1 -c "${BENEFACTOR_ZLIB_PORT_PROBE}"
                -o "${BENEFACTOR_ZLIB_PORT_PROBE}.o"
        RESULT_VARIABLE BENEFACTOR_ZLIB_PORT_RESULT
        OUTPUT_QUIET ERROR_QUIET)
    if(NOT BENEFACTOR_ZLIB_PORT_RESULT EQUAL 0)
        message(FATAL_ERROR "the Emscripten zlib port could not be prepared")
    endif()
elseif(MINGW)
    set(ZLIB_USE_STATIC_LIBS ON)
endif()
if(MINGW AND LUCENT_BUILD_ZIP)
    find_package(ZLIB REQUIRED)
    include(CheckIncludeFileCXX)
    check_include_file_cxx(zlib.h BENEFACTOR_ZLIB_HEADER_IN_COMPILER_PATH)
    if(BENEFACTOR_ZLIB_HEADER_IN_COMPILER_PATH)
        # FindZLIB re-exports MinGW's implicit system include as -isystem.
        # That moves stdlib.h before libstdc++'s cstdlib and breaks include_next.
        set_property(TARGET ZLIB::ZLIB PROPERTY INTERFACE_INCLUDE_DIRECTORIES "")
    endif()
endif()
add_subdirectory("${BENEFACTOR_LUCENT_DIR}" "${CMAKE_BINARY_DIR}/lucent")

if(ANDROID)
    set(BENEFACTOR_SDL3_PREFIX "" CACHE PATH "Shared Android-port SDL3 prefix")
    if(NOT IS_DIRECTORY "${BENEFACTOR_SDL3_PREFIX}")
        message(FATAL_ERROR "Android requires -DBENEFACTOR_SDL3_PREFIX=<directory>")
    endif()
    set(SDL3_DIR "${BENEFACTOR_SDL3_PREFIX}/lib/cmake/SDL3" CACHE PATH
        "Shared Android-port SDL3 CMake package")
    find_package(SDL3 CONFIG REQUIRED)
    set(BENEFACTOR_SDL_TARGET SDL3::SDL3)
else()
    set(BENEFACTOR_SDL3_DIR "$ENV{BENEFACTOR_SDL3_DIR}" CACHE PATH
        "Optional SDL3 source checkout")
    if(IS_DIRECTORY "${BENEFACTOR_SDL3_DIR}")
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        set(SDL_TESTS OFF CACHE BOOL "" FORCE)
        set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "" FORCE)
        add_subdirectory("${BENEFACTOR_SDL3_DIR}" "${CMAKE_BINARY_DIR}/sdl3" EXCLUDE_FROM_ALL)
        if(TARGET SDL3::SDL3-static)
            set(BENEFACTOR_SDL_TARGET SDL3::SDL3-static)
        elseif(TARGET SDL3::SDL3)
            set(BENEFACTOR_SDL_TARGET SDL3::SDL3)
        else()
            message(FATAL_ERROR "SDL3 checkout did not expose a usable CMake target")
        endif()
    else()
        find_package(SDL3 CONFIG REQUIRED)
        if(TARGET SDL3::SDL3)
            set(BENEFACTOR_SDL_TARGET SDL3::SDL3)
        else()
            message(FATAL_ERROR "SDL3 package did not expose SDL3::SDL3")
        endif()
    endif()
endif()

# setup-ui needs the SDL3 target this build selected, so it is added after
# the SDL3 block above.
# setup-ui — the shared in-app first-run setup screen, on every product including
# the browser one. A local checkout sits beside this repository; CI checks the
# shared tree out inside it, so both are candidates.
set(BENEFACTOR_SETUP_UI_CANDIDATES
    "$ENV{BENEFACTOR_SETUP_UI_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../shared/setup-ui"
    "${CMAKE_CURRENT_SOURCE_DIR}/shared/setup-ui")
set(BENEFACTOR_SETUP_UI_DEFAULT "")
foreach(candidate IN LISTS BENEFACTOR_SETUP_UI_CANDIDATES)
    if(NOT "${candidate}" STREQUAL "" AND IS_DIRECTORY "${candidate}")
        set(BENEFACTOR_SETUP_UI_DEFAULT "${candidate}")
        break()
    endif()
endforeach()
if(ANDROID)
    # The Android dependency prefix ships FreeType for the shared SDL3
    # prefix; hand its paths to RmlUi's dependency probe.
    set(FREETYPE_DIR "${BENEFACTOR_SDL3_PREFIX}/lib/cmake/freetype" CACHE PATH "" FORCE)
    list(APPEND CMAKE_PREFIX_PATH "${BENEFACTOR_SDL3_PREFIX}")
endif()
set(BENEFACTOR_SETUP_UI_DIR "${BENEFACTOR_SETUP_UI_DEFAULT}"
    CACHE PATH "Path to the setup-ui library")
if("${BENEFACTOR_SETUP_UI_DIR}" STREQUAL "")
    # A configure that ran before the checkout existed cached an empty path.
    # Re-resolve it, so checking the tree out is enough to recover.
    set(BENEFACTOR_SETUP_UI_DIR "${BENEFACTOR_SETUP_UI_DEFAULT}"
        CACHE PATH "Path to the setup-ui library" FORCE)
endif()
# An empty path resolves to this source directory, which is a directory, so it
# would pass the check below and add Benefactor to itself as a subdirectory.
# That reports duplicate binary directories and targets instead of the miss.
if("${BENEFACTOR_SETUP_UI_DIR}" STREQUAL "")
    message(FATAL_ERROR
        "Benefactor requires shared/setup-ui; tried "
        "${BENEFACTOR_SETUP_UI_CANDIDATES}. "
        "Run ./run.sh, which checks the pinned shared trees out, or provide "
        "-DBENEFACTOR_SETUP_UI_DIR=<checkout> (and set SETUP_UI_RMLUI_DIR to "
        "an RmlUi checkout).")
endif()
get_filename_component(BENEFACTOR_SETUP_UI_DIR "${BENEFACTOR_SETUP_UI_DIR}"
    ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT IS_DIRECTORY "${BENEFACTOR_SETUP_UI_DIR}")
    message(FATAL_ERROR
        "Benefactor requires shared/setup-ui; tried "
        "${BENEFACTOR_SETUP_UI_CANDIDATES}. "
        "Run ./run.sh, which checks the pinned shared trees out, or provide "
        "-DBENEFACTOR_SETUP_UI_DIR=<checkout> (and set SETUP_UI_RMLUI_DIR to "
        "an RmlUi checkout).")
endif()
set(SETUP_UI_LUCENT_DIR "${BENEFACTOR_LUCENT_DIR}" CACHE PATH "" FORCE)
add_subdirectory("${BENEFACTOR_SETUP_UI_DIR}" "${CMAKE_BINARY_DIR}/setup-ui")


# self-update — the shared updater, for the systems whose installer it has.
if(NOT ANDROID AND NOT BENEFACTOR_WEB)
    set(BENEFACTOR_SELF_UPDATE_CANDIDATES
        "$ENV{BENEFACTOR_SELF_UPDATE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../shared/self-update"
        "${CMAKE_CURRENT_SOURCE_DIR}/shared/self-update")
    if(NOT IS_DIRECTORY "${BENEFACTOR_SELF_UPDATE_DIR}")
        foreach(candidate IN LISTS BENEFACTOR_SELF_UPDATE_CANDIDATES)
            if(NOT "${candidate}" STREQUAL "" AND IS_DIRECTORY "${candidate}")
                set(BENEFACTOR_SELF_UPDATE_DIR "${candidate}")
                break()
            endif()
        endforeach()
    endif()
    if(NOT IS_DIRECTORY "${BENEFACTOR_SELF_UPDATE_DIR}")
        message(FATAL_ERROR
            "Benefactor requires shared/self-update; tried "
            "${BENEFACTOR_SELF_UPDATE_CANDIDATES}. Run ./run.sh, which checks the pinned "
            "shared trees out, or provide -DBENEFACTOR_SELF_UPDATE_DIR=<checkout>.")
    endif()
    add_subdirectory("${BENEFACTOR_SELF_UPDATE_DIR}" "${CMAKE_BINARY_DIR}/self-update")
endif()
# The working key and the spare one. A test signs with a key of its own.
set(BENEFACTOR_UPDATE_KEYS
    "RWS9IahuJdQqEJiAVfZfeBJ288p/2Kl+WLvYAkmyciH7UmO0+1jgGh+k"
    "RWRUMmTkVqeU/RO1kexGEzp9Y6kOMaMnF3NPM4CuSrw4d+wXVCQYAXEk"
    CACHE STRING "Public minisign keys whose signature a new version may carry")
option(BENEFACTOR_RELEASE_BUILD
    "This is a package of the project's releases, which may replace itself" OFF)

# touch-ui — the shared on-screen controls. The Android product is the only one
# that ships them today, so nothing else carries the dependency; a desktop build
# can switch them on to try them (the control channel's /touch plays the finger).
option(BENEFACTOR_TOUCH_CONTROLS "Build the on-screen touch controls" "${ANDROID}")
if(BENEFACTOR_TOUCH_CONTROLS)
    set(BENEFACTOR_TOUCH_UI_CANDIDATES
        "$ENV{BENEFACTOR_TOUCH_UI_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../shared/touch-ui"
        "${CMAKE_CURRENT_SOURCE_DIR}/shared/touch-ui")
    set(BENEFACTOR_TOUCH_UI_DIR "")
    foreach(candidate IN LISTS BENEFACTOR_TOUCH_UI_CANDIDATES)
        if(NOT "${candidate}" STREQUAL "" AND IS_DIRECTORY "${candidate}")
            set(BENEFACTOR_TOUCH_UI_DIR "${candidate}")
            break()
        endif()
    endforeach()
    if(NOT IS_DIRECTORY "${BENEFACTOR_TOUCH_UI_DIR}")
        message(FATAL_ERROR
            "Benefactor requires shared/touch-ui for its touch controls; tried "
            "${BENEFACTOR_TOUCH_UI_CANDIDATES}. Provide -DBENEFACTOR_TOUCH_UI_DIR=<checkout>.")
    endif()
    set(TOUCH_UI_LUCENT_DIR "${BENEFACTOR_LUCENT_DIR}" CACHE PATH "" FORCE)
    add_subdirectory("${BENEFACTOR_TOUCH_UI_DIR}" "${CMAKE_BINARY_DIR}/touch-ui")
endif()

find_package(Threads REQUIRED)

set(BENEFACTOR_SOURCES
    src/main.c
    src/common/log.c
    src/engine/disk_boot.c
    src/engine/gameplay_handoff.c
    src/engine/flip_clock.cpp
    src/engine/frame_pacer.cpp
    src/engine/frame_pacer_sdl.cpp
    src/engine/hw.c
    src/engine/hw_beam.c
    src/engine/hw_audio.c
    src/engine/hw_blitter.c
    src/engine/hw_testrun.c
    src/common/version.c
    src/engine/hw_watchdog.c
    src/engine/overlay_load.c
    src/port/config.c
    src/port/crash_report.c
    src/port/freecam.c
    src/port/frame_accounting.cpp
    src/port/frame_signature.c
    src/port/lockstep.c
    src/port/state_dump.c
    src/port/guest_profile.cpp
    src/port/game_loop.c
    src/common/state_parts.c
    src/port/save_states.cpp
    src/port/cheats.c
    src/port/slot_page.c
    src/port/update_page.c
    src/port/file_writer.cpp
    src/port/user_files.cpp
    src/port/launcher_host.cpp
    src/port/save_import.cpp
    src/port/state_file.cpp
    src/port/state_history.cpp
    src/port/state_image.cpp
    src/port/state_patch.cpp
    src/port/guest_vectors.c
    src/port/level_layout.c
    src/port/guest_trace.c
    src/port/control/control_server.cpp
    src/port/control/input_script.cpp
    src/port/debug/debugger.cpp
    src/port/hud_icons.c
    src/port/input.c
    src/port/level_select_ui.c
    src/port/overrides/audio.c
    src/port/overrides/boot.c
    src/port/overrides/copper.c
    src/port/overrides/gameplay.c
    src/port/overrides/invincible.c
    src/port/overrides/level_complete.c
    src/port/overrides/level_load.c
    src/port/overrides/hw.c
    src/port/overrides/pickup.c
    src/port/overrides/platformer.c
    src/port/overrides/register.c
    src/port/overrides/wait_idioms.c
    src/port/overrides/render.c
    src/port/overrides/player_command.c
    src/port/overrides/rope.c
    src/port/pause_menu.c
    src/port/pause_menu_draw.c
    src/port/profile.c
    src/port/project_paths.c
    src/render/engine_view.c
    src/render/native_effects.c
    src/render/native_renderer.c
    src/render/present_sdl.c
    src/render/scene.c
    src/render/scene_motion.c
    src/render/scene_sdl.c
    src/render/vignette.c
    src/render/window_probe.c
    src/runtime/guest_call_policy.cpp
    src/runtime/guest_runtime.cpp)

if(NOT ANDROID AND NOT BENEFACTOR_WEB)
    list(APPEND BENEFACTOR_SOURCES
        src/platform/desktop_setup.cpp
        src/platform/adf_disks.cpp
        src/platform/disk_forms.cpp
        src/platform/disk_identity.cpp
        src/platform/disk_selection_store.cpp
        src/platform/lha_archive.cpp
        src/platform/raw_disk.cpp
        src/platform/setup_flow.cpp
        src/platform/staged_disks.cpp)
endif()

if(BENEFACTOR_WEB)
    list(REMOVE_ITEM BENEFACTOR_SOURCES src/main.c)
    list(APPEND BENEFACTOR_SOURCES
        src/platform/adf_disks.cpp
        src/platform/disk_forms.cpp
        src/platform/disk_identity.cpp
        src/platform/disk_selection_store.cpp
        src/platform/lha_archive.cpp
        src/platform/raw_disk.cpp
        src/platform/selection_report.cpp
        src/platform/setup_flow.cpp
        src/platform/staged_disks.cpp
        src/platform/web_setup.cpp
        src/platform/web_update.cpp
        src/port/update_check.cpp)
endif()

if(BENEFACTOR_WEB)
    add_executable(benefactor_web ${BENEFACTOR_SOURCES})
    set_target_properties(benefactor_web PROPERTIES OUTPUT_NAME benefactor)
elseif(ANDROID)
    list(APPEND BENEFACTOR_SOURCES
        src/platform/android_setup.cpp
        src/platform/adf_disks.cpp
        src/platform/disk_forms.cpp
        src/platform/disk_identity.cpp
        src/platform/disk_selection_store.cpp
        src/platform/lha_archive.cpp
        src/platform/raw_disk.cpp
        src/platform/selection_report.cpp
        src/platform/setup_flow.cpp
        src/platform/staged_disks.cpp
        src/platform/android_update.cpp
        src/port/update_check.cpp)
    add_library(benefactor-pc SHARED ${BENEFACTOR_SOURCES})
    set_target_properties(benefactor-pc PROPERTIES OUTPUT_NAME main)
else()
    add_executable(benefactor-pc ${BENEFACTOR_SOURCES})
    if(APPLE)
        set_target_properties(benefactor-pc PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_ICON_FILE Benefactor.icns
            # Without an identifier macOS's file panel cancels at once, unseen.
            MACOSX_BUNDLE_GUI_IDENTIFIER io.github.SomeoneIsWorking.benefactor
            MACOSX_BUNDLE_BUNDLE_NAME Benefactor
            MACOSX_BUNDLE_SHORT_VERSION_STRING ${BENEFACTOR_VERSION}
            MACOSX_BUNDLE_BUNDLE_VERSION ${BENEFACTOR_VERSION}
            OUTPUT_NAME Benefactor)
        # A bundle shows the icon named by CFBundleIconFile, and only if the file
        # is actually inside Resources; both halves are needed.
        target_sources(benefactor-pc PRIVATE platforms/macos/Benefactor.icns)
        set_source_files_properties(platforms/macos/Benefactor.icns PROPERTIES
            MACOSX_PACKAGE_LOCATION Resources)
    endif()
    if(WIN32)
        # The icon a Windows build carries is an executable resource, compiled
        # from the .rc the icon tool writes beside the .ico it names — which is
        # why that directory, and only the resource, needs to be on windres'
        # include path.
        enable_language(RC)
        set_source_files_properties(platforms/windows/benefactor.rc PROPERTIES
            INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/platforms/windows)
        target_sources(benefactor-pc PRIVATE platforms/windows/benefactor.rc)
    endif()
endif()

if(BENEFACTOR_WEB)
    set(BENEFACTOR_PRODUCT_TARGET benefactor_web)
else()
    set(BENEFACTOR_PRODUCT_TARGET benefactor-pc)
endif()

target_include_directories(${BENEFACTOR_PRODUCT_TARGET} PRIVATE src)
if(NOT MSVC)
    # The game thread is stopped by an exception that unwinds it out of the C
    # overrides it is parked in (rt_abandon_run).
    target_compile_options(${BENEFACTOR_PRODUCT_TARGET} PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-fexceptions>)
endif()
# On the files that read them alone, so another version compiles nothing else again.
set_source_files_properties(src/common/version.c PROPERTIES
    COMPILE_DEFINITIONS "BENEFACTOR_VERSION=\"${BENEFACTOR_VERSION}\"")
target_link_libraries(${BENEFACTOR_PRODUCT_TARGET} PRIVATE
    amigaport::amigaport
    benefactor_symbols
    lucent::lucent
    ${BENEFACTOR_SDL_TARGET}
    Threads::Threads)
# Every product shows the shared setup screen and accepts a ZIP install archive
# through the same validator, the browser included.
target_link_libraries(${BENEFACTOR_PRODUCT_TARGET} PRIVATE setup_ui::setup_ui lucent::zip)
if(NOT WIN32 AND NOT BENEFACTOR_WEB)
    target_link_libraries(${BENEFACTOR_PRODUCT_TARGET} PRIVATE m)
endif()
if(WIN32)
    target_link_libraries(${BENEFACTOR_PRODUCT_TARGET} PRIVATE ws2_32)
endif()
if(MINGW)
    # The Windows ZIP ships one executable, without a MinGW runtime prefix.
    target_link_options(${BENEFACTOR_PRODUCT_TARGET} PRIVATE -static)
endif()
if(ANDROID)
    target_link_libraries(benefactor-pc PRIVATE android log)
    target_compile_definitions(benefactor-pc PRIVATE BENEFACTOR_ANDROID)
endif()
if(BENEFACTOR_TOUCH_CONTROLS)
    target_sources(benefactor-pc PRIVATE src/port/touch_controls.cpp)
    target_link_libraries(benefactor-pc PRIVATE touch_ui::touch_ui)
    target_compile_definitions(benefactor-pc PRIVATE BENEFACTOR_TOUCH_CONTROLS)
endif()
if(BENEFACTOR_WEB)
    # The setup screen draws real text, and the browser has no system font: the
    # face is embedded in the module's own filesystem.
    set(BENEFACTOR_WEB_FONT
        "${CMAKE_CURRENT_SOURCE_DIR}/platforms/web/fonts/LiberationSans-Regular.ttf")
    if(NOT EXISTS "${BENEFACTOR_WEB_FONT}")
        message(FATAL_ERROR "the browser product needs its setup font at ${BENEFACTOR_WEB_FONT}")
    endif()
    # Embedded, not preloaded: the package stays the two files the browser
    # deployment publishes, with no separate data file to fetch and cache.
    target_link_options(benefactor_web PRIVATE
        "--embed-file=${BENEFACTOR_WEB_FONT}@/setup-font.ttf")
    target_compile_definitions(benefactor_web PRIVATE BENEFACTOR_WEB)
    target_link_options(benefactor_web PRIVATE
        -pthread
        "-sPTHREAD_POOL_SIZE=1"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sNO_EXIT_RUNTIME=1"
        "-lidbfs.js"
        "-sENVIRONMENT=web,worker"
        "-sEXPORTED_FUNCTIONS=['_main','_benefactor_web_pick_begin','_benefactor_web_pick_add','_benefactor_web_pick_end'']"
        "-sEXPORTED_RUNTIME_METHODS=['ccall','FS']")
elseif(NOT MSVC)
    target_compile_options(${BENEFACTOR_PRODUCT_TARGET} PRIVATE -Wall -Wextra)
endif()

if(NOT ANDROID AND NOT BENEFACTOR_WEB)
    list(JOIN BENEFACTOR_UPDATE_KEYS "\", \"" BENEFACTOR_UPDATE_KEY_LIST)
    target_sources(${BENEFACTOR_PRODUCT_TARGET} PRIVATE src/platform/desktop_update.cpp)
    set(BENEFACTOR_UPDATE_DEFINITIONS "BENEFACTOR_UPDATE_KEYS=\"${BENEFACTOR_UPDATE_KEY_LIST}\"")
    if(BENEFACTOR_RELEASE_BUILD)
        list(APPEND BENEFACTOR_UPDATE_DEFINITIONS BENEFACTOR_RELEASE_BUILD)
    endif()
    set_source_files_properties(src/platform/desktop_update.cpp PROPERTIES
        COMPILE_DEFINITIONS "${BENEFACTOR_UPDATE_DEFINITIONS}")
    target_link_libraries(${BENEFACTOR_PRODUCT_TARGET} PRIVATE self_update::self_update)
endif()

if(NOT ANDROID AND NOT BENEFACTOR_WEB)
    include(GNUInstallDirs)
    # The packages install this component alone: the libraries we build with
    # install their headers and archives beside it, which no player needs.
    install(TARGETS benefactor-pc
        BUNDLE DESTINATION . COMPONENT benefactor
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT benefactor)
    install(FILES platforms/freedesktop/io.github.SomeoneIsWorking.benefactor.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
        COMPONENT benefactor)
    install(FILES platforms/icons/benefactor.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME io.github.SomeoneIsWorking.benefactor.svg
        COMPONENT benefactor)
endif()

add_custom_target(benefactor_product DEPENDS ${BENEFACTOR_PRODUCT_TARGET})

enable_testing()
if(NOT ANDROID AND NOT BENEFACTOR_WEB)
    add_executable(benefactor_test_setup_flow
        tests/test_setup_flow.cpp
        src/common/log.c
        src/platform/adf_disks.cpp
        src/platform/disk_forms.cpp
        src/platform/disk_identity.cpp
        src/platform/disk_selection_store.cpp
        src/platform/lha_archive.cpp
        src/platform/raw_disk.cpp
        src/platform/setup_flow.cpp
        src/platform/staged_disks.cpp)
    target_include_directories(benefactor_test_setup_flow PRIVATE src)
    target_link_libraries(benefactor_test_setup_flow PRIVATE setup_ui::setup_ui lucent::zip lucent::lucent ${BENEFACTOR_SDL_TARGET})
    add_test(NAME benefactor_setup_flow
        COMMAND benefactor_test_setup_flow "${CMAKE_CURRENT_BINARY_DIR}/verification/setup-flow")
    add_executable(benefactor_test_disk_identity
        tests/test_disk_identity.cpp
        src/platform/adf_disks.cpp
        src/platform/disk_identity.cpp)
    target_include_directories(benefactor_test_disk_identity PRIVATE src)
    target_link_libraries(benefactor_test_disk_identity PRIVATE lucent::lucent)
    add_test(NAME benefactor_disk_identity
        COMMAND benefactor_test_disk_identity "${CMAKE_CURRENT_BINARY_DIR}/verification/disk-identity")
    add_executable(benefactor_test_disk_forms
        tests/test_disk_forms.cpp
        src/platform/adf_disks.cpp
        src/platform/disk_forms.cpp
        src/platform/disk_identity.cpp
        src/platform/lha_archive.cpp
        src/platform/raw_disk.cpp)
    target_include_directories(benefactor_test_disk_forms PRIVATE src)
    target_link_libraries(benefactor_test_disk_forms PRIVATE lucent::zip lucent::lucent)
    add_test(NAME benefactor_disk_forms
        COMMAND benefactor_test_disk_forms "${CMAKE_CURRENT_BINARY_DIR}/verification/disk-forms")
    # A regression deadlocks rather than failing.
    set_tests_properties(benefactor_setup_flow PROPERTIES TIMEOUT 30)
endif()
find_program(BENEFACTOR_UV_EXECUTABLE uv)
if(BENEFACTOR_UV_EXECUTABLE)
    add_test(
        NAME benefactor_source_policy
        COMMAND "${BENEFACTOR_UV_EXECUTABLE}" run --frozen python -m tools.verify)
    set_tests_properties(benefactor_source_policy PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
