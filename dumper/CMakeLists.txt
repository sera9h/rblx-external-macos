cmake_minimum_required(VERSION 3.20)
project(dumper LANGUAGES CXX OBJCXX)

file(GLOB_RECURSE sources CONFIGURE_DEPENDS
    "src/*.cpp"
    "src/*.mm"
)

file(GLOB_RECURSE platform CONFIGURE_DEPENDS
    "archs/*.cpp"
    "archs/*.mm"
)

add_executable(dumper main.cpp ${sources} ${platform})
set_target_properties(dumper PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES OSX_ARCHITECTURES "arm64;x86_64")

target_include_directories(dumper PRIVATE include)
target_compile_options(dumper PRIVATE -O2 -Wall -Wextra $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
target_compile_definitions(dumper PRIVATE INTRO="${CMAKE_CURRENT_SOURCE_DIR}/intro.txt")
target_compile_definitions(dumper PRIVATE OFFSETS="${CMAKE_CURRENT_SOURCE_DIR}/../backend/src/update")
target_compile_definitions(dumper PRIVATE BUILD="${CMAKE_CURRENT_BINARY_DIR}")

find_library(applicationServices ApplicationServices REQUIRED)
find_library(foundation Foundation REQUIRED)

target_link_libraries(dumper PRIVATE ${applicationServices} ${foundation})
