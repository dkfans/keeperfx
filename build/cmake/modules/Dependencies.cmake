# Dependencies.cmake - third-party libraries, per platform. Mirrors the hand
# Makefiles: Windows/MinGW uses prebuilt kfx-deps mingw32 static libs + SDL3 dev
# tarballs (../Makefile); Linux uses system/pkg-config libs + a few prebuilt
# lin64 static libs (../linux.mk). Dep URLs/tags track those Makefiles.
#
# Targets are defined here; kfx_link_dependencies(<target>) links them onto the
# game executables (called from BuildTargets, once they exist).

set(KFX_DEPS_BASE "https://github.com/dkfans/kfx-deps/releases/download")

# Downloaded deps live under the BUILD dir, not the source tree, so Windows and
# Linux builds in one checkout get their own deps and never collide.
set(D "${CMAKE_BINARY_DIR}/deps")
set(KFX_CENTITOML_SRC "${CMAKE_SOURCE_DIR}/deps/centitoml")

# GL renderer backend: always built.
find_package(OpenGL REQUIRED)

# Vendored glad loader -- outside src/, so BuildTargets' glob won't pick it up.
add_library(glad STATIC "${CMAKE_SOURCE_DIR}/deps/glad/src/glad.c")
target_include_directories(glad PUBLIC "${CMAKE_SOURCE_DIR}/deps/glad/include")

# kfx_fetch(<dir> <url> [SKIP_EXAMPLES]): download + extract into <builddir>/deps/<dir>/ once.
# SKIP_EXAMPLES leaves out libexec/, where the SDL dev packages put their example programs. The
# build doesn't use them, and Windows Defender reports some of them as malware (a false positive).
function(kfx_fetch dir url)
    cmake_parse_arguments(F "SKIP_EXAMPLES" "" "" ${ARGN})
    set(_tgz "${D}/${dir}.tar.gz")
    set(_dest "${D}/${dir}")
    if(NOT EXISTS "${_dest}")
        file(MAKE_DIRECTORY "${_dest}")
        if(NOT EXISTS "${_tgz}")
            message(STATUS "Downloading dep: ${dir}  <-  ${url}")
            file(DOWNLOAD "${url}" "${_tgz}" SHOW_PROGRESS STATUS _st)
            list(GET _st 0 _code)
            if(NOT _code EQUAL 0)
                message(FATAL_ERROR "Failed to download ${url}: ${_st}")
            endif()
        endif()
        if(F_SKIP_EXAMPLES)
            file(ARCHIVE_EXTRACT INPUT "${_tgz}" DESTINATION "${_dest}"
                PATTERNS "*/bin/*" "*/include/*" "*/lib/*" "*/share/*" "*/cmake/*"
                         "*/.git-hash" "*/INSTALL.md" "*/LICENSE.txt" "*/Makefile" "*/README.md")
        else()
            execute_process(
                COMMAND ${CMAKE_COMMAND} -E tar xzf "${_tgz}"
                WORKING_DIRECTORY "${_dest}"
                RESULT_VARIABLE _rc)
            if(NOT _rc EQUAL 0)
                message(FATAL_ERROR "Failed to extract ${_tgz}")
            endif()
        endif()
    endif()
endfunction()

macro(kfx_imported name lib incdir)
    add_library(${name} STATIC IMPORTED GLOBAL)
    set_target_properties(${name} PROPERTIES
        IMPORTED_LOCATION "${lib}"
        INTERFACE_INCLUDE_DIRECTORIES "${incdir}")
endmacro()

