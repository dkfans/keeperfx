# BuildTargets.cmake - source collection, executables, per-target flags + linking.

file(GLOB_RECURSE KEEPERFX_SOURCES_C   CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.c")
file(GLOB_RECURSE KEEPERFX_SOURCES_CXX CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")

# Functional-test harness is off by default (FTEST_DEBUG defaults to 0).
list(FILTER KEEPERFX_SOURCES_C   EXCLUDE REGEX "/src/ftests/")
list(FILTER KEEPERFX_SOURCES_CXX EXCLUDE REGEX "/src/ftests/")

# Platform filtering. Each platform compiles exactly one Platform<Name>.cpp
# (see PlatformManager.cpp); the Windows-only window compositor goes with it.
if(WIN32)
    set(KFX_PLATFORM_NAME Windows)
elseif(IOS)
    set(KFX_PLATFORM_NAME IOS)
elseif(APPLE)
    set(KFX_PLATFORM_NAME MacOS)
else()
    set(KFX_PLATFORM_NAME Linux)
endif()
foreach(_p Windows Linux MacOS IOS)
    if(NOT _p STREQUAL KFX_PLATFORM_NAME)
        list(FILTER KEEPERFX_SOURCES_CXX EXCLUDE REGEX "/Platform${_p}\\.cpp$")
    endif()
endforeach()
if(NOT WIN32)
    list(FILTER KEEPERFX_SOURCES_CXX EXCLUDE REGEX "/WindowCompositorWin\\.cpp$")
endif()
# macOS: trackpad gestures that SDL does not forward (Objective-C++, AppKit).
if(KFX_PLATFORM_NAME STREQUAL "MacOS")
    enable_language(OBJCXX)
    list(APPEND KEEPERFX_SOURCES_CXX "${CMAKE_SOURCE_DIR}/src/kfx/platform/PlatformMacOSGestures.mm")
endif()

# Window icon
if(NOT WIN32)
    set(KFX_ICON_PNG "${CMAKE_SOURCE_DIR}/res/keeperfx_icon256-24bpp.png")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${KFX_ICON_PNG}")
    file(READ "${KFX_ICON_PNG}" _icon_hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _icon_bytes "${_icon_hex}")
    set(KFX_ICON_C "${CMAKE_BINARY_DIR}/generated/window_icon.c")
    file(WRITE "${KFX_ICON_C}.in"
        "const unsigned char kfx_window_icon_png[] = {${_icon_bytes}};\n"
        "const unsigned int kfx_window_icon_png_size = sizeof(kfx_window_icon_png);\n")
    configure_file("${KFX_ICON_C}.in" "${KFX_ICON_C}" COPYONLY)
    list(APPEND KEEPERFX_SOURCES_C "${KFX_ICON_C}")
endif()

add_executable(keeperfx       ${KEEPERFX_SOURCES_C} ${KEEPERFX_SOURCES_CXX})
add_executable(keeperfx_hvlog ${KEEPERFX_SOURCES_C} ${KEEPERFX_SOURCES_CXX})
target_compile_definitions(keeperfx       PUBLIC BFDEBUG_LEVEL=0)
target_compile_definitions(keeperfx_hvlog PUBLIC BFDEBUG_LEVEL=10)

set(KFX_TARGETS keeperfx keeperfx_hvlog)

# iOS/iPadOS: each executable is an app bundle (<name>.app) with an Info.plist.
if(IOS)
    set(KFX_IOS_BUNDLE_PREFIX "io.github.keeperfx" CACHE STRING
        "Bundle identifier prefix for the iOS app bundles")
    foreach(_t IN LISTS KFX_TARGETS)
        set(KFX_BUNDLE_EXECUTABLE "${_t}")
        set(KFX_BUNDLE_ID "${KFX_IOS_BUNDLE_PREFIX}.${_t}")
        if(_t STREQUAL "keeperfx")
            set(KFX_BUNDLE_NAME "KeeperFX")
        else()
            set(KFX_BUNDLE_NAME "KeeperFX (log)")
        endif()
        set(KFX_BUNDLE_VERSION "${VER_MAJOR}.${VER_MINOR}.${VER_RELEASE}")
        set(KFX_BUNDLE_BUILD "${BUILD_NUMBER}")
        configure_file("${CMAKE_SOURCE_DIR}/build/ios/Info.plist.in"
            "${CMAKE_BINARY_DIR}/ios/${_t}-Info.plist" @ONLY)
        set_target_properties(${_t} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_BINARY_DIR}/ios/${_t}-Info.plist"
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${KFX_BUNDLE_ID}")
    endforeach()

    # App icon: compile the asset catalog into each bundle (Assets.car and the
    # icon PNGs named in Info.plist.in). The 1024 px image is made from
    # res/keeperfx_icon512-24bpp.png on an opaque background (iOS icons
    # cannot be transparent).
    if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
        set(_kfx_actool_platform iphonesimulator)
    else()
        set(_kfx_actool_platform iphoneos)
    endif()
    foreach(_t IN LISTS KFX_TARGETS)
        add_custom_command(TARGET ${_t} POST_BUILD
            COMMAND xcrun actool "${CMAKE_SOURCE_DIR}/build/ios/Assets.xcassets"
                --compile "$<TARGET_BUNDLE_DIR:${_t}>"
                --platform ${_kfx_actool_platform}
                --minimum-deployment-target ${CMAKE_OSX_DEPLOYMENT_TARGET}
                --app-icon AppIcon --target-device ipad
                --output-partial-info-plist "${CMAKE_BINARY_DIR}/ios/${_t}-assets.plist"
                --output-format human-readable-text --errors
            COMMENT "Compiling the app icon into ${_t}.app"
            VERBATIM)
    endforeach()
endif()

if(WIN32)
    foreach(_t IN LISTS KFX_TARGETS)
        target_sources(${_t} PRIVATE "${CMAKE_SOURCE_DIR}/res/keeperfx_stdres.rc")
    endforeach()

    # bfd is slow; prefer LLD when it's actually available (LINKER_TYPE needs
    # CMake >= 3.29, harmlessly ignored on older CMake). MSYS2 doesn't ship an
    # i686 lld at all (only mingw64/ucrt64/clang64), so forcing LLD
    # unconditionally breaks the 32-bit MinGW build with "collect2.exe: fatal
    # error: cannot find 'ld'" - detect it instead of assuming it's there.
    find_program(KFX_LLD_LINKER NAMES ld.lld ld.lld.exe)
    if(KFX_LLD_LINKER)
        foreach(_t IN LISTS KFX_TARGETS)
            set_property(TARGET ${_t} PROPERTY LINKER_TYPE LLD)
        endforeach()
    endif()

    if(NOT MSVC)
        # keeperfx.exe itself is statically linked against libgcc/libstdc++
        # (see apply_keeperfx_link_flags), but vcpkg builds its own packages
        # (openal-soft, fmt) with that toolchain's own default flags, which
        # link them dynamically against libgcc_s_dw2-1.dll/libstdc++-6.dll/
        # libwinpthread-1.dll. Those normally live alongside the compiler
        # itself in a standard MinGW layout - copy them next to the exe so
        # the game can actually launch (no install step needed for this).
        get_filename_component(_kfx_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
        foreach(_t IN LISTS KFX_TARGETS)
            foreach(_dll libgcc_s_dw2-1.dll libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
                if(EXISTS "${_kfx_mingw_bin}/${_dll}")
                    add_custom_command(TARGET ${_t} POST_BUILD
                        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                            "${_kfx_mingw_bin}/${_dll}" "$<TARGET_FILE_DIR:${_t}>"
                        VERBATIM)
                endif()
            endforeach()
        endforeach()
    endif()
endif()

foreach(_t IN LISTS KFX_TARGETS)
    # Put src/ on the include path so sources in subdirectories (src/kfx/platform/, ...)
    # can use "pre_inc.h" and "kfx/platform/Foo.h" style includes.
    target_include_directories(${_t} PRIVATE "${CMAKE_SOURCE_DIR}/src")
    apply_keeperfx_warnings(${_t})
    apply_keeperfx_link_flags(${_t})
    kfx_link_dependencies(${_t})
    apply_windows_system_libs(${_t})
    apply_keeperfx_debug_split(${_t})
    # Tracy profiler (FetchContent target — compiled from source, matches CRT).
    if(KEEPERFX_TRACY AND TARGET TracyClient)
        target_link_libraries(${_t} PRIVATE TracyClient)
    endif()
endforeach()

kfx_status("BUILD" "${CMAKE_CXX_COMPILER_ID} -> keeperfx, keeperfx_hvlog")

# Save format tests (tests/save): links only the save codec, the field tables and zlib, no game code.
# Off by default. Build with -DKFX_SAVE_TESTS=ON, run with ctest.
option(KFX_SAVE_TESTS "Build the save format tests (kfx_save_tests)" OFF)
if(KFX_SAVE_TESTS)
    enable_testing()
    file(GLOB KFX_SAVE_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/kfx/save/core/*.cpp" "${CMAKE_SOURCE_DIR}/src/kfx/save/core/schema/*.c")
    add_executable(kfx_save_tests
        "${CMAKE_SOURCE_DIR}/tests/save/kfx_save_tests.c"
        "${CMAKE_SOURCE_DIR}/tools/save-tool/save_digest.c"
        "${CMAKE_SOURCE_DIR}/tools/save-tool/save_validate.c"
        ${KFX_SAVE_SOURCES})
    target_include_directories(kfx_save_tests PRIVATE
        "${CMAKE_SOURCE_DIR}/src" "${CMAKE_SOURCE_DIR}/tools/save-tool" "${KFX_CENTITOML_SRC}"
        $<TARGET_PROPERTY:kfx_sdl3,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(kfx_save_tests PRIVATE BFDEBUG_LEVEL=0 DEBUG=0)
    if(WIN32)
        target_link_libraries(kfx_save_tests PRIVATE zlib_static)
    else()
        target_link_libraries(kfx_save_tests PRIVATE PkgConfig::ZLIB)
    endif()
    add_test(NAME kfx_save_tests COMMAND kfx_save_tests)
    kfx_status("TESTS" "kfx_save_tests (ctest)")
endif()

# Touch input tests (tests/touch): the finger -> mouse button state machine only.
# Off by default. Build with -DKFX_TOUCH_TESTS=ON, run with ctest.
option(KFX_TOUCH_TESTS "Build the touch input tests (kfx_touch_tests)" OFF)
if(KFX_TOUCH_TESTS)
    enable_testing()
    add_executable(kfx_touch_tests
        "${CMAKE_SOURCE_DIR}/tests/touch/kfx_touch_tests.cpp"
        "${CMAKE_SOURCE_DIR}/src/kfx/input/TouchMouse.cpp")
    target_include_directories(kfx_touch_tests PRIVATE "${CMAKE_SOURCE_DIR}/src")
    add_test(NAME kfx_touch_tests COMMAND kfx_touch_tests)
    kfx_status("TESTS" "kfx_touch_tests (ctest)")
endif()
