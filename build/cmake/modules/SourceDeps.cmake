# SourceDeps.cmake - dependencies built from source, pinned by version and
# SHA256. Used where the kfx-deps prebuilt static libraries do not fit the
# target: macOS (kfx-deps ships Linux x86_64 and MinGW only) and mobile targets
# (iOS/iPadOS, later Android), which need every library as a static archive
# for the target SDK.
#
# Each kfx_source_<name>() defines the same target name the rest of the build
# uses for that library on other platforms (e.g. enet6_static).

include(FetchContent)

# Let the variables set below override the dependencies' option() defaults
# even in projects that still declare an older cmake_minimum_required().
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

# enet6: its own CMake project (feature checks for the socket API).
function(kfx_source_enet6)
    FetchContent_Declare(enet6
        URL "https://github.com/SirLynix/enet6/archive/refs/tags/v6.1.3.tar.gz"
        URL_HASH SHA256=58276a1c17aebd090886229de8537f93317a9abe880b8377ce800891778bb12d
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL)
    set(BUILD_SHARED_LIBS OFF)
    FetchContent_MakeAvailable(enet6)
    add_library(enet6_static ALIAS enet6)
endfunction()

# centijson: plain C sources; only fetch them (SOURCE_SUBDIR without a
# CMakeLists.txt keeps FetchContent from adding the upstream project).
function(kfx_source_centijson)
    FetchContent_Declare(centijson
        URL "https://github.com/mity/centijson/archive/refs/tags/v0.0.1.tar.gz"
        URL_HASH SHA256=a8076a3939358d0f4c8402b21fb9d386684f74b635d91bc8de6446df138dc734
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SOURCE_SUBDIR kfx-no-cmake)
    FetchContent_MakeAvailable(centijson)
    add_library(centijson_static STATIC
        "${centijson_SOURCE_DIR}/src/json.c"
        "${centijson_SOURCE_DIR}/src/json-dom.c"
        "${centijson_SOURCE_DIR}/src/json-ptr.c"
        "${centijson_SOURCE_DIR}/src/value.c")
    target_include_directories(centijson_static PUBLIC "${centijson_SOURCE_DIR}/src")
endfunction()

# astronomy: a single C file; download just it and its header (the full
# repository archive is ~30 MB).
function(kfx_source_astronomy)
    set(_astro_url "https://raw.githubusercontent.com/cosinekitty/astronomy/v2.1.19/source/c")
    set(_astro_dir "${D}/astronomy-src")
    foreach(_f_hash
            "astronomy.c=388920479d819713963ffd0f8ab0677944f66c6c94239ceddddd3b0d5d064432"
            "astronomy.h=83a31011957c2b87e22f0828820f370f1a495aa4d51357bb57d714cde839dc00")
        string(REPLACE "=" ";" _f_hash "${_f_hash}")
        list(GET _f_hash 0 _f)
        list(GET _f_hash 1 _hash)
        # Re-check files kept from an earlier configure; a mismatch is downloaded again.
        if(EXISTS "${_astro_dir}/${_f}")
            file(SHA256 "${_astro_dir}/${_f}" _have)
            if(NOT _have STREQUAL _hash)
                message(STATUS "astronomy/${_f} does not match its SHA256, downloading it again")
                file(REMOVE "${_astro_dir}/${_f}")
            endif()
        endif()
        if(NOT EXISTS "${_astro_dir}/${_f}")
            message(STATUS "Downloading dep: astronomy/${_f}")
            file(DOWNLOAD "${_astro_url}/${_f}" "${_astro_dir}/${_f}"
                EXPECTED_HASH SHA256=${_hash} STATUS _st)
            list(GET _st 0 _code)
            if(NOT _code EQUAL 0)
                message(FATAL_ERROR "Failed to download ${_astro_url}/${_f}: ${_st}")
            endif()
        endif()
    endforeach()
    add_library(astronomy_static STATIC "${_astro_dir}/astronomy.c")
    target_include_directories(astronomy_static PUBLIC "${_astro_dir}")
endfunction()

