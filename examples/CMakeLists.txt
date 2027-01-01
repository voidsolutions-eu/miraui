# each of them is an app of its own, build/mira_ui and so on. the ones with a test have it next to them
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
set(BUILD_TESTING ${MIRAUI_BUILD_TESTS})
set(miraui_app_rules EXCLUDE_FROM_ALL) # only installed by their names: cmake --install build --component mira_chat --prefix ~/.local
foreach(example demo board cards chat custom files markdown own_widgets pictures plots shaders table testing widgets windows)
    add_subdirectory(${example})
endforeach()
