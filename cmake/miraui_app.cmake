# an app: a program with MiraUI in it, and what the system shows of it
#   miraui_app(<target> <sources>...
#       [NAME "My notes"]          what people read. without one it's the target's name, like the ID
#       [ID com.example.notes]     which app it is, for the system. it stays the same in all versions
#       [VERSION 1.2.0]            the project's without one
#       [ICON icon.png]            256 x 256 is enough for windows and 512 x 512 for linux, the smaller sizes are made out of it
#       [ABOUT "..."]              what it's for, in a line
#       [PUBLISHER "..."]
#       [CATEGORIES Office ...]    where it is in the menus on linux, see the registered categories of its desktops. Utility without any
#       [OPENS text/plain ...]     what linux offers to open with it, platform::started_with() has the files
#       [SCHEMES notes ...]        and addresses, notes://all
#       [OWN_DLLS]                 it comes with dlls of its own. without this windows only loads its own ones, nobody can put one next to the program
#       [LANGUAGE de]              that it's written in, for its page on the web. screen readers choose a voice by it. en without one
#       [PAGE page.html]           what it's in there, when it isn't just the app in the whole page. see docs/web.md
#       [TEST test.cpp ...])       also makes <target>_test, the same program with these in place of main.cpp. ctest runs it, after enable_testing()
#
# on windows all of that is in the .exe, along with a manifest: text is utf-8 there too, also what main() gets, and paths can be long.
# only debug builds open a console. on linux `cmake --install <build>` puts the app into the menus, with --prefix ~/.local just the user's.
# on the web that makes a folder to put online, the page is <target>.html in the build and index.html there

if(EMSCRIPTEN) # what ctest runs a program with. it's in a browser then, see app/run_in_browser.js
    list(GET CMAKE_CROSSCOMPILING_EMULATOR 0 miraui_run_in_browser) # emscripten's node
    list(APPEND miraui_run_in_browser ${CMAKE_CURRENT_LIST_DIR}/app/run_in_browser.js)
    set(miraui_run_in_browser ${miraui_run_in_browser} CACHE INTERNAL "")
endif()

function(miraui_quoted out text) # for a string in c++, where letters outside of ascii depend on what the compiler takes the file for
    if(NOT text MATCHES "^[A-Za-z0-9 ,.:/_+-]*$")
        string(HEX "${text}" text)
        string(REGEX REPLACE "(..)" "\\\\x\\1" text "${text}")
    endif()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# how large the icon is, in width and height
macro(miraui_look_at_icon target icon)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${icon})
    file(READ ${icon} start LIMIT 24 HEX)
    if(NOT start MATCHES "^89504e470d0a1a0a0000000d49484452(........)(........)$")
        message(FATAL_ERROR "miraui_app(${target}): ${icon} isn't a png")
    endif()
    math(EXPR width "0x${CMAKE_MATCH_1}")
    math(EXPR height "0x${CMAKE_MATCH_2}")
endmacro()