if(WIN32)
    # --- SDL3 (prebuilt MinGW dev tarballs; each wraps <name>-<ver>/i686-w64-mingw32/*)
    # SDL_net is intentionally absent: api.c now uses a native Winsock socket
    # layer (SDL3_net is not reliably packaged). See docs SDL3-MIGRATION notes.
    set(SDL3_VER      3.4.18)
    set(SDL3_IMG_VER  3.4.6)

    kfx_fetch(sdl3       "https://github.com/libsdl-org/SDL/releases/download/release-${SDL3_VER}/SDL3-devel-${SDL3_VER}-mingw.tar.gz" SKIP_EXAMPLES)
    kfx_fetch(sdl3_image "https://github.com/libsdl-org/SDL_image/releases/download/release-${SDL3_IMG_VER}/SDL3_image-devel-${SDL3_IMG_VER}-mingw.tar.gz" SKIP_EXAMPLES)

    set(SDL3_PREFIX      "${D}/sdl3/SDL3-${SDL3_VER}/i686-w64-mingw32")
    set(SDL3_IMG_PREFIX  "${D}/sdl3_image/SDL3_image-${SDL3_IMG_VER}/i686-w64-mingw32")

    add_library(kfx_sdl3 INTERFACE)
    # SDL3 headers live under include/SDL3/*.h; code uses <SDL3/SDL.h>,
    # <SDL3_image/SDL_image.h>.
    target_include_directories(kfx_sdl3 INTERFACE
        "${SDL3_PREFIX}/include"
        "${SDL3_IMG_PREFIX}/include")
    target_link_libraries(kfx_sdl3 INTERFACE
        "${SDL3_PREFIX}/lib/libSDL3.dll.a"
        "${SDL3_IMG_PREFIX}/lib/libSDL3_image.dll.a")

    # SDL3 links dynamically, so ship its runtime DLLs (CPack picks these up).
    install(FILES
        "${SDL3_PREFIX}/bin/SDL3.dll"
        "${SDL3_IMG_PREFIX}/bin/SDL3_image.dll"
        DESTINATION .)

    # --- Static libs from kfx-deps (mirror ../Makefile URLs/tags)
    kfx_fetch(enet6      "${KFX_DEPS_BASE}/20260212/enet6-mingw32.tar.gz")
    kfx_fetch(zlib       "${KFX_DEPS_BASE}/initial/zlib-mingw32.tar.gz")
    kfx_fetch(spng       "${KFX_DEPS_BASE}/initial/spng-mingw32.tar.gz")
    kfx_fetch(astronomy  "${KFX_DEPS_BASE}/astronomy_fix/astronomy-mingw32.tar.gz")
    kfx_fetch(centijson  "${KFX_DEPS_BASE}/initial/centijson-mingw32.tar.gz")
    kfx_fetch(ffmpeg     "${KFX_DEPS_BASE}/initial/ffmpeg-mingw32.tar.gz")
    kfx_fetch(luajit     "${KFX_DEPS_BASE}/20250418/luajit-mingw32.tar.gz")
    kfx_fetch(miniupnpc  "${KFX_DEPS_BASE}/20260102/miniupnpc-mingw32.tar.gz")
    kfx_fetch(libnatpmp  "${KFX_DEPS_BASE}/20260102/libnatpmp-mingw32.tar.gz")
    kfx_fetch(libcurl    "${KFX_DEPS_BASE}/20260310/libcurl-mingw32.tar.gz")

    kfx_imported(enet6_static      "${D}/enet6/lib/libenet6.a"       "${D}/enet6/include")
    target_link_libraries(enet6_static INTERFACE ws2_32 winmm)
    kfx_imported(spng_static       "${D}/spng/libspng.a"             "${D}/spng/include")
    kfx_imported(centijson_static  "${D}/centijson/libjson.a"        "${D}/centijson/include")
    kfx_imported(astronomy_static  "${D}/astronomy/libastronomy.a"   "${D}/astronomy/include")
    kfx_imported(zlib_static       "${D}/zlib/libz.a"                "${D}/zlib/include")
    kfx_imported(minizip_static    "${D}/zlib/libminizip.a"          "${D}/zlib/include")
    target_link_libraries(minizip_static INTERFACE zlib_static)
    # OpenAL: the kfx-deps prebuilt tarball is win32-thread-model MinGW, built
    # against i686-w64-mingw32-g++ (what the Makefile and the CI cross-compile
    # toolchain use) -- fine there, but MSYS2's native mingw32 gcc used by the
    # vcpkg-based CMake presets is posix-threads only, so linking against it
    # fails with "undefined reference to `__gthr_win32_mutex_lock'" etc. Build
    # it from source via vcpkg (openal-soft in vcpkg.json) instead when vcpkg
    # is actually in play, so the thread model always matches the compiler
    # actually in use; otherwise use the prebuilt tarball, matching the
    # i686-w64-mingw32-g++ toolchain.
    if(VCPKG_TOOLCHAIN)
        find_package(OpenAL CONFIG REQUIRED)
    else()
        kfx_fetch(openal "${KFX_DEPS_BASE}/2024-11-14/openal-mingw32.tar.gz")
        kfx_imported(openal_static "${D}/openal/libOpenAL32.a" "${D}/openal/include")
        target_link_libraries(openal_static INTERFACE winmm ole32 uuid)
    endif()
    kfx_imported(luajit_static     "${D}/luajit/lib/libluajit.a"     "${D}/luajit/include")
    kfx_imported(miniupnpc_static  "${D}/miniupnpc/libminiupnpc.a"   "${D}/miniupnpc/include")
    target_link_libraries(miniupnpc_static INTERFACE ws2_32 iphlpapi)
    kfx_imported(natpmp_static     "${D}/libnatpmp/libnatpmp.a"      "${D}/libnatpmp/include")
    target_link_libraries(natpmp_static INTERFACE ws2_32 iphlpapi)
    kfx_imported(curl_static       "${D}/libcurl/lib/libcurl.a"      "${D}/libcurl/include")
    target_compile_definitions(curl_static INTERFACE CURL_STATICLIB)
    target_link_libraries(curl_static INTERFACE zlib_static wldap32 crypt32 secur32 bcrypt ws2_32 iphlpapi)

    kfx_imported(libavcodec_static     "${D}/ffmpeg/libavcodec/libavcodec.a"         "${D}/ffmpeg")
    kfx_imported(libavformat_static    "${D}/ffmpeg/libavformat/libavformat.a"       "${D}/ffmpeg")
    kfx_imported(libavutil_static      "${D}/ffmpeg/libavutil/libavutil.a"           "${D}/ffmpeg")
    kfx_imported(libswresample_static  "${D}/ffmpeg/libswresample/libswresample.a"   "${D}/ffmpeg")

    add_library(centitoml OBJECT "${KFX_CENTITOML_SRC}/toml_api.c")
    target_link_libraries(centitoml PUBLIC centijson_static)
    target_include_directories(centitoml INTERFACE "${KFX_CENTITOML_SRC}")

