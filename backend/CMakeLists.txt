cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
project(Seraph LANGUAGES C CXX OBJC OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(luau
    GIT_REPOSITORY https://github.com/luau-lang/luau.git
    GIT_TAG 2a3d8937c19c8fd9f7b72b6ec9068c62760e6588
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(luau)
set_property(DIRECTORY ${luau_SOURCE_DIR} PROPERTY EXCLUDE_FROM_ALL TRUE)

set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(deps/zstd/build/cmake EXCLUDE_FROM_ALL)

set(blake3
    deps/blake3/c/blake3.c
    deps/blake3/c/blake3_dispatch.c
    deps/blake3/c/blake3_portable.c
)
set_source_files_properties(${blake3} PROPERTIES
    COMPILE_DEFINITIONS "BLAKE3_USE_NEON=0;BLAKE3_NO_SSE2;BLAKE3_NO_SSE41;BLAKE3_NO_AVX2;BLAKE3_NO_AVX512"
)

find_package(CURL REQUIRED)
find_library(cocoa Cocoa REQUIRED)
find_library(applicationServices ApplicationServices REQUIRED)
find_library(coreText CoreText REQUIRED)
find_library(quartzCore QuartzCore REQUIRED)

file(GLOB_RECURSE execution CONFIGURE_DEPENDS src/exps/executor/src/*.cpp src/exps/executor/src/*.mm)
add_library(execution STATIC ${execution} ${blake3})
set_source_files_properties(src/exps/executor/src/network/websocket.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
target_include_directories(execution PRIVATE
    src/exps/executor/src include src src/update
    deps/blake3/c deps/xxhash deps/zstd/lib
)
target_compile_options(execution PRIVATE -O2 -Wall -Wno-comment)
target_compile_definitions(execution PRIVATE NMC "SCRIPTS=\"${CMAKE_CURRENT_SOURCE_DIR}/src/exps/executor/scripts\"")
target_link_libraries(execution PUBLIC Luau.Compiler Luau.Ast libzstd_static ${cocoa} ${applicationServices} CURL::libcurl)

file(GLOB_RECURSE sources CONFIGURE_DEPENDS src/exps/external/src/*.cpp src/exps/external/src/*.m src/exps/external/src/*.mm src/api/*.cpp src/api/*.mm)

add_executable(backend
    main.cpp
    ${sources}
    src/config.mm
    src/memory/memory.cpp
    src/memory/hooks.cpp
    src/memory/instance.cpp
    src/memory/tasks/common.cpp
    src/memory/tasks/arm.cpp
    src/memory/tasks/x86.cpp
    src/roblox/game.cpp
    src/roblox/services.cpp
    src/remote/arm64/monitor.cpp
    src/remote/x86/monitor.cpp
    src/remote/hooks.cpp
    src/remote/read.cpp
    src/remote/enum.cpp
    src/remote/write.cpp
    src/remote/arm64/capture.cpp
    src/remote/x86/capture.cpp
)
target_include_directories(backend PRIVATE src/exps/external/src src include src/update deps/httplib)
target_compile_options(backend PRIVATE
    -O2
    $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wno-comment>
    $<$<COMPILE_LANGUAGE:OBJC>:-Wall;-fobjc-arc>
    $<$<COMPILE_LANGUAGE:OBJCXX>:-Wall;-fobjc-arc>
)
target_compile_definitions(backend PRIVATE NMC "CONFIG_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/config.jsonc\"" "FONTS=\"${CMAKE_CURRENT_SOURCE_DIR}/../frontend/src/assets/fonts\"")
target_link_libraries(backend PRIVATE execution ${coreText} ${quartzCore})

# roblox app version the offsets were dumped from, for the version check
foreach(arch arm x86)
    set(header ${CMAKE_CURRENT_SOURCE_DIR}/src/update/offsets-${arch}.hpp)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${header})
    file(STRINGS ${header} line REGEX "roblox-app-version: [0-9.]+")
    string(REGEX MATCH "[0-9]+(\\.[0-9]+)+" version "${line}")
    string(TOUPPER ${arch} upper)
    target_compile_definitions(backend PRIVATE "OFFSETS_APP_VERSION_${upper}=\"${version}\"")
endforeach()

set_source_files_properties(src/remote/arm64/capture.cpp PROPERTIES
    COMPILE_OPTIONS "-fno-builtin;-fno-stack-protector;-fno-exceptions;-fno-rtti;-fno-jump-tables;-Os"
)
set_source_files_properties(src/remote/x86/capture.cpp PROPERTIES
    COMPILE_OPTIONS "-fno-builtin;-fno-stack-protector;-fno-exceptions;-fno-rtti;-fno-jump-tables;-Os"
)
