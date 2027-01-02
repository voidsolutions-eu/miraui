miraui_app(mira_pictures main.cpp viewer.cpp NAME "MiraUI pictures" ID miraui.pictures TEST test.cpp)

if(EMSCRIPTEN) # a page has no files until somebody picks some, so it brings these along. page.js says where they are
    foreach(picture preview preview_abyss preview_code preview_dust preview_graphite preview_look preview_phosphor preview_shaders)
        target_link_options(mira_pictures PRIVATE --embed-file=${PROJECT_SOURCE_DIR}/assets/${picture}.png@/miraUI/${picture}.png)
    endforeach()
    target_link_options(mira_pictures PRIVATE --pre-js=${CMAKE_CURRENT_SOURCE_DIR}/page.js)
endif()
