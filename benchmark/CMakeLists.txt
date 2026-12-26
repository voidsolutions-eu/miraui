add_executable(celosui_benchmark main.cpp allocations.cpp scene.cpp ../examples/shaders/image_data.cpp ../examples/shaders/gallery.cpp)
target_link_libraries(celosui_benchmark PRIVATE celosui::celosui)
foreach(shader aurora burn crumble dots lens life neon relief ripple shine smoke spotlight stripes trail water wave)
    celosui_add_shader(celosui_benchmark ../examples/shaders/shaders/${shader}.hlsl)
endforeach()
set_target_properties(celosui_benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}) # build/celosui_benchmark
if(WIN32)
    target_compile_definitions(celosui_benchmark PRIVATE UNICODE _UNICODE)
endif()

add_test(NAME benchmark_limits COMMAND celosui_benchmark --frames 10 --check ${CMAKE_CURRENT_SOURCE_DIR}/limits.txt CONFIGURATIONS Release) # debug builds allocate for their own checks

if(CELOSUI_COMPARE) # the same windows in dear imgui
    FetchContent_Declare(imgui
        URL https://github.com/ocornut/imgui/archive/refs/tags/v1.92.9b.tar.gz
        URL_HASH SHA256=21d8a0a565e85dce943e375db00812c2f3f0ab21f3f0f7964e364a63422d7f99
        SOURCE_SUBDIR none
    )
    FetchContent_MakeAvailable(imgui)
    set(imgui_sources imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp)
    list(TRANSFORM imgui_sources PREPEND ${imgui_SOURCE_DIR}/)
    add_executable(celosui_compare compare/main.cpp compare/dear_imgui.cpp ${imgui_sources})
    target_include_directories(celosui_compare PRIVATE ${imgui_SOURCE_DIR})
    target_link_libraries(celosui_compare PRIVATE celosui::celosui)
    set_target_properties(celosui_compare PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR} CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON) # like the library
endif()
