# Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
# Phase 13 changes (export pipeline test source, bench psapi link, ctest timeout): DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
cmake_minimum_required(VERSION 3.24)
project(VIER VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(VIER_BUILD_TESTS "Build unit/integration tests" ON)
option(VIER_BUILD_UI "Build Qt6 GUI (if Qt6 found)" ON)
option(VIER_USE_FFMPEG "Use FFmpeg if found" ON)
option(VIER_SANITIZE "Enable ASan+UBSan (GCC/Clang) or ASan (MSVC)" OFF)
option(VIER_UBSAN "Enable UBSan only (GCC/Clang)" OFF)
option(VIER_TSAN "Enable ThreadSanitizer (GCC/Clang)" OFF)
option(VIER_BUILD_FUZZERS "Build libFuzzer targets (Clang only)" OFF)
option(VIER_PACKAGE_OFFSCREEN_PLUGIN "Bundle the Qt offscreen platform plugin in packages (smoke/test packaging only; release installers ship qwindows only)" OFF)

if(VIER_SANITIZE AND VIER_TSAN)
    message(FATAL_ERROR "VIER_SANITIZE and VIER_TSAN cannot be enabled together")
endif()
if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    add_compile_options(/utf-8)
    if(VIER_SANITIZE)
        add_compile_options(/fsanitize=address)
        add_link_options(/fsanitize=address)
    endif()
    if(VIER_UBSAN OR VIER_TSAN)
        message(WARNING "VIER_UBSAN/VIER_TSAN are not supported by MSVC; use the Linux CI jobs")
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    if(VIER_SANITIZE)
        add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
    if(VIER_UBSAN)
        add_compile_options(-fsanitize=undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        add_link_options(-fsanitize=undefined)
    endif()
    if(VIER_TSAN)
        add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
        add_link_options(-fsanitize=thread)
    endif()
endif()

# Warnings as errors on our own targets (toggled per-target below).
function(vier_target_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

if(WIN32)
    enable_language(RC)
endif()

find_package(Threads REQUIRED)

# ---------------------------------------------------------------- OpenGL (optional)
option(VIER_GPU_COMPOSITOR "Build the OpenGL 4.5 GPU compositor when a GL context can be created" ON)
set(VIER_HAS_GL OFF)
set(VIER_HAS_EGL OFF)
if(VIER_GPU_COMPOSITOR)
    find_package(OpenGL QUIET)
    if(WIN32 AND OpenGL_FOUND)
        set(VIER_HAS_GL ON)
    elseif(UNIX AND OpenGL_FOUND)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(EGL QUIET egl)
        endif()
        if(NOT EGL_FOUND)
            find_path(EGL_INCLUDE_DIR EGL/egl.h)
            find_library(EGL_LIBRARY egl)
            if(EGL_INCLUDE_DIR AND EGL_LIBRARY)
                set(EGL_FOUND TRUE)
                set(EGL_INCLUDE_DIRS ${EGL_INCLUDE_DIR})
                set(EGL_LIBRARIES ${EGL_LIBRARY})
            endif()
        endif()
        if(EGL_FOUND)
            set(VIER_HAS_GL ON)
            set(VIER_HAS_EGL ON)
        endif()
    endif()
endif()
if(VIER_HAS_GL)
    if(WIN32)
        message(STATUS "VIER: OpenGL found -> GPU compositor enabled (offscreen WGL)")
    else()
        message(STATUS "VIER: OpenGL+EGL found -> GPU compositor enabled (offscreen EGL)")
    endif()
else()
    message(STATUS "VIER: OpenGL context support not found -> CPU compositor only")
endif()

# ---------------------------------------------------------------- core
add_library(vier_core
    core/src/time.cpp
    core/src/json.cpp
    core/src/logger.cpp
    core/src/project.cpp
    core/src/timeline.cpp
    core/src/subtitles.cpp
    core/src/serialization.cpp
)
add_library(vier::core ALIAS vier_core)
target_include_directories(vier_core PUBLIC core/include)
target_link_libraries(vier_core PUBLIC Threads::Threads)
vier_target_warnings(vier_core)

# ---------------------------------------------------------------- media
add_library(vier_media
    media/src/media.cpp
    media/src/wav.cpp
    media/src/frame_cache.cpp
    media/src/playback.cpp
    media/src/auto_decoder.cpp
    media/src/prefetch.cpp
)
add_library(vier::media ALIAS vier_media)
target_include_directories(vier_media PUBLIC media/include)
target_link_libraries(vier_media PUBLIC vier_core)
vier_target_warnings(vier_media)

# ---------------------------------------------------------------- render
add_library(vier_render
    render/src/compositor.cpp
    render/src/effects.cpp
    render/src/color.cpp
    render/src/scopes.cpp
    render/src/text.cpp
    render/src/text_freetype.cpp
    render/src/lut.cpp
    render/src/gpu_compositor.cpp
)
add_library(vier::render ALIAS vier_render)
target_include_directories(vier_render PUBLIC render/include)
target_link_libraries(vier_render PUBLIC vier_core vier_media)
if(VIER_HAS_GL)
    target_compile_definitions(vier_render PUBLIC VIER_HAS_GL=1)
    if(WIN32)
        target_sources(vier_render PRIVATE render/src/gl_context_win32.cpp)
        target_link_libraries(vier_render PRIVATE OpenGL::GL)
    else()
        target_sources(vier_render PRIVATE render/src/gl_context_egl.cpp)
        target_compile_definitions(vier_render PUBLIC VIER_HAS_EGL=1)
        target_include_directories(vier_render PRIVATE ${EGL_INCLUDE_DIRS})
        target_link_libraries(vier_render PRIVATE OpenGL::GL ${EGL_LIBRARIES} ${CMAKE_DL_LIBS})
    endif()
endif()
vier_target_warnings(vier_render)

# ---------------------------------------------------------------- shaped text (optional)
find_package(Freetype QUIET)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(HARFBUZZ QUIET harfbuzz)
endif()
if(NOT HARFBUZZ_FOUND)
    find_path(HARFBUZZ_INCLUDE_DIR hb.h PATH_SUFFIXES harfbuzz)
    find_library(HARFBUZZ_LIBRARY harfbuzz)
    if(HARFBUZZ_INCLUDE_DIR AND HARFBUZZ_LIBRARY)
        set(HARFBUZZ_FOUND TRUE)
        set(HARFBUZZ_INCLUDE_DIRS ${HARFBUZZ_INCLUDE_DIR})
        set(HARFBUZZ_LIBRARIES ${HARFBUZZ_LIBRARY})
    endif()
endif()
if(Freetype_FOUND AND HARFBUZZ_FOUND)
    message(STATUS "VIER: FreeType+HarfBuzz found -> shaped text enabled")
    target_compile_definitions(vier_render PRIVATE VIER_HAS_FREETYPE=1 VIER_HAS_HARFBUZZ=1)
    target_include_directories(vier_render PRIVATE ${HARFBUZZ_INCLUDE_DIRS})
    target_link_libraries(vier_render PRIVATE Freetype::Freetype ${HARFBUZZ_LIBRARIES})
else()
    message(STATUS "VIER: FreeType/HarfBuzz not both found -> bitmap text fallback")
endif()

# ---------------------------------------------------------------- audio
add_library(vier_audio
    audio/src/mixer.cpp
    audio/src/effects.cpp
    audio/src/clock.cpp
    audio/src/recorder.cpp
)
add_library(vier::audio ALIAS vier_audio)
target_include_directories(vier_audio PUBLIC audio/include)
target_link_libraries(vier_audio PUBLIC vier_core vier_media)
vier_target_warnings(vier_audio)

# ---------------------------------------------------------------- export
add_library(vier_export
    export/src/exporter.cpp
    export/src/avi_writer.cpp
    export/src/presets.cpp
    export/src/render_backend.cpp
    export/src/hardware_encoders.cpp
)
add_library(vier::export ALIAS vier_export)
target_include_directories(vier_export PUBLIC export/include)
target_link_libraries(vier_export PUBLIC vier_core vier_media vier_render vier_audio)
vier_target_warnings(vier_export)

# ---------------------------------------------------------------- FFmpeg (optional, auto-detected)
set(VIER_HAS_FFMPEG OFF)
if(VIER_USE_FFMPEG)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(AVFORMAT libavformat)
        pkg_check_modules(AVCODEC libavcodec)
        pkg_check_modules(AVUTIL libavutil)
        pkg_check_modules(SWSCALE libswscale)
        pkg_check_modules(SWRESAMPLE libswresample)
    endif()
    if(NOT AVFORMAT_FOUND)
        # Fallback: plain library/header search (vcpkg provides pkgconfig too).
        find_path(AVFORMAT_INCLUDE_DIR libavformat/avformat.h)
        find_library(AVFORMAT_LIBRARY avformat)
        find_library(AVCODEC_LIBRARY avcodec)
        find_library(AVUTIL_LIBRARY avutil)
        find_library(SWSCALE_LIBRARY swscale)
        find_library(SWRESAMPLE_LIBRARY swresample)
        if(AVFORMAT_INCLUDE_DIR AND AVFORMAT_LIBRARY AND AVCODEC_LIBRARY AND AVUTIL_LIBRARY AND SWSCALE_LIBRARY)
            set(AVFORMAT_FOUND TRUE)
            set(AVFORMAT_INCLUDE_DIRS ${AVFORMAT_INCLUDE_DIR})
            set(AVFORMAT_LIBRARIES ${AVFORMAT_LIBRARY} ${AVCODEC_LIBRARY} ${AVUTIL_LIBRARY} ${SWSCALE_LIBRARY})
            if(SWRESAMPLE_LIBRARY)
                list(APPEND AVFORMAT_LIBRARIES ${SWRESAMPLE_LIBRARY})
            endif()
        endif()
    endif()
    if(AVFORMAT_FOUND AND AVCODEC_FOUND AND AVUTIL_FOUND AND SWSCALE_FOUND)
        set(VIER_HAS_FFMPEG ON)
        message(STATUS "VIER: FFmpeg found -> hardware/software decode+encode enabled")
        target_sources(vier_media PRIVATE media/src/ffmpeg_decoder.cpp)
        target_sources(vier_export PRIVATE export/src/ffmpeg_encoder.cpp)
        target_compile_definitions(vier_media PUBLIC VIER_HAS_FFMPEG=1)
        target_compile_definitions(vier_export PUBLIC VIER_HAS_FFMPEG=1)
        if(AVFORMAT_INCLUDE_DIRS)
            target_include_directories(vier_media PRIVATE ${AVFORMAT_INCLUDE_DIRS} ${AVCODEC_INCLUDE_DIRS} ${AVUTIL_INCLUDE_DIRS} ${SWSCALE_INCLUDE_DIRS} ${SWRESAMPLE_INCLUDE_DIRS})
            target_include_directories(vier_export PRIVATE ${AVFORMAT_INCLUDE_DIRS} ${AVCODEC_INCLUDE_DIRS} ${AVUTIL_INCLUDE_DIRS} ${SWSCALE_INCLUDE_DIRS} ${SWRESAMPLE_INCLUDE_DIRS})
        endif()
        target_link_libraries(vier_media PRIVATE avformat avcodec avutil swscale swresample)
        target_link_libraries(vier_export PRIVATE avformat avcodec avutil swscale swresample)
    else()
        message(STATUS "VIER: FFmpeg not found -> software WAV/PPM/AVI fallback pipeline")
    endif()
endif()

# ---------------------------------------------------------------- Qt UI (optional, auto-detected)
set(VIER_HAS_QT OFF)
if(VIER_BUILD_UI)
    find_package(Qt6 COMPONENTS Widgets OpenGLWidgets Multimedia QUIET)
    if(Qt6_FOUND)
        set(VIER_HAS_QT ON)
        message(STATUS "VIER: Qt6 found -> GUI enabled")
        set(CMAKE_AUTOMOC ON)
        find_package(OpenGL QUIET)
        add_library(vier_ui
            ui/include/vier/ui/main_window.hpp
            ui/include/vier/ui/timeline_widget.hpp
            ui/include/vier/ui/preview_widget.hpp
            ui/include/vier/ui/panels.hpp
            ui/include/vier/ui/dialogs.hpp
            ui/include/vier/ui/preview_worker.hpp
            ui/src/main_window.cpp
            ui/src/timeline_widget.cpp
            ui/src/preview_widget.cpp
            ui/src/panels.cpp
            ui/src/dialogs.cpp
            ui/src/preview_worker.cpp
        )
        add_library(vier::ui ALIAS vier_ui)
        target_include_directories(vier_ui PUBLIC ui/include)
        target_link_libraries(vier_ui PUBLIC vier_core vier_media vier_render vier_audio vier_export
            Qt6::Widgets Qt6::OpenGLWidgets Qt6::Multimedia)
        if(OpenGL_FOUND)
            target_link_libraries(vier_ui PRIVATE OpenGL::GL)
        endif()
        vier_target_warnings(vier_ui)
        add_executable(vier_gui ui/src/main_gui.cpp)
        target_link_libraries(vier_gui PRIVATE vier_ui vier_core)
        if(WIN32)
            configure_file(packaging/vier.rc.in ${CMAKE_BINARY_DIR}/vier.rc @ONLY)
            target_sources(vier_gui PRIVATE ${CMAKE_BINARY_DIR}/vier.rc)
        endif()
        vier_target_warnings(vier_gui)
    else()
        message(STATUS "VIER: Qt6 not found -> headless CLI only (vier)")
    endif()
endif()

# ---------------------------------------------------------------- CLI app
add_executable(vier app/main_cli.cpp)
target_link_libraries(vier PRIVATE vier_core vier_media vier_render vier_audio vier_export)
vier_target_warnings(vier)

# ---------------------------------------------------------------- benchmark
option(VIER_BUILD_BENCH "Build the vier_bench benchmark executable" ON)
if(VIER_BUILD_BENCH)
    add_executable(vier_bench bench/main.cpp)
    target_link_libraries(vier_bench PRIVATE vier_core vier_media vier_render vier_audio vier_export)
    if(WIN32)
        target_link_libraries(vier_bench PRIVATE psapi)
    endif()
    vier_target_warnings(vier_bench)
endif()

# ---------------------------------------------------------------- fuzzers
if(VIER_BUILD_FUZZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        add_executable(vier_fuzz_project fuzz/fuzz_project_loader.cpp)
        target_link_libraries(vier_fuzz_project PRIVATE vier_core vier_media)
        target_compile_options(vier_fuzz_project PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
        target_link_options(vier_fuzz_project PRIVATE -fsanitize=fuzzer,address,undefined)
    else()
        message(WARNING "VIER_BUILD_FUZZERS needs Clang (libFuzzer); use clang-cl or clang++")
    endif()
endif()

# ---------------------------------------------------------------- tests
if(VIER_BUILD_TESTS)
    enable_testing()
    add_executable(vier_tests
        tests/test_main.cpp
        tests/test_core.cpp
        tests/test_timeline.cpp
        tests/test_serialization.cpp
        tests/test_media.cpp
        tests/test_render.cpp
        tests/test_audio.cpp
        tests/test_export.cpp
        tests/test_export_pipeline.cpp
        tests/test_integration.cpp
        tests/test_stress.cpp
        tests/test_fuzz.cpp
    )
    target_link_libraries(vier_tests PRIVATE vier_core vier_media vier_render vier_audio vier_export)
    target_include_directories(vier_tests PRIVATE tests)
    vier_target_warnings(vier_tests)
    add_test(NAME vier_all COMMAND vier_tests)
    set_tests_properties(vier_all PROPERTIES TIMEOUT 600)

    # Qt widget tests (only when Qt Test is available).
    if(VIER_HAS_QT)
        find_package(Qt6 COMPONENTS Test QUIET)
        if(Qt6Test_FOUND)
            add_executable(vier_gui_tests tests/test_gui.cpp)
            target_link_libraries(vier_gui_tests PRIVATE vier_ui Qt6::Test Qt6::Widgets)
            vier_target_warnings(vier_gui_tests)
            add_test(NAME vier_gui COMMAND vier_gui_tests -o -,txt)
            set_tests_properties(vier_gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)
        endif()
    endif()
endif()

include(GNUInstallDirs)
install(TARGETS vier RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(VIER_HAS_QT)
    install(TARGETS vier_gui RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
install(FILES README.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/vier OPTIONAL)
install(FILES assets/vier-icon.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons OPTIONAL)

# Windows: deploy Qt plugins/runtime next to vier_gui.exe in the install tree.
# Release packages ship only windeployqt's default desktop (qwindows) platform
# plugin. Packaging runs that need the offscreen platform (smoke-test
# packages, headless CI install tests) opt in with VIER_PACKAGE_OFFSCREEN_PLUGIN.
if(WIN32 AND VIER_HAS_QT)
    get_filename_component(VIER_QT_BIN_DIR "${Qt6Core_DIR}/../../../bin" ABSOLUTE)
    if(VIER_PACKAGE_OFFSCREEN_PLUGIN)
        set(VIER_QT_DEPLOY_PLUGIN_ARGS "--include-plugins qoffscreen")
    else()
        set(VIER_QT_DEPLOY_PLUGIN_ARGS "")
    endif()
    install(CODE "
        find_program(WINDEPLOYQT_EXECUTABLE NAMES windeployqt windeployqt6 windeployqt-qt6 HINTS \"${VIER_QT_BIN_DIR}\")
        if(WINDEPLOYQT_EXECUTABLE)
            execute_process(COMMAND \"\${WINDEPLOYQT_EXECUTABLE}\" --no-translations ${VIER_QT_DEPLOY_PLUGIN_ARGS} \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/vier_gui.exe\" COMMAND_ERROR_IS_FATAL ANY)
            message(STATUS \"VIER: windeployqt deployed Qt runtime into the install tree\")
        else()
            message(WARNING \"VIER: windeployqt not found in ${VIER_QT_BIN_DIR}; package will need Qt runtime DLLs on the target\")
        endif()
    ")
endif()

# Windows: bundle non-system runtime DLLs (FFmpeg, HarfBuzz/FreeType, MinGW
# runtime) next to the executables using MSYS2 `ldd` when it is available.
if(WIN32)
    install(CODE "
        find_program(LDD_EXECUTABLE NAMES ldd HINTS \"C:/msys64/usr/bin\")
        if(LDD_EXECUTABLE)
            foreach(exe vier_gui vier)
                set(exe_path \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/\${exe}.exe\")
                if(EXISTS \"\${exe_path}\")
                    execute_process(COMMAND \"\${CMAKE_COMMAND}\"
                        \"-DVIER_EXE=\${exe_path}\"
                        \"-DVIER_DEST=\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\"
                        -P \"${CMAKE_SOURCE_DIR}/scripts/deploy-runtime.cmake\")
                endif()
            endforeach()
        else()
            message(STATUS \"VIER: ldd not found; relying on vcpkg/compiler runtime deployment\")
        endif()
    ")
endif()

# ---------------------------------------------------------------- packaging
set(CPACK_PACKAGE_NAME "VIER")
set(CPACK_PACKAGE_VENDOR "VIER contributors")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "VIER non-linear video editor")
set(CPACK_PACKAGE_FILE_NAME "vier-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
if(WIN32)
    list(APPEND CPACK_GENERATOR "ZIP")
    find_program(NSIS_EXECUTABLE makensis)
    if(NSIS_EXECUTABLE)
        list(APPEND CPACK_GENERATOR "NSIS")
        set(CPACK_NSIS_DISPLAY_NAME "VIER")
        set(CPACK_NSIS_PACKAGE_NAME "VIER")
        set(CPACK_NSIS_MUI_ICON "${CMAKE_SOURCE_DIR}/assets/vier.ico")
        set(CPACK_NSIS_MUI_UNIICON "${CMAKE_SOURCE_DIR}/assets/vier.ico")
        set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\vier_gui.exe")
        set(CPACK_NSIS_EXECUTABLES_DIRECTORY "bin")
        set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
        set(CPACK_NSIS_MODIFY_PATH OFF)
        set(CPACK_PACKAGE_EXECUTABLES "vier_gui" "VIER")
        set(CPACK_CREATE_DESKTOP_LINKS "vier_gui")
    endif()
else()
    list(APPEND CPACK_GENERATOR "TGZ")
endif()
set(CPACK_SOURCE_IGNORE_FILES "/build/;/\\\\.git/;/CMakeFiles/")
include(CPack)
