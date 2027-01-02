# what miraui_find_glslang.cmake builds: glslang 16, the last one that reads hlsl, and a small program around it
cmake_minimum_required(VERSION 3.21)
project(miraui_glslang CXX)
include(FetchContent)
foreach(option ENABLE_GLSLANG_BINARIES ENABLE_SPVREMAPPER ENABLE_OPT ENABLE_PCH GLSLANG_TESTS GLSLANG_ENABLE_INSTALL BUILD_EXTERNAL BUILD_SHARED_LIBS)
    set(${option} OFF)
endforeach()
FetchContent_Declare(glslang
    URL https://github.com/KhronosGroup/glslang/archive/refs/tags/16.7.0.tar.gz
    URL_HASH SHA256=68b6beb0d4575fdac61b0530a46a427993543124f751fd08954048b4bf6ec04e
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(glslang)
add_subdirectory(${glslang_SOURCE_DIR} ${glslang_BINARY_DIR} EXCLUDE_FROM_ALL)
add_executable(miraui_glslang main.cpp)
target_compile_features(miraui_glslang PRIVATE cxx_std_20)
target_link_libraries(miraui_glslang PRIVATE glslang SPIRV glslang-default-resource-limits)
set_target_properties(miraui_glslang PROPERTIES RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR})
