miraui_app(mira_custom main.cpp NAME "MiraUI with a look of its own")
miraui_add_shader(mira_custom ../shaders/shaders/aurora.hlsl ../shaders/shaders/dots.hlsl ../shaders/shaders/neon.hlsl ../shaders/shaders/spotlight.hlsl ../shaders/shaders/stripes.hlsl) # for amber.theme
target_compile_definitions(mira_custom PRIVATE CUSTOM_THEME="${CMAKE_CURRENT_SOURCE_DIR}/amber.theme")
if(EMSCRIPTEN)
    target_link_options(mira_custom PRIVATE --embed-file=${CMAKE_CURRENT_SOURCE_DIR}/amber.theme@${CMAKE_CURRENT_SOURCE_DIR}/amber.theme) # a page has no other files
endif()
