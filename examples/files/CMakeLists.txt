miraui_app(mira_files main.cpp browser.cpp NAME "MiraUI files" ID miraui.files TEST test.cpp)

if(EMSCRIPTEN) # a page has no files until somebody picks some, so it brings these along. page.js says where they are
    target_link_options(mira_files PRIVATE --embed-file=${PROJECT_SOURCE_DIR}/examples@/examples --pre-js=${CMAKE_CURRENT_SOURCE_DIR}/page.js)
endif()