# SDL3 + SDL3_image as static libraries. SDL3_image decodes PNG with its
# bundled stb_image (no libpng/libjpeg needed); formats that would need extra
# libraries are disabled. Defines the INTERFACE target kfx_sdl3.
function(kfx_source_sdl3)
    set(BUILD_SHARED_LIBS    OFF)
    set(SDL_SHARED           OFF)
    set(SDL_STATIC           ON)
    set(SDL_TEST_LIBRARY     OFF)
    set(SDL_EXAMPLES         OFF)
    set(SDL_TESTS            OFF)
    set(SDLIMAGE_SAMPLES     OFF)
    set(SDLIMAGE_TESTS       OFF)
    set(SDLIMAGE_INSTALL     OFF)
    set(SDLIMAGE_VENDORED    OFF)
    set(SDLIMAGE_DEPS_SHARED OFF)
    set(SDLIMAGE_BACKEND_STB ON)
    foreach(_fmt AVIF JXL TIF WEBP)
        set(SDLIMAGE_${_fmt} OFF)
    endforeach()
    FetchContent_Declare(SDL3
        URL "https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz"
        URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL)
    FetchContent_Declare(SDL3_image
        URL "https://github.com/libsdl-org/SDL_image/releases/download/release-3.4.10/SDL3_image-3.4.10.tar.gz"
        URL_HASH SHA256=081f583c499b34e0b573d84b7e13cdb6f74328eb35510e1a38504f22a20f7ebb
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(SDL3 SDL3_image)
    add_library(kfx_sdl3 INTERFACE)
    target_link_libraries(kfx_sdl3 INTERFACE SDL3_image::SDL3_image SDL3::SDL3)
endfunction()

# OpenAL Soft as a static library (CoreAudio on Apple, later Oboe/OpenSL on
# Android). Defines OpenAL::OpenAL.
function(kfx_source_openal)
    set(LIBTYPE           STATIC)
    set(ALSOFT_UTILS      OFF)
    set(ALSOFT_EXAMPLES   OFF)
    set(ALSOFT_TESTS      OFF)
    set(ALSOFT_INSTALL    OFF)
    set(ALSOFT_INSTALL_CONFIG    OFF)
    set(ALSOFT_INSTALL_HRTF_DATA OFF)
    set(ALSOFT_INSTALL_AMBDEC_PRESETS OFF)
    set(ALSOFT_INSTALL_EXAMPLES  OFF)
    set(ALSOFT_INSTALL_UTILS     OFF)
    FetchContent_Declare(openal_soft
        URL "https://github.com/kcat/openal-soft/archive/refs/tags/1.25.2.tar.gz"
        URL_HASH SHA256=fb27e5839aa11f0e5b9d33756965291fad5d6909ab928ea1f796f4a1a6877894
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL)
    set(ALSOFT_RTKIT      OFF) # Linux realtime priority via D-Bus
    FetchContent_MakeAvailable(openal_soft)
    # openal-soft turns -Wfunction-effects into an error; Apple clang 21 then
    # rejects its CoreAudio backend. Keep it a warning (third-party code).
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(OpenAL PRIVATE -Wno-error=function-effects)
    endif()
endfunction()

# libspng as a static library. Defines spng_static (same name as on Windows).
# Needs zlib (find_package(ZLIB) must succeed first).
function(kfx_source_spng)
    set(SPNG_SHARED    OFF)
    set(SPNG_STATIC    ON)
    set(BUILD_EXAMPLES OFF)
    FetchContent_Declare(spng
        URL "https://github.com/randy408/libspng/archive/refs/tags/v0.7.4.tar.gz"
        URL_HASH SHA256=47ec02be6c0a6323044600a9221b049f63e1953faf816903e7383d4dc4234487
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(spng)
    target_include_directories(spng_static INTERFACE "$<BUILD_INTERFACE:${spng_SOURCE_DIR}/spng>")
endfunction()

# minizip from zlib's contrib/ (the same code Homebrew's and kfx-deps' minizip
# are built from). zlib itself comes from the SDK (find_package(ZLIB)).
# Defines minizip_static; sources include <minizip/unzip.h>.
function(kfx_source_minizip)
    FetchContent_Declare(zlib_src
        URL "https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz"
        URL_HASH SHA256=9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SOURCE_SUBDIR kfx-no-cmake)
    FetchContent_MakeAvailable(zlib_src)
    set(_mz "${zlib_src_SOURCE_DIR}/contrib/minizip")
    add_library(minizip_static STATIC "${_mz}/ioapi.c" "${_mz}/unzip.c" "${_mz}/zip.c")
    target_include_directories(minizip_static PUBLIC "${zlib_src_SOURCE_DIR}/contrib")
    target_link_libraries(minizip_static PUBLIC ZLIB::ZLIB)
endfunction()

# LuaJIT, interpreter only (iOS forbids JIT-compiled code at run time; the
# interpreter is still fast). Built with LuaJIT's own Makefile: the build
# first compiles host tools (minilua, buildvm) with the host compiler, then the
# library with the target compiler flags. Defines luajit_static.
function(kfx_source_luajit_ios)
    set(_commit b82d612fe6d4d9901e63cb9fb9d7ddd201b03180)
    FetchContent_Declare(luajit
        URL "https://github.com/LuaJIT/LuaJIT/archive/${_commit}.tar.gz"
        URL_HASH SHA256=f3d3ac2702e8fac5e7db30d8ac8092e5180113f769d6f5ae0ac88d1f79c2ae9e
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SOURCE_SUBDIR kfx-no-cmake)
    FetchContent_MakeAvailable(luajit)

    # The SDK path and target triple for the target compiler.
    execute_process(COMMAND xcrun --sdk ${CMAKE_OSX_SYSROOT} --show-sdk-path
        OUTPUT_VARIABLE _sdk OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    set(_triple "arm64-apple-ios${CMAKE_OSX_DEPLOYMENT_TARGET}")
    if(_sdk MATCHES "Simulator")
        string(APPEND _triple "-simulator")
    endif()
    set(_target_flags "-target ${_triple} -isysroot ${_sdk}")

    set(_src "${luajit_SOURCE_DIR}/src")
    set(_lib "${_src}/libluajit.a")
    add_custom_command(
        OUTPUT "${_lib}"
        COMMAND make -C "${_src}" libluajit.a
            "HOST_CC=xcrun --sdk macosx clang"
            "CC=xcrun --sdk ${CMAKE_OSX_SYSROOT} clang"
            "CROSS="
            "TARGET_FLAGS=${_target_flags}"
            "TARGET_SYS=iOS"
            "BUILDMODE=static"
            "XCFLAGS=-DLUAJIT_DISABLE_JIT"
        COMMENT "Building LuaJIT (interpreter only) for ${_triple}"
        VERBATIM)
    add_custom_target(luajit_build DEPENDS "${_lib}")
    add_library(luajit_static STATIC IMPORTED GLOBAL)
    set_target_properties(luajit_static PROPERTIES
        IMPORTED_LOCATION "${_lib}"
        INTERFACE_INCLUDE_DIRECTORIES "${_src}")
    add_dependencies(luajit_static luajit_build)
endfunction()

# Minimal FFmpeg for movie playback on mobile: only what the game's Smacker
# movies (ldata/*.smk) need - the file protocol, the Smacker demuxer and its
# video/audio decoders, plus libswresample. Static, LGPL-only (no --enable-gpl),
# nothing autodetected from the system. Built with FFmpeg's own configure.
# Defines libavformat_static, libavcodec_static, libswresample_static,
# libavutil_static and the INTERFACE target kfx_ffmpeg.
function(kfx_source_ffmpeg_minimal)
    include(ExternalProject)
    set(_prefix "${CMAKE_BINARY_DIR}/ffmpeg-minimal")

    if(IOS)
        execute_process(COMMAND xcrun --sdk ${CMAKE_OSX_SYSROOT} --show-sdk-path
            OUTPUT_VARIABLE _sdk OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND xcrun --sdk ${CMAKE_OSX_SYSROOT} -f clang
            OUTPUT_VARIABLE _cc OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
        set(_triple "arm64-apple-ios${CMAKE_OSX_DEPLOYMENT_TARGET}")
        if(_sdk MATCHES "Simulator")
            string(APPEND _triple "-simulator")
        endif()
        set(_target_args
            --target-os=darwin --arch=aarch64
            "--cc=${_cc}"
            "--extra-cflags=-target ${_triple} -isysroot ${_sdk}"
            "--extra-ldflags=-target ${_triple} -isysroot ${_sdk}")
    else()
        message(FATAL_ERROR "kfx_source_ffmpeg_minimal: unsupported target")
    endif()

    set(_libs avformat avcodec swresample avutil)
    set(_byproducts)
    foreach(_l IN LISTS _libs)
        list(APPEND _byproducts "${_prefix}/lib/lib${_l}.a")
    endforeach()
    cmake_host_system_information(RESULT _jobs QUERY NUMBER_OF_LOGICAL_CORES)

    ExternalProject_Add(ffmpeg_minimal
        URL "https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz"
        URL_HASH SHA256=1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        PREFIX "${CMAKE_BINARY_DIR}/ffmpeg-minimal-build"
        INSTALL_DIR "${_prefix}"
        CONFIGURE_COMMAND <SOURCE_DIR>/configure
            --prefix=<INSTALL_DIR>
            --enable-cross-compile ${_target_args}
            --pkg-config=false
            --enable-static --disable-shared
            --disable-programs --disable-doc --disable-network
            --disable-autodetect --disable-everything
            --disable-avdevice --disable-avfilter --disable-swscale
            --enable-protocol=file
            --enable-demuxer=smacker
            --enable-decoder=smacker --enable-decoder=smackaud
            --enable-swresample
            # No hand-written assembly: Smacker decoding is cheap, and it keeps
            # the cross builds simple.
            --disable-asm
        BUILD_COMMAND make -j${_jobs}
        INSTALL_COMMAND make install
        BUILD_BYPRODUCTS ${_byproducts})

    # The include dir must exist at configure time for imported targets.
    file(MAKE_DIRECTORY "${_prefix}/include")
    add_library(kfx_ffmpeg INTERFACE)
    foreach(_l IN LISTS _libs)
        add_library(lib${_l}_static STATIC IMPORTED GLOBAL)
        set_target_properties(lib${_l}_static PROPERTIES
            IMPORTED_LOCATION "${_prefix}/lib/lib${_l}.a"
            INTERFACE_INCLUDE_DIRECTORIES "${_prefix}/include")
        add_dependencies(lib${_l}_static ffmpeg_minimal)
        target_link_libraries(kfx_ffmpeg INTERFACE lib${_l}_static)
    endforeach()
    # libavcodec/libavformat need libm; zlib is not used by these components.
    target_link_libraries(kfx_ffmpeg INTERFACE m)
endfunction()
