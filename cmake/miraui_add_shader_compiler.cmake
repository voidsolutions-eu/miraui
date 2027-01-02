# lets an app compile shaders while it runs, for effects::rewrite(): people write one in it and see it right away
#   miraui_add_shader_compiler(<target>)
# windows has the compiler that direct3d takes its shaders from. for the others it's glslang, which is downloaded and built with the first
# app that wants it. on linux it's a part of the app, in a browser the page loads miraui_shader_compiler.js and .wasm from next to the app's
function(miraui_add_shader_compiler target)
    get_filename_component(library ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.. ABSOLUTE)
    target_sources(${target} PRIVATE ${library}/ui/effects/has_compiler.cpp)
    if(NOT EMSCRIPTEN)
        miraui_embed_included_shaders(${target})
        if(MIRAUI_PLATFORM STREQUAL "win32")
            target_sources(${target} PRIVATE ${library}/ui/win32/compiler_d3d.cpp)
            return()
        endif()
        miraui_download_glslang()
        target_sources(${target} PRIVATE ${library}/ui/effects/compiler_glslang.cpp)
        target_link_libraries(${target} PRIVATE glslang SPIRV glslang-default-resource-limits)
        return()
    endif()

    if(NOT TARGET miraui_shader_compiler)
        miraui_download_glslang()
        add_executable(miraui_shader_compiler EXCLUDE_FROM_ALL ${library}/ui/web/shader_compiler.cpp ${library}/ui/effects/compiler_glslang.cpp)
        miraui_embed_included_shaders(miraui_shader_compiler)
        target_link_libraries(miraui_shader_compiler PRIVATE glslang SPIRV glslang-default-resource-limits spirv-cross-glsl)
        target_compile_features(miraui_shader_compiler PRIVATE cxx_std_20)
        target_compile_options(miraui_shader_compiler PRIVATE -fwasm-exceptions -Os)
        target_link_options(miraui_shader_compiler PRIVATE -fwasm-exceptions -Os -sMODULARIZE -sEXPORT_NAME=miraui_shader_compiler -sENVIRONMENT=web -sFILESYSTEM=0 -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=4MB
            -sEXPORTED_FUNCTIONS=_miraui_compile,_malloc,_free -sEXPORTED_RUNTIME_METHODS=stringToNewUTF8,UTF8ToString)
        set_target_properties(miraui_shader_compiler PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/miraui_shader_compiler)
    endif()
    add_dependencies(${target} miraui_shader_compiler)
    target_sources(${target} PRIVATE ${library}/ui/web/compiler_web.cpp)
    set(made $<TARGET_FILE:miraui_shader_compiler> $<TARGET_FILE_DIR:miraui_shader_compiler>/miraui_shader_compiler.wasm)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different ${made} $<TARGET_FILE_DIR:${target}> VERBATIM)
    install(FILES ${made} DESTINATION . COMPONENT ${target} ${miraui_app_rules})
endfunction()

function(miraui_embed_included_shaders target) # effect.hlsli and effect_main.hlsli, every shader has them
    get_filename_component(library ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.. ABSOLUTE)
    set(script ${library}/cmake/embed_file.cmake)
    foreach(part effect effect_main)
        set(made ${CMAKE_CURRENT_BINARY_DIR}/miraui_shader_compiler/${target}_${part}.cpp)
        add_custom_command(OUTPUT ${made}
            COMMAND ${CMAKE_COMMAND} -DFILE=${library}/ui/shaders/${part}.hlsli -DNAME=miraui_${part} -DOUTPUT=${made} -DHEADER=${library}/ui/effects/compiler.h -DBY=miraui_add_shader_compiler -P ${script}
            DEPENDS ${library}/ui/shaders/${part}.hlsli ${script}
            VERBATIM
        )
        target_sources(${target} PRIVATE ${made})
    endforeach()
endfunction()

function(miraui_download_glslang)
    if(TARGET glslang)
        return()
    endif()
    # what of it is built. these are only set in here
    foreach(option ENABLE_GLSLANG_BINARIES ENABLE_SPVREMAPPER ENABLE_OPT ENABLE_PCH GLSLANG_TESTS GLSLANG_ENABLE_INSTALL BUILD_EXTERNAL BUILD_SHARED_LIBS
            SPIRV_CROSS_CLI SPIRV_CROSS_ENABLE_TESTS SPIRV_CROSS_ENABLE_HLSL SPIRV_CROSS_ENABLE_MSL SPIRV_CROSS_ENABLE_CPP SPIRV_CROSS_ENABLE_REFLECT SPIRV_CROSS_ENABLE_C_API SPIRV_CROSS_ENABLE_UTIL)
        set(${option} OFF)
    endforeach()
    if(NOT EMSCRIPTEN)
        set(ENABLE_RTTI ON) # -fsanitize=undefined looks at it
    endif()
    set(SPIRV_CROSS_SKIP_INSTALL ON)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW) # so that they listen to them
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_WARN_DEPRECATED OFF) # this version is the one that's used, hlsl and all
    FetchContent_Declare(glslang
        URL https://github.com/KhronosGroup/glslang/archive/refs/tags/16.7.0.tar.gz
        URL_HASH SHA256=68b6beb0d4575fdac61b0530a46a427993543124f751fd08954048b4bf6ec04e
        SOURCE_SUBDIR none
    )
    FetchContent_MakeAvailable(glslang)
    add_subdirectory(${glslang_SOURCE_DIR} ${glslang_BINARY_DIR} EXCLUDE_FROM_ALL)
    target_compile_options(glslang PRIVATE $<$<CXX_COMPILER_ID:GNU>:-w>) # gcc warns about what's in its own headers
    if(EMSCRIPTEN)
        FetchContent_Declare(spirv_cross
            URL https://github.com/KhronosGroup/SPIRV-Cross/archive/refs/tags/vulkan-sdk-1.4.370.0.tar.gz
            URL_HASH SHA256=b18cbcbc564ba21853e2d77956de949157cf70cf50928a7f97a5287e70494093
            SOURCE_SUBDIR none
        )
        FetchContent_MakeAvailable(spirv_cross)
        add_subdirectory(${spirv_cross_SOURCE_DIR} ${spirv_cross_BINARY_DIR} EXCLUDE_FROM_ALL)
        foreach(part spirv-cross-core spirv-cross-glsl) # they throw when a shader wants something that webgl doesn't have
            target_compile_options(${part} PRIVATE -fwasm-exceptions)
        endforeach()
        foreach(part glslang SPIRV glslang-default-resource-limits spirv-cross-core spirv-cross-glsl)
            target_compile_options(${part} PRIVATE -Os) # a page has to load it
        endforeach()
    endif()
endfunction()
