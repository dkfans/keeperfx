cmake_minimum_required(VERSION 3.20)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(kfx_tests C CXX)
    set(CMAKE_C_STANDARD 11)
    set(CMAKE_CXX_STANDARD 20)
    enable_testing()
    set(KFX_TESTS_STANDALONE ON)
    get_filename_component(KFX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
    if(NOT CMAKE_BUILD_TYPE)
        add_compile_options(-O1 -g)
    endif()
else()
    set(KFX_TESTS_STANDALONE OFF)
    set(KFX_ROOT "${CMAKE_SOURCE_DIR}")
endif()

set(KFX_TESTS_SANITIZE "" CACHE STRING "Sanitizers for the test programs, e.g. address,undefined or thread")
if(KFX_TESTS_SANITIZE AND WIN32)
    message(FATAL_ERROR "KFX_TESTS_SANITIZE is for Linux and macOS builds; clear it for Windows")
endif()

function(kfx_sanitize target)
    if(KFX_TESTS_SANITIZE)
        target_compile_options(${target} PRIVATE -fsanitize=${KFX_TESTS_SANITIZE} -fno-sanitize-recover=all -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=${KFX_TESTS_SANITIZE})
    endif()
endfunction()

if(MINGW)
    add_link_options(-static)
endif()
if(CMAKE_CROSSCOMPILING AND WIN32)
    find_program(KFX_WINE wine)
    if(KFX_WINE)
        set(CMAKE_CROSSCOMPILING_EMULATOR "${KFX_WINE}")
    else()
        message(WARNING "wine not found: the tests build, but ctest can't run them")
    endif()
endif()

function(kfx_test_target target)
    kfx_sanitize(${target})
    target_include_directories(${target} PRIVATE "${KFX_ROOT}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(${target} PRIVATE BFDEBUG_LEVEL=0 DEBUG=0)
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endfunction()

file(GLOB KFX_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*/*.cpp")
list(FILTER KFX_TEST_SOURCES EXCLUDE REGEX "/tests/save/")
add_executable(kfx_tests main.cpp ${KFX_TEST_SOURCES})
target_include_directories(kfx_tests PRIVATE "${KFX_ROOT}/deps/doctest")
kfx_test_target(kfx_tests)

option(KFX_TESTS_REQUIRE_LUA "Fail the configure when the Lua test can't run" OFF)
find_program(KFX_LUAJIT luajit)
if(KFX_LUAJIT AND NOT CMAKE_CROSSCOMPILING AND NOT CMAKE_HOST_WIN32)
    add_test(NAME lua_anon_functions COMMAND "${KFX_LUAJIT}" tests/lua/anon_functions_test.lua
             WORKING_DIRECTORY "${KFX_ROOT}")
    set_tests_properties(lua_anon_functions PROPERTIES TIMEOUT 120)
elseif(KFX_TESTS_REQUIRE_LUA)
    message(FATAL_ERROR "KFX_TESTS_REQUIRE_LUA is on, but luajit isn't installed or can't run on this host")
else()
    message(STATUS "luajit not usable here: lua_anon_functions skipped")
endif()

set(KFX_SDL_INCLUDE_DIR "" CACHE PATH "SDL3 include directory for the save tests; downloaded when empty")
if(KFX_TESTS_STANDALONE)
    if(MINGW)
        set(ZLIB_USE_STATIC_LIBS ON)
    endif()
    find_package(ZLIB REQUIRED)
    set(KFX_TEST_ZLIB ZLIB::ZLIB)
    if(KFX_SDL_INCLUDE_DIR)
        set(KFX_TEST_SDL_INCLUDES "${KFX_SDL_INCLUDE_DIR}")
    else()
        execute_process(
            COMMAND bash "${KFX_ROOT}/tools/save-layout/fetch_sdl_headers.sh" "${KFX_ROOT}" "${CMAKE_BINARY_DIR}/sdl"
            OUTPUT_VARIABLE sdl_flag OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE sdl_result)
        if(NOT sdl_result EQUAL 0)
            message(FATAL_ERROR "Downloading the SDL3 headers failed; set KFX_SDL_INCLUDE_DIR to an SDL3 include directory")
        endif()
        string(REGEX REPLACE "^-I" "" KFX_TEST_SDL_INCLUDES "${sdl_flag}")
    endif()
else()
    set(KFX_TEST_SDL_INCLUDES $<TARGET_PROPERTY:kfx_sdl3,INTERFACE_INCLUDE_DIRECTORIES>)
    if(WIN32)
        set(KFX_TEST_ZLIB zlib_static)
    else()
        set(KFX_TEST_ZLIB PkgConfig::ZLIB)
    endif()
endif()

# The creature sprite store, with the engine and its loader thread stood in by tests/sprites/stubs.cpp.
target_sources(kfx_tests PRIVATE "${KFX_ROOT}/src/kfx/sprites/CreatureSpriteStore.cpp")
target_include_directories(kfx_tests PRIVATE "${KFX_ROOT}/tools/save-layout/stub" ${KFX_TEST_SDL_INCLUDES})

# The output limiter is self-contained.
target_sources(kfx_tests PRIVATE "${KFX_ROOT}/src/kfx/audio/BusLimiter.cpp")

# GL renderer bookkeeping that makes no GL calls.
target_sources(kfx_tests PRIVATE
    "${KFX_ROOT}/src/kfx/renderer/opengl/atlas/ShelfPacker.cpp"
    "${KFX_ROOT}/src/kfx/renderer/opengl/atlas/SpriteCacheLayers.cpp"
    "${KFX_ROOT}/src/kfx/renderer/opengl/core/GLCaps.cpp")

function(kfx_save_setup target)
    target_include_directories(${target} PRIVATE
        "${KFX_ROOT}/tools/save-layout/stub" "${KFX_ROOT}/tools/save-tool" "${KFX_ROOT}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/save" "${KFX_ROOT}/deps/centitoml" ${KFX_TEST_SDL_INCLUDES})
    target_compile_definitions(${target} PRIVATE BFDEBUG_LEVEL=0 DEBUG=0)
    set_target_properties(${target} PROPERTIES C_STANDARD 11 C_EXTENSIONS ON CXX_STANDARD 17 CXX_EXTENSIONS OFF)
endfunction()

file(GLOB KFX_SAVE_CODEC CONFIGURE_DEPENDS
    "${KFX_ROOT}/src/kfx/save/core/*.cpp" "${KFX_ROOT}/src/kfx/save/core/schema/*.c")
add_library(kfx_save_codec OBJECT ${KFX_SAVE_CODEC})
kfx_save_setup(kfx_save_codec)
kfx_sanitize(kfx_save_codec)
target_link_libraries(kfx_save_codec PRIVATE ${KFX_TEST_ZLIB})
if(NOT MSVC)
    target_compile_options(kfx_save_codec PRIVATE $<$<COMPILE_LANGUAGE:C>:-w>
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -W -Wshadow -Wno-sign-compare -Wno-unused-parameter>)
endif()

add_executable(kfx_save_tests save/kfx_save_tests.c
    "${KFX_ROOT}/tools/save-tool/save_digest.c" "${KFX_ROOT}/tools/save-tool/save_validate.c"
    $<TARGET_OBJECTS:kfx_save_codec>)
kfx_save_setup(kfx_save_tests)
target_compile_options(kfx_save_tests PRIVATE -w)
set_target_properties(kfx_save_tests PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries(kfx_save_tests PRIVATE ${KFX_TEST_ZLIB})
kfx_test_target(kfx_save_tests)

add_executable(kfx_save_records_tests save/kfx_record_file_tests.cpp support/log.cpp
    "${KFX_ROOT}/src/kfx/save/SaveRecordFiles.cpp" "${KFX_ROOT}/src/kfx/save/SaveCampaignProgress.cpp"
    $<TARGET_OBJECTS:kfx_save_codec>)
kfx_save_setup(kfx_save_records_tests)
target_compile_options(kfx_save_records_tests PRIVATE -w)
target_link_libraries(kfx_save_records_tests PRIVATE ${KFX_TEST_ZLIB})
kfx_test_target(kfx_save_records_tests)
