# DependenciesMobile.cmake - third-party libraries for mobile targets
# (iOS/iPadOS now; Android later). Included from Dependencies.cmake when
# KFX_MOBILE is set, instead of the desktop logic there.
#
# Everything is built from source as static libraries (SourceDeps.cmake), so a
# clean checkout configures without any pre-installed packages. FFmpeg is a
# minimal build for the game's Smacker movies; features that need libcurl or
# miniupnpc/libnatpmp are off here (see the KFX_WITH_* options in
# Platforms.cmake).

if(NOT IOS)
    message(FATAL_ERROR "Mobile dependencies are only set up for iOS so far")
endif()

foreach(_opt KFX_WITH_CURL KFX_WITH_PORTFORWARD KFX_WITH_OPENGL)
    if(${_opt})
        message(FATAL_ERROR "${_opt}=ON is not supported for mobile builds yet")
    endif()
endforeach()

# Cross-compiling: keep host packages (Homebrew, /usr/local) out of the
# dependency builds. pkg-config would otherwise report host libraries (e.g.
# openal-soft picks up dbus), and find_*() could return macOS libraries.
set(ENV{PKG_CONFIG_PATH} "")
set(ENV{PKG_CONFIG_LIBDIR} "${CMAKE_BINARY_DIR}/no-host-pkgconfig")
set(CMAKE_IGNORE_PREFIX_PATH /opt/homebrew /usr/local)

include(SourceDeps)

# The OpenGL renderer is compiled in (glad resolves GL functions at run time
# through SDL), but there is no desktop OpenGL to link against: on iOS the GL
# context cannot be created and the game falls back to the software renderer.
add_library(glad STATIC "${CMAKE_SOURCE_DIR}/deps/glad/src/glad.c")
target_include_directories(glad PUBLIC "${CMAKE_SOURCE_DIR}/deps/glad/include")

find_package(ZLIB REQUIRED) # from the SDK

kfx_source_sdl3()
kfx_source_openal()
kfx_source_spng()
kfx_source_minizip()
kfx_source_enet6()
kfx_source_centijson()
kfx_source_astronomy()
kfx_source_luajit_ios()
if(KFX_WITH_FFMPEG)
    kfx_source_ffmpeg_minimal() # Smacker movies only
    set(KFX_MOBILE_FFMPEG kfx_ffmpeg)
endif()

add_library(centitoml OBJECT "${KFX_CENTITOML_SRC}/toml_api.c")
target_link_libraries(centitoml PUBLIC centijson_static)
target_include_directories(centitoml INTERFACE "${KFX_CENTITOML_SRC}")

# Link every dependency onto TARGET.
function(kfx_link_dependencies TARGET)
    target_link_libraries(${TARGET} PRIVATE
        kfx_sdl3 OpenAL::OpenAL ${KFX_MOBILE_FFMPEG} luajit_static spng_static minizip_static ZLIB::ZLIB
        astronomy_static centijson_static enet6_static centitoml glad iconv)
endfunction()
