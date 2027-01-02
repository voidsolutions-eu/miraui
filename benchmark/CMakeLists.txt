add_executable(miraui_benchmark main.cpp allocations.cpp scene.cpp ../examples/shaders/image_data.cpp ../examples/shaders/gallery.cpp)
target_link_libraries(miraui_benchmark PRIVATE miraui::miraui)
foreach(shader aurora burn crumble dots lens life neon relief ripple shine smoke spotlight stripes trail water wave)
    miraui_add_shader(miraui_benchmark ../examples/shaders/shaders/${shader}.hlsl)
endforeach()
set_target_properties(miraui_benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}) # build/miraui_benchmark
if(WIN32)
    target_compile_definitions(miraui_benchmark PRIVATE UNICODE _UNICODE)
endif()
if(EMSCRIPTEN)
    target_link_options(miraui_benchmark PRIVATE --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/limits.txt@${CMAKE_CURRENT_SOURCE_DIR}/limits.txt)
endif()

add_test(NAME benchmark_limits COMMAND miraui_benchmark --frames 10 --check ${CMAKE_CURRENT_SOURCE_DIR}/limits.txt CONFIGURATIONS Release) # debug builds allocate for their own checks

if(MIRAUI_COMPARE) # the same windows in dear imgui
    FetchContent_Declare(imgui
        URL https://github.com/ocornut/imgui/archive/refs/tags/v1.92.9b.tar.gz
        URL_HASH SHA256=21d8a0a565e85dce943e375db00812c2f3f0ab21f3f0f7964e364a63422d7f99
        SOURCE_SUBDIR none
    )
    FetchContent_MakeAvailable(imgui)
    set(imgui_sources imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp)
    list(TRANSFORM imgui_sources PREPEND ${imgui_SOURCE_DIR}/)
    add_executable(miraui_compare compare/main.cpp compare/dear_imgui.cpp ${imgui_sources})
    target_include_directories(miraui_compare PRIVATE ${imgui_SOURCE_DIR})
    target_link_libraries(miraui_compare PRIVATE miraui::miraui)
    set_target_properties(miraui_compare PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR} CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON) # like the library
endif()
