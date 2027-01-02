# each of them is an app of its own, build/mira_ui and so on. the ones with a test have it next to them
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
set(BUILD_TESTING ${MIRAUI_BUILD_TESTS})
set(miraui_app_rules EXCLUDE_FROM_ALL) # only installed by their names: cmake --install build --component mira_chat --prefix ~/.local
foreach(example demo board cards chat custom files markdown own_widgets pictures playground plots shaders table testing widgets windows)
    add_subdirectory(${example})
endforeach()

if(EMSCRIPTEN) # all of them in a folder to put online, with a page to pick from: cmake --install build/web --component examples --prefix site
    install(FILES index.html ${PROJECT_SOURCE_DIR}/assets/JetBrainsMono-Regular.ttf DESTINATION . COMPONENT examples EXCLUDE_FROM_ALL)
    foreach(app ui board cards chat custom files markdown own pictures playground plots shaders table signup widgets windows)
        foreach(ending html js wasm)
            install(FILES ${PROJECT_BINARY_DIR}/mira_${app}.${ending} DESTINATION . COMPONENT examples OPTIONAL EXCLUDE_FROM_ALL)
        endforeach()
    endforeach()
    install(FILES ${PROJECT_BINARY_DIR}/miraui_shader_compiler.js ${PROJECT_BINARY_DIR}/miraui_shader_compiler.wasm DESTINATION . COMPONENT examples OPTIONAL EXCLUDE_FROM_ALL) # the playground's
endif()
