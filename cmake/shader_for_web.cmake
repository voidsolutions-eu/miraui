# run while building by miraui_compile_shader(): makes the header FILE of a shader for webgl 2 out of what spirv-cross wrote, FILE.glsl
# and FILE.json. webgl finds textures and what goes from the vertices to the pixels by their names, so those get some that don't
# depend on the shader: unit0 to unit2 for the textures, and passed_col and passed_uv
cmake_minimum_required(VERSION 3.21)
file(READ ${FILE}.glsl code)
file(READ ${FILE}.json about)

function(rename from to)
    string(REGEX REPLACE "([^A-Za-z0-9_])${from}([^A-Za-z0-9_])" "\\1${to}\\2" code "${code}")
    string(REGEX REPLACE "([^A-Za-z0-9_])${from}([^A-Za-z0-9_])" "\\1${to}\\2" code "${code}") # one right after another shares the character between them
    set(code "${code}" PARENT_SCOPE)
endfunction()

string(JSON count ERROR_VARIABLE none LENGTH "${about}" textures)
if(count GREATER 0)
    math(EXPR last "${count} - 1")
    foreach(i RANGE ${last})
        string(JSON name GET "${about}" textures ${i} name)
        string(JSON unit GET "${about}" textures ${i} binding)
        rename(${name} unit${unit})
    endforeach()
endif()
foreach(part col uv)
    if(STAGE STREQUAL "vertex")
        rename(_entryPointOutput_${part} passed_${part})
    else()
        rename(input_${part} passed_${part})
    endif()
endforeach()

string(HEX "${code}" hex)
string(REPEAT "0x..," 32 row)
string(REGEX REPLACE "(..)" "0x\\1," bytes "${hex}")
string(REGEX REPLACE "(${row})" "\\1\n" bytes "${bytes}")
file(WRITE ${FILE} "static const unsigned char ${ARRAY}[] = {\n${bytes}\n};\n")
