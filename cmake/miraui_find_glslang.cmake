# finds the program that makes spir-v out of the shaders while an app is built, MIRAUI_GLSLANG. that's the system's glslangValidator, from
# the glslang-tools package or the vulkan sdk. glslang 16 is the last one that reads hlsl: where the system has a newer one or none at all, 16
# is built the first time (cmake/glslang). it runs on the computer that builds the app, whatever the app is for
function(miraui_find_glslang)
    set(folder ${CMAKE_CURRENT_BINARY_DIR}/miraui_glslang)
    find_program(MIRAUI_GLSLANG NAMES glslangValidator glslang HINTS ENV VULKAN_SDK PATH_SUFFIXES bin)
    cmake_path(IS_PREFIX folder "${MIRAUI_GLSLANG}" NORMALIZE built_before)
    if(NOT built_before)
        file(WRITE ${folder}/tried.hlsl "float4 main() : SV_Target { return 1.0; }\n")
        execute_process(COMMAND ${MIRAUI_GLSLANG} -D -V -S frag -e main --auto-sampled-textures -o ${folder}/tried.spv ${folder}/tried.hlsl
            RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
        if(result EQUAL 0)
            return()
        endif()
        message(STATUS "MiraUI: there's no glslangValidator that reads hlsl, so one is built. that takes about a minute, once")
    endif()

    set(environment "")
    foreach(variable CC CXX CFLAGS CXXFLAGS LDFLAGS) # what they say is meant for the app
        list(APPEND environment --unset=${variable})
    endforeach()
    set(compilers "")
    if(NOT CMAKE_CROSSCOMPILING)
        set(compilers -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER})
    endif()
    cmake_host_system_information(RESULT cores QUERY NUMBER_OF_LOGICAL_CORES)
    set(configure -S ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/glslang -B ${folder} -G ${CMAKE_GENERATOR} -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}
        -DFETCHCONTENT_SOURCE_DIR_GLSLANG=${FETCHCONTENT_SOURCE_DIR_GLSLANG} ${compilers})
    set(build --build ${folder} --config Release --target miraui_glslang --parallel ${cores})
    foreach(step configure build)
        execute_process(COMMAND ${CMAKE_COMMAND} -E env ${environment} ${CMAKE_COMMAND} ${${step}} RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
        if(NOT result EQUAL 0)
            message(FATAL_ERROR "MiraUI's shaders need a glslangValidator that reads hlsl, one from before glslang 17. there's none, and it couldn't be built either:\n${said}")
        endif()
    endforeach()
    unset(MIRAUI_GLSLANG CACHE)
    find_program(MIRAUI_GLSLANG miraui_glslang HINTS ${folder} NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED)
endfunction()