else()
    if(APPLE)
        # Homebrew installs some dependencies "keg-only" (not linked into the
        # Homebrew prefix), so pkg-config does not see them by default. Add their
        # pkgconfig dirs here so a plain configure works without manual exports.
        # curl: prefer Homebrew's over the macOS SDK libcurl, which may be built
        # without the WebSocket API that src/ uses (curl/websockets.h).
        find_program(KFX_BREW brew)
        if(KFX_BREW)
            execute_process(COMMAND "${KFX_BREW}" --prefix
                OUTPUT_VARIABLE KFX_BREW_PREFIX OUTPUT_STRIP_TRAILING_WHITESPACE)
            list(APPEND CMAKE_PREFIX_PATH "${KFX_BREW_PREFIX}")
            foreach(_keg openal-soft zlib curl)
                set(_pc "${KFX_BREW_PREFIX}/opt/${_keg}/lib/pkgconfig")
                if(EXISTS "${_pc}")
                    set(ENV{PKG_CONFIG_PATH} "${_pc}:$ENV{PKG_CONFIG_PATH}")
                endif()
            endforeach()
        endif()
    endif()

    find_package(PkgConfig REQUIRED)

    add_library(kfx_sdl3 INTERFACE)
    pkg_check_modules(SDL3       IMPORTED_TARGET sdl3)
    pkg_check_modules(SDL3_image IMPORTED_TARGET sdl3-image)
    if(NOT SDL3_image_FOUND)
        pkg_check_modules(SDL3_image IMPORTED_TARGET SDL3_image)
    endif()
    if(SDL3_FOUND AND SDL3_image_FOUND)
        message(STATUS "SDL3: using system libraries (pkg-config)")
        target_link_libraries(kfx_sdl3 INTERFACE
            PkgConfig::SDL3 PkgConfig::SDL3_image)
    else()
        message(STATUS "SDL3: system libraries not found; building from source (FetchContent)")
        include(FetchContent)
        set(SDL3_VER      3.4.18)
        set(SDL3_IMG_VER  3.4.6)
        # Shared libs, no tests/examples. Use system decoder libraries rather than
        # vendored ones: the release source tarballs do not bundle the external/
        # decoder submodules, so VENDORED would fail. Distros that hit this path
        # need the libpng and libjpeg -dev packages (see CI).
        set(SDL_TEST_LIBRARY   OFF CACHE BOOL "" FORCE)
        set(SDL_EXAMPLES       OFF CACHE BOOL "" FORCE)
        set(SDLIMAGE_SAMPLES   OFF CACHE BOOL "" FORCE)
        set(SDLIMAGE_VENDORED  OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(SDL3
            URL "https://github.com/libsdl-org/SDL/releases/download/release-${SDL3_VER}/SDL3-${SDL3_VER}.tar.gz")
        FetchContent_Declare(SDL3_image
            URL "https://github.com/libsdl-org/SDL_image/releases/download/release-${SDL3_IMG_VER}/SDL3_image-${SDL3_IMG_VER}.tar.gz")
        FetchContent_MakeAvailable(SDL3 SDL3_image)
        target_link_libraries(kfx_sdl3 INTERFACE
            SDL3::SDL3 SDL3_image::SDL3_image)
    endif()

    pkg_check_modules(FFMPEG     REQUIRED IMPORTED_TARGET libavformat libavcodec libswresample libavutil)
    pkg_check_modules(OPENAL     REQUIRED IMPORTED_TARGET openal)
    pkg_check_modules(LUAJIT     REQUIRED IMPORTED_TARGET luajit)
    pkg_check_modules(SPNG       REQUIRED IMPORTED_TARGET spng)
    pkg_check_modules(MINIZIP    REQUIRED IMPORTED_TARGET minizip)
    pkg_check_modules(ZLIB       REQUIRED IMPORTED_TARGET zlib)

    if(APPLE)
        # The kfx-deps prebuilt static libs are Linux x86_64 only, so build the
        # same libraries from source (versions match what kfx-deps builds from).
        include(FetchContent)

        # enet6: its own CMake project (feature checks for the socket API).
        FetchContent_Declare(enet6
            URL "https://github.com/SirLynix/enet6/archive/refs/tags/v6.1.3.tar.gz"
            URL_HASH SHA256=58276a1c17aebd090886229de8537f93317a9abe880b8377ce800891778bb12d
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
            EXCLUDE_FROM_ALL)
        set(BUILD_SHARED_LIBS OFF)
        FetchContent_MakeAvailable(enet6)
        unset(BUILD_SHARED_LIBS)
        add_library(enet6_static ALIAS enet6)

        # centijson: plain C sources; only fetch them (SOURCE_SUBDIR without a
        # CMakeLists.txt keeps FetchContent from adding the upstream project).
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

        # astronomy: a single C file; download just it and its header (the full
        # repository archive is ~30 MB).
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

        pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)
        set(KFX_CURL_LIB PkgConfig::CURL)

        # miniupnpc and libnatpmp: Homebrew. Sources include <miniupnpc/...>
        # and <natpmp.h>, so use the plain include prefix rather than the
        # miniupnpc pkg-config cflags (which point inside include/miniupnpc).
        find_path(KFX_MINIUPNPC_INCLUDE miniupnpc/miniupnpc.h REQUIRED)
        find_library(KFX_MINIUPNPC_LIB miniupnpc REQUIRED)
        find_path(KFX_NATPMP_INCLUDE natpmp.h REQUIRED)
        find_library(KFX_NATPMP_LIB natpmp REQUIRED)
        add_library(kfx_portforward INTERFACE)
        target_include_directories(kfx_portforward INTERFACE
            "${KFX_MINIUPNPC_INCLUDE}" "${KFX_NATPMP_INCLUDE}")
        target_link_libraries(kfx_portforward INTERFACE
            "${KFX_MINIUPNPC_LIB}" "${KFX_NATPMP_LIB}")
        set(KFX_PORTFORWARD_LIBS kfx_portforward)
        # iconv is part of glibc on Linux but a separate library on macOS.
        # AppKit: trackpad gesture monitor (PlatformMacOSGestures.mm).
        set(KFX_SYSTEM_LIBS iconv "-framework AppKit")
    else()
        # Not reliably packaged; use the prebuilt lin64 static libs (as linux.mk does).
        kfx_fetch(astronomy "${KFX_DEPS_BASE}/20250418/astronomy-lin64.tar.gz")
        kfx_fetch(centijson "${KFX_DEPS_BASE}/20250418/centijson-lin64.tar.gz")
        kfx_fetch(enet6     "${KFX_DEPS_BASE}/20260213/enet6-lin64.tar.gz")
        kfx_fetch(libcurl   "${KFX_DEPS_BASE}/20260310/libcurl-lin64.tar.gz")

        kfx_imported(astronomy_static "${D}/astronomy/libastronomy.a" "${D}/astronomy/include")
        kfx_imported(centijson_static "${D}/centijson/libjson.a"      "${D}/centijson/include")
        kfx_imported(enet6_static     "${D}/enet6/libenet6.a"         "${D}/enet6/include")
        kfx_imported(curl_static      "${D}/libcurl/lib/libcurl.a"    "${D}/libcurl/include")
        target_link_libraries(curl_static INTERFACE ssl crypto zstd)
        set(KFX_CURL_LIB curl_static)
        set(KFX_PORTFORWARD_LIBS miniupnpc natpmp)
    endif()

    add_library(centitoml OBJECT "${KFX_CENTITOML_SRC}/toml_api.c")
    target_link_libraries(centitoml PUBLIC centijson_static)
    target_include_directories(centitoml INTERFACE "${KFX_CENTITOML_SRC}")
