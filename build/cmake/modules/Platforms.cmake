# Platforms.cmake - platform detection + directory-scope compile definitions.

if(WIN32)
    kfx_status("PLATFORM" "Windows / MinGW-w64 (i686)")
elseif(IOS)
    kfx_status("PLATFORM" "iOS / iPadOS (${CMAKE_OSX_SYSROOT}, ${CMAKE_OSX_ARCHITECTURES})")
elseif(APPLE)
    kfx_status("PLATFORM" "macOS (${CMAKE_SYSTEM_PROCESSOR})")
elseif(UNIX)
    kfx_status("PLATFORM" "Linux (x86_64)")
else()
    message(FATAL_ERROR "Unsupported platform (only Windows/MinGW, Linux, macOS and iOS are supported)")
endif()

add_compile_definitions("DEBUG=$<IF:$<CONFIG:Debug>,1,0>")

# Mobile targets (iOS/iPadOS now, Android later) build every dependency from
# source as static libraries and leave out what they cannot use or do not need
# yet. The options below default to OFF there and ON everywhere else.
if(IOS OR ANDROID)
    set(KFX_MOBILE ON)
else()
    set(KFX_MOBILE OFF)
endif()
if(KFX_MOBILE)
    set(_kfx_desktop_default OFF)
else()
    set(_kfx_desktop_default ON)
endif()
# FFmpeg is on everywhere: mobile builds use a minimal source build of it.
option(KFX_WITH_FFMPEG      "Movie playback (FFmpeg); without it movies are skipped" ON)
option(KFX_WITH_CURL        "Online matchmaking (libcurl); LAN/direct IP play works without it" ${_kfx_desktop_default})
option(KFX_WITH_PORTFORWARD "Automatic port forwarding (miniupnpc, libnatpmp)" ${_kfx_desktop_default})
option(KFX_WITH_OPENGL      "Desktop OpenGL renderer; without it RENDERER=OPENGL falls back to software" ${_kfx_desktop_default})
# Desktop builds always find and link these libraries; switching a feature off
# is only wired up for the mobile builds (DependenciesMobile.cmake).
if(NOT KFX_MOBILE)
    foreach(_opt KFX_WITH_FFMPEG KFX_WITH_CURL KFX_WITH_PORTFORWARD KFX_WITH_OPENGL)
        if(NOT ${_opt})
            message(FATAL_ERROR "${_opt}=OFF is only supported for mobile builds so far")
        endif()
    endforeach()
endif()
if(NOT KFX_WITH_FFMPEG)
    add_compile_definitions(KFX_NO_FFMPEG)
endif()
if(NOT KFX_WITH_CURL)
    add_compile_definitions(KFX_NO_CURL)
endif()
if(NOT KFX_WITH_PORTFORWARD)
    add_compile_definitions(KFX_NO_PORTFORWARD)
endif()
if(NOT KFX_WITH_OPENGL)
    add_compile_definitions(KFX_NO_OPENGL)
endif()
kfx_status("FEATURES" "ffmpeg=${KFX_WITH_FFMPEG} curl=${KFX_WITH_CURL} portforward=${KFX_WITH_PORTFORWARD} opengl=${KFX_WITH_OPENGL}")

option(KEEPERFX_TRACY "Enable Tracy profiler instrumentation" OFF)

option(KFX_SPLIT_DEBUG
    "Linux: move debug info out of the binaries into <binary>.debug files (always on for MinGW)" OFF)
# ThreadSanitizer needs GCC or Clang on Linux; it has no effect elsewhere.
option(KEEPERFX_TSAN "Enable ThreadSanitizer (Linux only)" OFF)

# Static-linkage defines for the prebuilt Windows dependencies.
if(WIN32)
    add_compile_definitions(_CRT_NONSTDC_NO_WARNINGS _CRT_SECURE_NO_WARNINGS)
    # AL_LIBTYPE_STATIC tells <AL/al.h> not to mark its functions dllimport.
    # Needed when linking the kfx-deps static prebuilt (mirrors the Makefile);
    # not needed -- and not defined -- when vcpkg's openal-soft is in play,
    # which is linked dynamically. See Dependencies.cmake for why the two
    # differ.
    if(NOT VCPKG_TOOLCHAIN)
        add_compile_definitions(AL_LIBTYPE_STATIC)
    endif()
    add_compile_definitions(SPNG_STATIC=1)
    # MSVC's <math.h> only defines M_PI/M_E/etc. when this is set before the
    # first include; MinGW's <math.h> defines them unconditionally regardless,
    # so this is a no-op there. Directory-scope since math.h can be pulled in
    # transitively in an unpredictable order across source files.
    add_compile_definitions(_USE_MATH_DEFINES)
endif()