# the icon in the sizes that windows or the desktops of linux want, as <made>/app.ico or <made>/<size>.png. sizes has those there are
function(miraui_make_icons target icon made sizes)
    get_filename_component(icon ${icon} ABSOLUTE)
    miraui_look_at_icon(${target} ${icon})
    set(largest ${width})
    if(height GREATER largest)
        set(largest ${height})
    endif()

    set(made_sizes "")
    if(WIN32)
        set(all 16 20 24 32 40 48 64 96 128 256)
    else()
        set(all 16 22 24 32 48 64 128 256 512) # the folders of an icon theme
    endif()
    foreach(size IN LISTS all)
        if(NOT size GREATER largest)
            list(APPEND made_sizes ${size})
        endif()
    endforeach()

    if(CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
        message(STATUS "miraui_app(${target}): the icon's sizes are made by a program that's built with the app, which needs CMAKE_CROSSCOMPILING_EMULATOR here")
        if(WIN32 OR NOT largest IN_LIST made_sizes)
            set(made_sizes "")
        else()
            set(made_sizes ${largest})
            configure_file(${icon} ${made}/${largest}.png COPYONLY)
        endif()
    elseif(WIN32)
        add_custom_command(OUTPUT ${made}/app.ico COMMAND miraui_icons ${icon} ${made}/app.ico ${made_sizes}
            DEPENDS miraui_icons ${icon} COMMENT "Making the icon of ${target}" VERBATIM)
    else()
        list(TRANSFORM made_sizes REPLACE "(.+)" "${made}/\\1.png" OUTPUT_VARIABLE files)
        add_custom_command(OUTPUT ${files} COMMAND miraui_icons ${icon} ${made} ${made_sizes}
            DEPENDS miraui_icons ${icon} COMMENT "Making the icons of ${target}" VERBATIM)
    endif()
    set(${sizes} "${made_sizes}" PARENT_SCOPE)
endfunction()

function(miraui_app target)
    cmake_parse_arguments(PARSE_ARGV 1 app "OWN_DLLS" "NAME;ID;VERSION;ICON;ABOUT;PUBLISHER;LANGUAGE;PAGE" "CATEGORIES;OPENS;SCHEMES;TEST")
    if(NOT app_NAME)
        set(app_NAME ${target})
    endif()
    if(NOT app_ID)
        set(app_ID ${target})
    elseif(NOT app_ID MATCHES "^[A-Za-z0-9._-]+$")
        message(FATAL_ERROR "miraui_app(${target}): the ID ${app_ID} can only have letters, digits, dots, _ and - in it")
    endif()
    if(NOT app_VERSION)
        set(app_VERSION "${PROJECT_VERSION}")
    endif()
    set(templates ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/app)
    set(made ${CMAKE_CURRENT_BINARY_DIR}/miraui_app/${target})

    add_executable(${target} ${app_UNPARSED_ARGUMENTS})
    target_link_libraries(${target} PRIVATE miraui::miraui)
    set(sizes "")
    if(app_ICON AND NOT EMSCRIPTEN) # a page has it as it is
        miraui_make_icons(${target} ${app_ICON} ${made} sizes)
    endif()

    # what the library is told
    miraui_quoted(name "${app_NAME}")
    miraui_quoted(version "${app_VERSION}")
    set(icon "")
    set(more "")
    if(app_OWN_DLLS)
        string(APPEND more "    platform::own_dlls = true;\n")
    endif()
    if(NOT WIN32 AND sizes) # the windows' icon, also when the app isn't installed
        set(smaller ${sizes})
        list(REMOVE_ITEM smaller 512)
        list(GET smaller -1 size)
        set(icon "#include \"icon.h\"\n")
        string(APPEND more "    platform::icon_png = { miraui_app_icon, (size_t)miraui_app_icon_size };\n")
        file(CONFIGURE OUTPUT ${made}/icon.h CONTENT "#pragma once\n#include <cstdint>\n\nextern const unsigned char* const miraui_app_icon;\nextern const int miraui_app_icon_size;\n")
        set(script ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/embed_file.cmake)
        add_custom_command(OUTPUT ${made}/icon.cpp
            COMMAND ${CMAKE_COMMAND} -DFILE=${made}/${size}.png -DNAME=miraui_app_icon -DOUTPUT=${made}/icon.cpp -DHEADER=icon.h -DBY=miraui_app -P ${script}
            DEPENDS ${made}/${size}.png ${script} COMMENT "Embedding the icon of ${target}" VERBATIM)
        target_sources(${target} PRIVATE ${made}/icon.cpp)
    endif()
    configure_file(${templates}/app.cpp.in ${made}/app.cpp @ONLY)
    target_sources(${target} PRIVATE ${made}/app.cpp)
    set_source_files_properties(${made}/app.cpp ${made}/icon.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

    if(WIN32)
        target_compile_definitions(${target} PRIVATE UNICODE _UNICODE)
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)

        foreach(what NAME VERSION ABOUT PUBLISHER)
            string(TOLOWER ${what} to)
            string(REPLACE "\\" "\\\\" ${to} "${app_${what}}")
            string(REPLACE "\"" "\"\"" ${to} "${${to}}")
        endforeach()
        string(REGEX MATCH "^[0-9]+(\\.[0-9]+)*" parts "${app_VERSION}")
        string(REPLACE "." ";" parts "${parts}")
        list(APPEND parts 0 0 0 0)
        set(numbers "")
        foreach(i RANGE 3)
            list(GET parts ${i} part)
            math(EXPR part "${part}") # without zeros in front
            if(part GREATER 65535)
                set(part 65535)
            endif()
            list(APPEND numbers ${part})
        endforeach()
        list(JOIN numbers "," numbers)
        if(sizes)
            set(icon "1 ICON \"${made}/app.ico\"")
            set_source_files_properties(${made}/app.rc PROPERTIES OBJECT_DEPENDS ${made}/app.ico)
            target_sources(${target} PRIVATE ${made}/app.ico)
        endif()
        configure_file(${templates}/app.manifest.in ${made}/app.manifest @ONLY)
        if(NOT MSVC) # its linker takes the manifest and puts its own into it
            string(APPEND icon "\n1 24 \"${made}/app.manifest\"")
        endif()
        configure_file(${templates}/app.rc.in ${made}/app.rc @ONLY)
        target_sources(${target} PRIVATE ${made}/app.rc)
        if(MSVC)
            target_sources(${target} PRIVATE ${made}/app.manifest)
            target_link_options(${target} PRIVATE $<$<NOT:$<CONFIG:Debug>>:/ENTRY:mainCRTStartup>) # main() in place of WinMain()
            if(NOT app_OWN_DLLS)
                target_link_options(${target} PRIVATE $<$<NOT:$<CONFIG:Debug>>:/DEPENDENTLOADFLAG:0x800>) # the dlls it's linked with only come from system32
            endif()
            if(NOT CMAKE_MSVC_RUNTIME_LIBRARY)
                message(STATUS "miraui_app(${target}): it only runs on computers with visual studio's runtime. set(CMAKE_MSVC_RUNTIME_LIBRARY \"MultiThreaded$<$<CONFIG:Debug>:Debug>\") before add_subdirectory() puts that into the .exe")
            endif()
        endif()
        install(TARGETS ${target} RUNTIME DESTINATION . COMPONENT ${target} ${miraui_app_rules})
    elseif(EMSCRIPTEN)
        if(NOT app_LANGUAGE)
            set(app_LANGUAGE en)
        endif()
        set(head "")
        foreach(what NAME ABOUT)
            string(TOLOWER ${what} to)
            string(REPLACE "&" "&amp;" ${to} "${app_${what}}")
            string(REPLACE "<" "&lt;" ${to} "${${to}}")
            string(REPLACE "\"" "&quot;" ${to} "${${to}}")
            string(REPLACE "\\" "\\\\" ${to}_json "${app_${what}}")
            string(REPLACE "\"" "\\\"" ${to}_json "${${to}_json}")
        endforeach()
        if(about)
            string(APPEND head "<meta name=\"description\" content=\"${about}\">\n")
        endif()
        set(there $<TARGET_FILE_DIR:${target}>/$<TARGET_FILE_BASE_NAME:${target}>)
        set(next_to_it "")
        set(copy "")
        if(app_ICON) # browsers offer to install it then
            get_filename_component(icon_file ${app_ICON} ABSOLUTE)
            miraui_look_at_icon(${target} ${icon_file})
            configure_file(${icon_file} ${made}/${target}.png COPYONLY)
            configure_file(${templates}/app.webmanifest.in ${made}/${target}.webmanifest @ONLY)
            set(next_to_it ${made}/${target}.png ${made}/${target}.webmanifest)
            set(copy COMMAND ${CMAKE_COMMAND} -E copy ${next_to_it} $<TARGET_FILE_DIR:${target}>)
            string(APPEND head "<link rel=\"icon\" href=\"${target}.png\">\n<link rel=\"apple-touch-icon\" href=\"${target}.png\">\n<link rel=\"manifest\" href=\"${target}.webmanifest\">")
        else()
            string(APPEND head "<link rel=\"icon\" href=\"data:,\">")
        endif()
        if(app_PAGE)
            get_filename_component(page ${app_PAGE} ABSOLUTE)
        else()
            set(page ${made}/page.html)
            configure_file(${templates}/page.html.in ${page}.in @ONLY)
            file(GENERATE OUTPUT ${page} INPUT ${page}.in)
        endif()
        add_custom_command(OUTPUT ${made}/copied.txt
            COMMAND ${CMAKE_COMMAND} -E copy ${page} ${there}.html
            ${copy}
            COMMAND ${CMAKE_COMMAND} -E touch ${made}/copied.txt
            DEPENDS ${page} ${next_to_it} COMMENT "Making the page of ${target}" VERBATIM)
        target_sources(${target} PRIVATE ${made}/copied.txt)
        install(TARGETS ${target} RUNTIME DESTINATION . COMPONENT ${target} ${miraui_app_rules})
        install(FILES ${there}.wasm ${there}.data DESTINATION . COMPONENT ${target} OPTIONAL ${miraui_app_rules}) # emcc's --preload-file makes the second one
        install(FILES ${page} DESTINATION . RENAME index.html COMPONENT ${target} ${miraui_app_rules})
        if(next_to_it)
            install(FILES ${next_to_it} DESTINATION . COMPONENT ${target} ${miraui_app_rules})
        endif()
    else()
        string(REPLACE "\\" "\\\\" name "${app_NAME}")
        string(REPLACE "\\" "\\\\" about "${app_ABOUT}")
        set(types ${app_OPENS})
        foreach(scheme IN LISTS app_SCHEMES)
            list(APPEND types x-scheme-handler/${scheme})
        endforeach()
        if(NOT app_CATEGORIES)
            set(app_CATEGORIES Utility)
        endif()
        set(takes "")
        set(more "Categories=${app_CATEGORIES};")
        if(app_SCHEMES)
            set(takes " %U") # addresses
        elseif(app_OPENS)
            set(takes " %F") # files
        endif()
        if(types)
            string(APPEND more "\nMimeType=${types};")
        endif()
        if(about)
            string(APPEND more "\nComment=${about}")
        endif()
        if(sizes)
            string(APPEND more "\nIcon=${app_ID}")
        endif()
        configure_file(${templates}/app.desktop.in ${made}/app.desktop @ONLY)

        include(GNUInstallDirs)
        install(TARGETS ${target} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT ${target} ${miraui_app_rules})
        install(FILES ${made}/app.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications RENAME ${app_ID}.desktop COMPONENT ${target} ${miraui_app_rules})
        foreach(size IN LISTS sizes)
            install(FILES ${made}/${size}.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps RENAME ${app_ID}.png COMPONENT ${target} ${miraui_app_rules})
        endforeach()
        install(CODE "set(program [[${target}]])\nset(id [[${app_ID}]])\nset(bin [[${CMAKE_INSTALL_BINDIR}]])\nset(share [[${CMAKE_INSTALL_DATADIR}]])" COMPONENT ${target} ${miraui_app_rules})
        install(SCRIPT ${templates}/installed.cmake COMPONENT ${target} ${miraui_app_rules})
    endif()

    get_property(starts DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT)
    if(NOT starts) # by visual studio
        set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT ${target})
    endif()

    if(app_TEST AND (BUILD_TESTING OR NOT DEFINED BUILD_TESTING))
        # shaders and fonts that are added to the app later are in it too
        add_executable(${target}_test ${app_TEST} "$<FILTER:$<TARGET_PROPERTY:${target},SOURCES>,EXCLUDE,(^|/)main\\.cpp$>")
        target_include_directories(${target}_test PRIVATE $<TARGET_PROPERTY:${target},INCLUDE_DIRECTORIES>)
        target_compile_definitions(${target}_test PRIVATE $<TARGET_PROPERTY:${target},COMPILE_DEFINITIONS>)
        target_compile_options(${target}_test PRIVATE $<TARGET_PROPERTY:${target},COMPILE_OPTIONS>)
        target_link_libraries(${target}_test PRIVATE $<TARGET_PROPERTY:${target},LINK_LIBRARIES>)
        add_dependencies(${target}_test ${target}) # what's generated is made once
        if(EMSCRIPTEN)
            set_target_properties(${target}_test PROPERTIES CROSSCOMPILING_EMULATOR "${miraui_run_in_browser}")
        endif()
        add_test(NAME ${target} COMMAND ${target}_test)
    endif()
endfunction()