endif()

# ━━━ Tracy Profiler (optional) — built from source via FetchContent ━━━
# FetchContent (not vcpkg / a kfx-deps tarball) so Tracy is compiled with the
# same compiler/CRT as the rest of the project.
if(KEEPERFX_TRACY)
    include(FetchContent)
    set(TRACY_ENABLE ON CACHE BOOL "" FORCE)
    set(TRACY_ON_DEMAND ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        tracy
        GIT_REPOSITORY https://github.com/wolfpld/tracy.git
        GIT_TAG        v0.14.1
        GIT_SHALLOW    TRUE
        GIT_PROGRESS   TRUE
    )
    FetchContent_MakeAvailable(tracy)
    kfx_status("PROFILER" "Tracy profiler v0.14.1 fetched from source (TRACY_ENABLE + TRACY_ON_DEMAND)")
endif()

# Link every dependency onto TARGET.
function(kfx_link_dependencies TARGET)
    if(WIN32)
        # Static archives have circular refs (curl<->zlib, ffmpeg internals), so
        # link them in a group (RESCAN == --start-group/--end-group).
        set(_static
            libavformat_static libavcodec_static libswresample_static libavutil_static
            astronomy_static enet6_static miniupnpc_static natpmp_static
            curl_static spng_static centijson_static minizip_static zlib_static
            luajit_static)
        if(NOT VCPKG_TOOLCHAIN)
            list(APPEND _static openal_static)
        endif()
        if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED)
            set(_static_link "$<LINK_GROUP:RESCAN,${_static}>")
        else()
            set(_static_link ${_static})
        endif()
        target_link_libraries(${TARGET} PRIVATE kfx_sdl3 ${_static_link} centitoml)
        if(VCPKG_TOOLCHAIN)
            target_link_libraries(${TARGET} PRIVATE OpenAL::OpenAL)
        endif()
    else()
        target_link_libraries(${TARGET} PRIVATE
            kfx_sdl3
            PkgConfig::FFMPEG PkgConfig::OPENAL PkgConfig::LUAJIT
            PkgConfig::SPNG PkgConfig::MINIZIP PkgConfig::ZLIB
            astronomy_static centijson_static enet6_static ${KFX_CURL_LIB}
            centitoml
            ${KFX_PORTFORWARD_LIBS} ${KFX_SYSTEM_LIBS} dl)
    endif()
    target_link_libraries(${TARGET} PRIVATE OpenGL::GL glad)
endfunction()
